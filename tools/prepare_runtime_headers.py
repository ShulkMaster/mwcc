#!/usr/bin/env python3
"""Import the authenticated MSL new header into a private build directory."""
import argparse
import hashlib
from pathlib import Path
import tempfile

AUTHENTIC_SHA256 = "d515328569843dfaf873ecd3574f30e8b105398c8e167b74f7bac763da34aebd"
SOURCE = Path("msl/MSL_Cpp/MSL_Common/Include/new")


def prepare(library, output):
    source = library / SOURCE
    data = source.read_bytes()
    if hashlib.sha256(data).hexdigest() != AUTHENTIC_SHA256:
        raise ValueError("unexpected authentic MSL new header SHA256")
    if output.resolve().is_relative_to(library.resolve()) or output.is_symlink():
        raise ValueError("output must be private, outside the library cache")
    old = b'\t\tvirtual const char* what () const _MSL_THROW {return "Allocation Failure";}'
    include = b"#include <mslconfig>"
    if data.count(old) != 1 or data.count(include) != 1:
        raise ValueError("unexpected canonical bad_alloc declaration")
    body = (b'\t\tvirtual const char* what () const _MSL_THROW {\r'
            b'#if VERSION >= VERSION_GC_1_3\r'
            b'\t\t\treturn "bad_alloc";\r'
            b'#else\r'
            b'\t\t\treturn "Allocation Failure";\r'
            b'#endif\r\t\t}')
    generated = data.replace(include, b'#include "version.h"\r' + include).replace(old, body)
    if source.read_bytes() != data:
        raise ValueError("authentic MSL header changed during import")
    output.parent.mkdir(parents=True, exist_ok=True)
    if not output.exists() or output.read_bytes() != generated:
        with tempfile.NamedTemporaryFile(dir=output.parent, prefix=".new-", delete=False) as stream:
            temporary = Path(stream.name)
            stream.write(generated)
        try:
            temporary.replace(output)
        finally:
            temporary.unlink(missing_ok=True)
    # The base header is produced by the existing lib/ok import, so a depfile
    # tracks it without inventing a separate download edge for its filename.
    def escape(path):
        return str(path).replace("\\", "\\\\").replace(" ", "\\ ").replace("#", "\\#")
    output.with_name(output.name + ".d").write_text(f"{escape(output)}: {escape(source)}\n")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("library", type=Path)
    parser.add_argument("output", type=Path)
    args = parser.parse_args()
    try:
        prepare(args.library, args.output)
    except (OSError, ValueError) as exc:
        parser.exit(1, str(exc) + "\n")


if __name__ == "__main__":
    main()
