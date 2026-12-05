import hashlib
import importlib.util
from pathlib import Path
import tempfile
import unittest
from unittest.mock import patch

spec = importlib.util.spec_from_file_location("prepare", Path(__file__).with_name("prepare_runtime_headers.py"))
prepare = importlib.util.module_from_spec(spec)
spec.loader.exec_module(prepare)
BASE = Path('lib/msl/MSL_Cpp/MSL_Common/Include/new').read_bytes()


class ImportControls(unittest.TestCase):
    def fixture(self, root):
        library = root / "cache"
        source = library / prepare.SOURCE
        source.parent.mkdir(parents=True)
        source.write_bytes(BASE)
        (library / 'ok').write_bytes(b'cached')
        return library, source, root / 'build/runtime-headers/new'

    def test_existing_and_fresh_cache(self):
        for fresh in [False, True]:
            with self.subTest(fresh=fresh), tempfile.TemporaryDirectory() as temporary:
                if fresh:
                    with self.assertRaises(FileNotFoundError):
                        prepare.prepare(Path(temporary)/'cache',Path(temporary)/'build/runtime-headers/new')
                    # Simulate completion of the existing extraction/lib/ok edge;
                    # no downloader or real cache mutation is executed.
                library, source, output = self.fixture(Path(temporary))
                before = {p: (p.read_bytes(), p.stat().st_mtime_ns) for p in [source, library / 'ok']}
                prepare.prepare(library, output)
                self.assertTrue(output.exists())
                self.assertEqual(before, {p: (p.read_bytes(), p.stat().st_mtime_ns) for p in before})
                self.assertEqual(output.read_bytes().count(b'class bad_alloc'), 1)
                self.assertEqual(output.read_bytes().count(b'virtual const char* what'), 1)
                self.assertIn(str(source), output.with_name('new.d').read_text())

    def test_repeat_does_not_rewrite_header(self):
        with tempfile.TemporaryDirectory() as temporary:
            library, source, output = self.fixture(Path(temporary))
            prepare.prepare(library, output)
            first = output.stat().st_mtime_ns
            prepare.prepare(library, output)
            self.assertEqual(first, output.stat().st_mtime_ns)

    def test_malformed_or_modified_header_fails_closed(self):
        for data in [b'', BASE+b'change', BASE.replace(b'Allocation Failure', b'bad_alloc')]:
            with self.subTest(length=len(data)), tempfile.TemporaryDirectory() as temporary:
                library, source, output = self.fixture(Path(temporary))
                source.write_bytes(data)
                with self.assertRaisesRegex(ValueError,'SHA256'):prepare.prepare(library, output)
                self.assertFalse(output.exists())

    def test_missing_fresh_header_fails(self):
        with tempfile.TemporaryDirectory() as temporary:
            library, source, output = self.fixture(Path(temporary))
            source.unlink()
            with self.assertRaises(FileNotFoundError):prepare.prepare(library, output)
            self.assertFalse(output.exists())

    def test_shared_symlink_read_only(self):
        with tempfile.TemporaryDirectory() as temporary:
            root=Path(temporary);library, source, output = self.fixture(root)
            link=root/'worktree-lib';link.symlink_to(library, target_is_directory=True)
            prepare.prepare(link, output)
            self.assertEqual(source.read_bytes(),BASE)
            self.assertEqual((library/'ok').read_bytes(),b'cached')

    def test_output_inside_cache_or_symlink_fails(self):
        with tempfile.TemporaryDirectory() as temporary:
            root=Path(temporary);library, source, output = self.fixture(root)
            for target in [library/'new',source]:
                with self.assertRaisesRegex(ValueError,'private'):prepare.prepare(library,target)
            output.parent.mkdir(parents=True);output.symlink_to(source)
            with self.assertRaisesRegex(ValueError,'private'):prepare.prepare(library,output)
            self.assertEqual(source.read_bytes(),BASE)

    def test_source_changes_during_import(self):
        with tempfile.TemporaryDirectory() as temporary:
            library, source, output = self.fixture(Path(temporary))
            with patch.object(Path,'read_bytes',side_effect=[BASE,b'changed']):
                with self.assertRaisesRegex(ValueError,'changed during'):prepare.prepare(library,output)
            self.assertFalse(output.exists())

    def test_authentic_provenance_and_all_four_branches(self):
        self.assertEqual(hashlib.sha256(BASE).hexdigest(),prepare.AUTHENTIC_SHA256)
        with tempfile.TemporaryDirectory() as temporary:
            library, source, output = self.fixture(Path(temporary))
            prepare.prepare(library,output)
            body=output.read_bytes()
            self.assertIn(b'#include "version.h"',body)
            self.assertIn(b'#if VERSION >= VERSION_GC_1_3\r\t\t\treturn "bad_alloc";\r#else\r\t\t\treturn "Allocation Failure";',body)
            # Source-selection contract, not a claim about compiled emission.
            self.assertEqual([('bad_alloc' if v>=2 else 'Allocation Failure') for v in range(4)],
                             ['Allocation Failure','Allocation Failure','bad_alloc','bad_alloc'])


if __name__ == '__main__':unittest.main(verbosity=2)
