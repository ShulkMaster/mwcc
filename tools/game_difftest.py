#!/usr/bin/env python3
"""Build and compare complete game artifacts in private TMP copies, under a 6 GiB scope.

preflight is read-only. whole consumes an externally built/pinned hybrid; it never
builds a compiler or edits the input game. Controls are tested in synthetic fixtures.
"""
import argparse
import hashlib
import json
import os
from pathlib import Path
import re
import shlex
import shutil
import subprocess
import sys
import time

from difftest import ninja_edges

LIMIT = 6 << 30
SCOPE = ["systemd-run", "--user", "--scope", "--quiet", "-p", "MemoryMax=6G", "nice", "-n", "10"]
EXCLUDE = {".git", ".agents", ".claude", ".codex", ".agent-work", ".scratches", ".venv", "__pycache__"}
GENERATED = {"build", "orig", "build.ninja", "objdiff.json", "compile_commands.json", ".ninja_log", ".ninja_deps"}


def digest(path, algorithm="sha256"):
    h = hashlib.new(algorithm)
    with Path(path).open("rb") as stream:
        for block in iter(lambda: stream.read(1 << 20), b""):
            h.update(block)
    return h.hexdigest()


def relative(name):
    path = Path(name)
    if path.is_absolute() or ".." in path.parts:
        raise ValueError(f"not a private relative path: {name}")
    return path


def outputs(edge):
    return [p for p in edge["outputs"] if p not in {"|", "||"}]


def plan(path):
    edges = ninja_edges(path)
    producers = {p: e for e in edges for p in outputs(e)}
    units = [e for e in edges if e["rule"].startswith("mwcc")]
    links = []
    maps = []
    for edge in edges:
        if edge["rule"] != "link":
            continue
        flags = shlex.split(edge["vars"].get("ldflags", ""))
        for i, flag in enumerate(flags):
            if flag == "-map":
                if i + 1 == len(flags) or flags[i + 1].startswith("-"):
                    raise ValueError("linker -map lacks its actual output filename")
                maps.append(str(relative(flags[i + 1])))
        inputs = []
        for name in edge["inputs"]:
            producer = producers.get(name)
            if producer and producer["rule"].startswith("mwcc"):
                kind = "compiled:" + producer["vars"]["mw_version"]
            elif producer and producer["rule"] == "as":
                kind = "assembly"
            elif "/obj/" in name:
                kind = "retail-object"
            else:
                kind = "other"
            inputs.append(dict(path=name, kind=kind))
        counts = {kind: sum(x["kind"] == kind for x in inputs) for kind in sorted({x["kind"] for x in inputs})}
        links.append(dict(outputs=outputs(edge), inputs=inputs, counts=counts))
    artifacts = sorted({*maps, *(p for e in edges if e["rule"] in {"link", "elf2dol", "makerel"} for p in outputs(e))})
    for p in artifacts + [p for e in units for p in outputs(e)]:
        relative(p)
    return dict(units=[dict(outputs=outputs(e), inputs=e["inputs"], rule=e["rule"],
                           version=e["vars"].get("mw_version"), flags=e["vars"].get("cflags", "")) for e in units],
                links=links, artifacts=artifacts, map_outputs=sorted(set(maps)),
                checks=[p for e in edges if e["rule"] == "check" for p in outputs(e)])


def input_files(game, version):
    """Freeze the working tree (including dirty/submodule files), not its generated build."""
    result = {}

    def walk(directory, prefix=Path(), active=frozenset()):
        real = directory.resolve()
        if real in active:
            raise ValueError(f"cyclic input directory: {directory}")
        for entry in sorted(directory.iterdir()):
            name = prefix / entry.name
            if entry.name in EXCLUDE or (not prefix.parts and entry.name in GENERATED):
                continue
            if entry.is_dir():
                walk(entry, name, active | {real})
            elif entry.is_file():
                result[str(name)] = entry
            else:
                raise ValueError(f"unsupported/broken input: {entry}")

    walk(game)
    import yaml
    config = yaml.safe_load((game / "config" / version / "config.yml").read_text())
    base = relative(config["object_base"])
    objects = []

    def collect(value):
        if isinstance(value, dict):
            if isinstance(value.get("object"), str):
                objects.append(base / relative(value["object"]))
            for child in value.values():
                collect(child)
        elif isinstance(value, list):
            for child in value:
                collect(child)

    collect(config)
    if not objects:
        raise ValueError("no authentic retail input in project config")
    for name in objects:
        path = game / name
        if not path.is_file():
            raise ValueError(f"missing authentic retail input: {path}")
        result[str(name)] = path
    return result


def manifest(files):
    return {name: dict(size=path.stat().st_size, sha256=digest(path), origin=str(path.resolve()))
            for name, path in sorted(files.items())}


def content_manifest(evidence):
    return {key: {field: value[field] for field in ("size", "sha256")} for key, value in evidence.items()}


def tool_files(directory):
    return {str(path.relative_to(directory)): path for path in directory.rglob("*") if path.is_file()}


def freeze_hybrid(executable, metadata, destination):
    """Pin actual bytes together; subsequent roles never reread live compiler inputs."""
    image_bytes, manifest_bytes = executable.read_bytes(), metadata.read_bytes()
    parsed = json.loads(manifest_bytes)
    if (hashlib.sha1(image_bytes).hexdigest() != parsed.get("sha1") or
            not isinstance(parsed.get("injected"), list) or not parsed["injected"] or parsed.get("skipped")):
        raise ValueError("hybrid hash/whole selection manifest is invalid or skips functions")
    if executable.read_bytes() != image_bytes or metadata.read_bytes() != manifest_bytes:
        raise ValueError("hybrid/manifest changed during pinning")
    destination.mkdir()
    image, description = destination / "mwcceppc.exe", destination / "mwcceppc.exe.json"
    image.write_bytes(image_bytes)
    description.write_bytes(manifest_bytes)
    if digest(image, "sha1") != parsed["sha1"] or description.read_bytes() != manifest_bytes:
        raise ValueError("frozen hybrid pin differs")
    return image, parsed, dict(image_sha256=digest(image), manifest_sha256=digest(description),
                               original_image=str(executable.resolve()), original_manifest=str(metadata.resolve()))


def copy_verified(files, evidence, destination):
    destination.mkdir(parents=True, exist_ok=False)
    for name, source in sorted(files.items()):
        target = destination / relative(name)
        target.parent.mkdir(parents=True, exist_ok=True)
        shutil.copyfile(source, target)
        target.chmod(source.stat().st_mode & 0o777)
        if digest(target) != evidence[name]["sha256"] or digest(source) != evidence[name]["sha256"]:
            raise ValueError(f"input changed during snapshot: {source}")


def tools_for(game, versions):
    result = {}
    for directory in [*(game / "build/compilers" / relative(v) for v in versions),
                      game / "build/binutils", game / "build/tools"]:
        if not directory.is_dir():
            raise ValueError(f"missing configured tool directory: {directory}")
        for path in sorted(directory.rglob("*")):
            if path.is_file():
                result[str(path.relative_to(game / "build"))] = path
    for required in ["tools/wibo", "tools/dtk", "tools/sjiswrap.exe", "tools/objdiff-cli",
                     "binutils/powerpc-eabi-as", "compilers/GC/2.7/mwldeppc.exe",
                     *(f"compilers/{v}/mwcceppc.exe" for v in versions)]:
        if required not in result:
            raise ValueError(f"missing actual tool: {required}")
    return result


def commands_safe(text, original_game):
    if any(word in text for word in ["download_tool.py", "git submodule", "curl ", "wget "]):
        raise ValueError("build would download/fetch tools or sources")
    if str(original_game.resolve()) in text:
        raise ValueError("build command references original game tree")


def run(command, cwd, log, timeout):
    start = time.monotonic()
    with Path(log).open("wb") as stream:
        stream.write((json.dumps(command) + "\n").encode())
        stream.flush()
        try:
            process = subprocess.Popen(command, cwd=cwd, stdout=stream, stderr=subprocess.STDOUT,
                                       start_new_session=True)
            try:
                rc = process.wait(timeout=timeout)
            except subprocess.TimeoutExpired:
                import signal
                os.killpg(process.pid, signal.SIGKILL)
                process.wait()
                return dict(command=command, rc=None, timeout=True, seconds=time.monotonic() - start)
        except OSError as exc:
            return dict(command=command, rc=None, error=str(exc), seconds=time.monotonic() - start)
    return dict(command=command, rc=rc, seconds=time.monotonic() - start)


def role_build(game, tools, version, jobs, timeout, original_game, logs, expected_graph=None):
    """Execute the real project graph; all configured compiler edges are additional targets."""
    logs.mkdir()
    configure = [sys.executable, "configure.py", "--version", version, "--map",
                 "--compilers", str(tools / "compilers"), "--binutils", str(tools / "binutils"),
                 "--wrapper", str(tools / "tools/wibo"), "--dtk", str(tools / "tools/dtk"),
                 "--objdiff", str(tools / "tools/objdiff-cli"), "--sjiswrap", str(tools / "tools/sjiswrap.exe")]
    stages = []
    stages.append(run(configure, game, logs / "configure.log", timeout))
    if stages[-1]["rc"] != 0:
        return dict(stages=stages, status="configure_failed")
    # Fresh DTK split/config is required before the full compiler graph exists.
    first = subprocess.run(["ninja", "-t", "commands", "build.ninja"], cwd=game, capture_output=True, text=True, check=True)
    commands_safe(first.stdout, original_game)
    stages.append(run(["ninja", "-j", str(jobs), "build.ninja"], game, logs / "split-configure.log", timeout))
    if stages[-1]["rc"] != 0:
        return dict(stages=stages, status="split_configure_failed")
    graph = plan(game / "build.ninja")
    (logs / "graph.json").write_text(json.dumps(graph, indent=2) + "\n")
    if (not graph["units"] or not graph["links"] or not graph["map_outputs"] or
            not any(p.endswith("main.dol") for p in graph["artifacts"])):
        raise ValueError("incomplete real game compiler/link/output graph")
    if expected_graph is not None:
        def link_choices(value):
            maps = set(value["map_outputs"])
            return [dict(link, outputs=[name for name in link["outputs"] if name not in maps])
                    for link in value["links"]]

        if (graph["units"] != expected_graph["units"] or graph["checks"] != expected_graph["checks"] or
                link_choices(graph) != link_choices(expected_graph)):
            raise ValueError("fresh game graph differs from frozen preflight compiler/link corpus")
    targets = sorted({p for unit in graph["units"] for p in unit["outputs"]})
    # No explicit default target here: preserve the authentic default graph as well.
    listing = subprocess.run(["ninja", "-t", "commands", *targets, "all_source", *graph["checks"]],
                             cwd=game, capture_output=True, text=True, check=True)
    commands_safe(listing.stdout, original_game)
    (logs / "commands.txt").write_text(listing.stdout)
    default_commands = subprocess.run(["ninja", "-t", "commands"], cwd=game,
                                      capture_output=True, text=True, check=True)
    commands_safe(default_commands.stdout, original_game)
    (logs / "default-commands.txt").write_text(default_commands.stdout)
    stages.append(run(["ninja", "-j", str(jobs), "-k", "0", *targets, "all_source", *graph["checks"]],
                      game, logs / "compile-link-check.log", timeout))
    stages.append(run(["ninja", "-j", str(jobs), "-k", "0"], game, logs / "default.log", timeout))
    # Independently invoke the project's authentic expected-SHA tool after the default graph.
    expected = run([str(tools / "tools/dtk"), "shasum", "-c", f"config/{version}/build.sha1"],
                   game, logs / "expected-sha.log", timeout)
    stages.append(expected)
    files = graph["artifacts"] + targets
    artifacts = {name: dict(sha1=digest(game / name, "sha1"), sha256=digest(game / name),
                            size=(game / name).stat().st_size) if (game / name).is_file() else None for name in files}
    return dict(stages=stages, graph=graph, files=artifacts, expected_sha_ok=expected["rc"] == 0,
                strict_per_unit_diagnostics_captured=False, whole_build_logs_retained=True,
                status="ok" if all(s["rc"] == 0 for s in stages) else "build_or_expected_sha_failed")


def compare_roles(retail, candidate):
    reasons = []
    if retail.get("status") != "ok":
        reasons.append("retail_source_baseline_failed; candidate diagnosis is not established")
    if candidate.get("status") != "ok":
        reasons.append("candidate_build_or_expected_sha_failed")
    if retail.get("graph") != candidate.get("graph"):
        reasons.append("compiler/link choices differ")
    names = sorted(set(retail.get("files", {})) | set(candidate.get("files", {})))
    comparisons = {}
    for name in names:
        left, right = retail.get("files", {}).get(name), candidate.get("files", {}).get(name)
        equal = left is not None and right is not None and left == right
        comparisons[name] = dict(retail=left, candidate=right, equal=equal)
        if not equal:
            reasons.append("missing_or_different:" + name)
    if not names or not any(name.endswith("main.dol") for name in names):
        reasons.append("missing_complete_game_artifacts")
    return dict(pass_=not reasons, reasons=reasons, comparisons=comparisons,
                fully_source_linked=bool(retail.get("graph")) and
                all(not any(x["kind"] in {"retail-object", "assembly", "other"} for x in link["inputs"])
                    for link in retail.get("graph", {}).get("links", [])))


def preflight(args):
    game = args.game.resolve()
    if not (game / "extern/gameware/rw3.6.0.3/src").is_dir():
        raise ValueError("missing existing gameware submodule; fetching is forbidden")
    graph = plan(game / "build.ninja")
    versions = sorted({unit["version"] for unit in graph["units"]})
    if "GC/2.7" not in versions:
        raise ValueError("no actual GC2.7 compiler corpus")
    tools = tools_for(game, versions)
    files = input_files(game, args.version)
    if sum(p.stat().st_size for p in files.values()) > 4 << 30:
        raise ValueError("private input snapshot exceeds 4 GiB")
    status = subprocess.run(["git", "status", "--short"], cwd=game, capture_output=True, text=True)
    return dict(game=str(game), version=args.version, graph=graph, working_tree_status=status.stdout,
                inputs=manifest(files), tools=manifest(tools),
                supported_link_mode="default; --non-matching is not an all-source switch")


def scope_verified():
    if os.getpriority(os.PRIO_PROCESS, 0) < 10:
        raise ValueError("whole-game process is not niced to at least 10")
    paths = [line.split(":", 2)[2] for line in Path("/proc/self/cgroup").read_text().splitlines() if line.startswith("0::")]
    if not paths:
        raise ValueError("cannot verify cgroup-v2 memory cap")
    limits = []
    node = Path("/sys/fs/cgroup") / paths[0].lstrip("/")
    while node.is_relative_to(Path("/sys/fs/cgroup")):
        if (node / "memory.max").is_file():
            value = (node / "memory.max").read_text().strip()
            if value != "max":
                limits.append(int(value))
        if node == Path("/sys/fs/cgroup"):
            break
        node = node.parent
    if not limits or min(limits) > LIMIT:
        raise ValueError("cannot verify a <=6GiB memory cap")


def whole(args):
    scope_verified()
    if not re.fullmatch(r"[0-9a-f]{40}", args.compiler_revision or ""):
        raise ValueError("pinned compiler source revision must be a full commit SHA")
    out = args.output.resolve()
    if not out.is_relative_to(Path("/tmp")) or out.exists() or out.is_relative_to(args.game.resolve()):
        raise ValueError("output must be a new private /tmp directory outside the game")
    out.mkdir()
    result = dict(kind="whole-game", compiler_revision=args.compiler_revision,
                  diagnostics_equality="unverified: combined Ninja logs are not strict per-unit diagnostics",
                  selection_authority="externally pinned; this runner does not certify transitive compiler data/algorithms",
                  comparison=dict(pass_=False, reasons=["incomplete run"]))
    roles = {}
    try:
        frozen_image, image, pin = freeze_hybrid(args.hybrid, args.hybrid_manifest, out / "hybrid-pin")
        selection_bytes = args.hybrid_provenance.read_bytes() if args.hybrid_provenance else None
        if selection_bytes is not None:
            selection = json.loads(selection_bytes)
            if args.hybrid_provenance.read_bytes() != selection_bytes:
                raise ValueError("selection provenance changed while pinning")
            (out / "hybrid-pin/selection-provenance.json").write_bytes(selection_bytes)
            result["selection_provenance"] = selection
            result["selection_provenance_sha256"] = hashlib.sha256(selection_bytes).hexdigest()
        evidence = preflight(args)
        result.update(hybrid_pin=pin, hybrid_manifest=image, preflight=evidence)
        (out / "provenance.json").write_text(json.dumps(result, indent=2) + "\n")
        files = input_files(args.game.resolve(), args.version)
        versions = sorted({u["version"] for u in evidence["graph"]["units"]})
        tools = tools_for(args.game.resolve(), versions)
        copy_verified(files, evidence["inputs"], out / "snapshot")
        copy_verified(tools, evidence["tools"], out / "tools-snapshot")
        # Immutable bytes for both roles: no original tree/build objects reused.
        for role in ["retail", "candidate"]:
            base = out / role
            base.mkdir()
            shutil.copytree(out / "snapshot", base / "game")
            shutil.copytree(out / "tools-snapshot", base / "tools")
            if role == "candidate":
                shutil.copyfile(frozen_image, base / "tools/compilers/GC/2.7/mwcceppc.exe")
            before_tools = manifest(tool_files(base / "tools"))
            for key, record in evidence["tools"].items():
                wanted = pin["image_sha256"] if role == "candidate" and key == "compilers/GC/2.7/mwcceppc.exe" else record["sha256"]
                if before_tools[key]["sha256"] != wanted:
                    raise ValueError("tool freeze mismatch: " + key)
            before_inputs = manifest(input_files(base / "game", args.version))
            if content_manifest(before_inputs) != content_manifest(evidence["inputs"]):
                raise ValueError("role source bytes differ before execution")
            (base / "input-manifest.json").write_text(json.dumps(before_inputs, indent=2) + "\n")
            (base / "tool-manifest.json").write_text(json.dumps(before_tools, indent=2) + "\n")
            try:
                roles[role] = role_build(base / "game", base / "tools", args.version, args.jobs,
                                         args.timeout, args.game, base / "logs", evidence["graph"])
            except (ValueError, OSError, subprocess.CalledProcessError) as exc:
                roles[role] = dict(status="validation_failed", error=str(exc))
            try:
                after_inputs = manifest(input_files(base / "game", args.version))
                after_tools = manifest(tool_files(base / "tools"))
                roles[role].update(inputs_unchanged=content_manifest(after_inputs) == content_manifest(before_inputs),
                                   tools_unchanged=content_manifest(after_tools) == content_manifest(before_tools))
                (base / "final-input-manifest.json").write_text(json.dumps(after_inputs, indent=2) + "\n")
                (base / "final-tool-manifest.json").write_text(json.dumps(after_tools, indent=2) + "\n")
                if not roles[role]["inputs_unchanged"] or not roles[role]["tools_unchanged"]:
                    roles[role]["status"] = "role_input_or_tool_mutation"
            except (ValueError, OSError) as exc:
                roles[role].update(status="role_integrity_check_failed", integrity_error=str(exc))
            (base / "results.json").write_text(json.dumps(roles[role], indent=2) + "\n")
        result.update(roles=roles, comparison=compare_roles(roles["retail"], roles["candidate"]))
    except (ValueError, OSError, subprocess.CalledProcessError) as exc:
        result.update(roles=roles, error=str(exc))
        result["comparison"] = dict(pass_=False, reasons=["validation blocked: " + str(exc)])
    finally:
        if "evidence" in locals():
            try:
                final_inputs = manifest(input_files(args.game.resolve(), args.version))
                final_tools = manifest(tools_for(args.game.resolve(), sorted({u["version"] for u in evidence["graph"]["units"]})))
                result.update(original_inputs_unchanged=final_inputs == evidence["inputs"],
                              original_tools_unchanged=final_tools == evidence["tools"])
                (out / "original-final-input-manifest.json").write_text(json.dumps(final_inputs, indent=2) + "\n")
                (out / "original-final-tool-manifest.json").write_text(json.dumps(final_tools, indent=2) + "\n")
                if not result["original_inputs_unchanged"] or not result["original_tools_unchanged"]:
                    result["comparison"]["pass_"] = False
                    result["comparison"]["reasons"].append("original game input/tools changed during run")
            except (ValueError, OSError) as exc:
                result["original_integrity_error"] = str(exc)
                result["comparison"]["pass_"] = False
                result["comparison"]["reasons"].append("original input/tool integrity verification failed")
        (out / "results.json").write_text(json.dumps(result, indent=2) + "\n")
    print(json.dumps(dict(output=str(out), **result["comparison"]), indent=2))
    return 0 if result["comparison"]["pass_"] else 1


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("command", choices=["preflight", "whole"])
    parser.add_argument("--game", type=Path, default=Path.home() / "projects/mk/mk-deception")
    parser.add_argument("--version", default="GQNE5D")
    parser.add_argument("--jobs", type=int, choices=range(1, 5), default=4)
    parser.add_argument("--timeout", type=int, default=3600)
    parser.add_argument("--output", type=Path)
    parser.add_argument("--hybrid", type=Path)
    parser.add_argument("--hybrid-manifest", type=Path)
    parser.add_argument("--compiler-revision")
    parser.add_argument("--hybrid-provenance", type=Path, help="external selector qualification, retained verbatim")
    parser.add_argument("--scoped", action="store_true", help=argparse.SUPPRESS)
    args = parser.parse_args()
    try:
        if args.command == "preflight":
            print(json.dumps(preflight(args), indent=2))
            return 0
        if not all([args.output, args.hybrid, args.hybrid_manifest]) or args.timeout <= 0:
            parser.error("whole requires output, hybrid, hybrid-manifest and positive timeout")
        if not args.scoped:
            if os.getpriority(os.PRIO_PROCESS, 0) < 10:
                os.setpriority(os.PRIO_PROCESS, 0, 10)
            os.execvp(SCOPE[0], [*SCOPE, sys.executable, str(Path(__file__).resolve()), *sys.argv[1:], "--scoped"])
        return whole(args)
    except (ValueError, OSError, subprocess.CalledProcessError) as exc:
        print(str(exc), file=sys.stderr)
        return 2


if __name__ == "__main__":
    raise SystemExit(main())
