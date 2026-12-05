"""Relocation-resolution tests using small original-image fixtures."""
import struct
import unittest

from compare import GRAPH_BYTE_LIMIT, GRAPH_NODE_LIMIT, resolve_function


class OriginalImage:
    image_base = 0x400000

    def __init__(self, blocks):
        self.blocks = blocks

    def read(self, address, size):
        for start, data in self.blocks.items():
            offset = address - start
            if 0 <= offset and offset + size <= len(data):
                return data[offset:offset + size]
        raise ValueError("unmapped original address")

    def exception_boundary(self, name):
        return None

    def data_fixup(self, address):
        return False

    def section_for_address(self, address):
        from types import SimpleNamespace
        for start, data in self.blocks.items():
            if start <= address < start + len(data):
                return SimpleNamespace(virtual_address=start, file_size=len(data), virtual_size=len(data))
        raise ValueError("unmapped original address")

    def contains(self, address, needle):
        try:
            return self.read(address, len(needle)) == needle
        except ValueError:
            return False

    def find(self, needle, limit=None):
        found = []
        for start, data in self.blocks.items():
            offset = -1
            while (offset := data.find(needle, offset + 1)) >= 0:
                found.append(start + offset)
                if limit and len(found) == limit:
                    return found
        return found


def candidate(literal, name="_@1", section=2):
    symbols = {
        0: dict(name="_function", value=0, section=1, type=0x20, storage=2),
        1: dict(name=name, value=0, section=section, type=0, storage=3),
    }
    sections = [dict(code=True, data=bytes(4), relocs=[(0, 1, 6)]),
                dict(code=False, data=literal, relocs=[])]
    return symbols, sections


class LiteralResolutionTests(unittest.TestCase):
    def test_generated_labels_collide_across_translation_units(self):
        original = OriginalImage({0x500000: b"alpha\0", 0x500010: b"beta\0"})
        for literal, address in ((b"alpha\0", 0x500000), (b"beta\0", 0x500010)):
            body, _ = resolve_function(*candidate(literal), "_function", 0x401000,
                                       {"_@1": 0x500000}, original, content_literals=True)
            self.assertEqual(body, struct.pack("<I", address))

    def test_numeric_local_label_cannot_hide_unrecoverable_data(self):
        original = OriginalImage({0x500000: b"old table\0"})
        with self.assertRaisesRegex(ValueError, "unbound literal"):
            resolve_function(*candidate(b"new table\0"), "_function", 0x401000,
                             {"_@1": 0x500000}, original, content_literals=True)

    def test_ambiguous_literal_uses_original_function_reference(self):
        original = OriginalImage({0x401000: struct.pack("<I", 0x500010),
                                  0x500000: b"same\0", 0x500010: b"same\0"})
        body, _ = resolve_function(*candidate(b"same\0", name="@1"), "_function", 0x401000,
                                   {"@1": 0x500000}, original, 4, content_literals=True)
        self.assertEqual(body, struct.pack("<I", 0x500010))

    def test_external_binding_remains_authoritative(self):
        body, _ = resolve_function(*candidate(b"", section=0), "_function", 0x401000,
                                   {"_@1": 0x500010}, OriginalImage({}), content_literals=True)
        self.assertEqual(body, struct.pack("<I", 0x500010))

    def test_static_binding_without_its_contents_is_not_the_objects(self):
        with self.assertRaisesRegex(ValueError, "unbound literal"):
            resolve_function(*candidate(b"data", name="_storage"), "_function", 0x401000,
                             {"_storage": 0x500010}, OriginalImage({}), content_literals=True)

    def test_static_binding_holding_other_contents_resolves_by_contents(self):
        original = OriginalImage({0x500000: b"old\0", 0x500010: b"new\0"})
        body, _ = resolve_function(*candidate(b"new\0"), "_function", 0x401000,
                                   {"_@1": 0x500000}, original)
        self.assertEqual(body, struct.pack("<I", 0x500010))



class FailClosedLiteralTests(unittest.TestCase):
    def resolve(self, literal, relocs=(), bindings=None, original=None):
        symbols, sections = candidate(literal, name="_record")
        symbols[2] = dict(name="_nested", value=0, section=3, type=0, storage=3)
        sections[1]["relocs"] = list(relocs)
        sections.append(dict(code=False, data=b"unrelated", relocs=[]))
        original = original or OriginalImage({0x401000: struct.pack("<I", 0x500000),
                                              0x500000: b"ABCD"})
        return resolve_function(symbols, sections, "_function", 0x401000,
                                bindings or {}, original, 4)

    def test_unresolved_nested_data_chain(self):
        with self.assertRaisesRegex(ValueError, "native fixup mismatch"):
            self.resolve(b"xxxx", [(0, 2, 6)])

    def test_unsupported_and_crossing_nested_relocations(self):
        for literal, reloc in ((b"xxxx", (0, 2, 20)), (b"xx", (0, 2, 6))):
            with self.subTest(reloc=reloc), self.assertRaisesRegex(ValueError, "invalid literal graph"):
                self.resolve(literal, [reloc])

    def test_empty_unbound_record(self):
        with self.assertRaisesRegex(ValueError, "unbound literal"):
            self.resolve(b"")

    def test_complete_nonmatching_record(self):
        with self.assertRaisesRegex(ValueError, "unbound literal"):
            self.resolve(b"WXYZ")

    def test_complete_matching_record(self):
        body, _ = self.resolve(b"ABCD")
        self.assertEqual(body, struct.pack("<I", 0x500000))

    def test_unmapped_zero_payload_raises_value_error(self):
        original = OriginalImage({0x401000: struct.pack("<I", 0x600000)})
        with self.assertRaisesRegex(ValueError, "unmapped original address"):
            self.resolve(bytes(4), original=original)

    def test_real_zero_filled_virtual_tail(self):
        from types import SimpleNamespace
        class ZeroTail(OriginalImage):
            def section_for_address(self, address):
                if 0x600000 <= address < 0x600020:
                    return SimpleNamespace(virtual_address=0x600000, file_size=0, virtual_size=32)
                raise ValueError("unmapped original address")
        original = ZeroTail({0x401000: struct.pack("<I", 0x600000)})
        body, _ = self.resolve(bytes(4), original=original)
        self.assertEqual(body, struct.pack("<I", 0x600000))

    def test_explicitly_resolved_empty_boundary(self):
        body, _ = self.resolve(b"", bindings={"_record": 0x500000})
        self.assertEqual(body, struct.pack("<I", 0x500000))


class RetailStartupTests(unittest.TestCase):
    def test_all_four_authentic_boundaries_and_complete_startup(self):
        import json
        from pathlib import Path
        from compare import original, read_object, base_relocations
        versions = ("GC_1_2_5", "GC_1_2_5n", "GC_1_3", "GC_2_7")
        for version in versions:
            with self.subTest(version=version):
                path = Path(f"build/{version}/compiled/src/runtime/maincrt.c.obj")
                if not path.exists():
                    self.skipTest("existing capped-build startup objects required")
                _, image = original(version)
                symbols, sections = read_object(path)
                addresses = {name: int(value, 0) for name, value in
                             json.loads(Path(f"config/{version}/bindings.json").read_text()).items()}
                for function in json.loads(Path(f"config/{version}/functions.json").read_text()):
                    addresses["_" + function["name"]] = int(function["address"], 0)
                for name in ("__PcToActionStart", "__PcToActionEnd", "_ExceptionTables", "ExceptionTables"):
                    addresses.pop(name, None)
                body, resolutions = resolve_function(symbols, sections, "_mainCRTStartup", 0x401000,
                                                     addresses, image, 104)
                self.assertEqual(len(body), 104)
                self.assertEqual(body, image.read(0x401000, 104))
                self.assertEqual({0x401000 + r["offset"] for r in resolutions if r["kind"] == 6},
                                 {a for a in base_relocations(image) if 0x401000 <= a < 0x401068})
                start = image.exception_boundary("__PcToActionStart")
                end = image.exception_boundary("__PcToActionEnd")
                self.assertLess(start, end)
                self.assertEqual(image.read(end, 4), bytes.fromhex("ffffffff"))
                self.assertIsNone(image.exception_boundary("_unrelated"))

from types import SimpleNamespace

class Image:
    image_base = 4194304

    def __init__(self, blocks, fixups):
        self.blocks = blocks
        self.fixups = set(fixups)

    def read(self, a, n):
        for start, data in self.blocks.items():
            if start <= a and a + n <= start + len(data):
                return data[a - start:a - start + n]
        raise ValueError('unmapped native payload')

    def section_for_address(self, a):
        for start, data in self.blocks.items():
            if start <= a < start + len(data):
                return SimpleNamespace(virtual_address=start, virtual_size=len(data), file_size=len(data))
        raise ValueError('unmapped native payload')

    def data_fixup(self, a):
        return a in self.fixups

    def exception_boundary(self, n):
        return None

    def find(self, b, limit=None):
        return []

    def contains(self, a, b):
        return False

class GraphTests(unittest.TestCase):

    def setUp(self):
        self.sy = {0: dict(name='_f', value=0, section=1, type=32, storage=2), 1: dict(name='_root', value=0, section=2, type=0, storage=3), 2: dict(name='_nested', value=0, section=3, type=0, storage=3)}
        self.secs = [dict(code=True, data=bytes(4), relocs=[(0, 1, 6)]), dict(code=False, data=bytes(4) + b'TAIL', relocs=[(0, 2, 6)]), dict(code=False, data=b'valid\x00', relocs=[])]
        self.im = Image({4198400: struct.pack('<I', 5242880), 5242880: struct.pack('<I', 5243136) + b'TAIL', 5243136: b'valid\x00'}, [5242880])

    def run_graph(self, bindings=None):
        return resolve_function(self.sy, self.secs, '_f', 4198400, bindings or {}, self.im, 4)

    def test_complete_graph_duplicate_payload_not_unique(self):
        self.im.blocks[5243392] = b'valid\x00'
        body, _ = self.run_graph()
        self.assertEqual(body, self.im.read(4198400, 4))

    def test_full_tail_mismatch(self):
        self.im.blocks[5242880] = struct.pack('<I', 5243136) + b'FAIL'
        with self.assertRaisesRegex(ValueError, 'contents differ'):
            self.run_graph()

    def test_nested_payload_mismatch(self):
        self.im.blocks[5243136] = b'wrong\x00'
        with self.assertRaisesRegex(ValueError, 'contents differ'):
            self.run_graph()

    def test_unknown_external(self):
        self.sy[2]['section'] = 0
        with self.assertRaisesRegex(ValueError, 'unbound graph reference'):
            self.run_graph()

    def test_empty_nested(self):
        self.secs[2]['data'] = b''
        with self.assertRaisesRegex(ValueError, 'empty or invalid'):
            self.run_graph()

    def test_rtti_nonzero_relocation_vs_native_zero(self):
        self.im.blocks[5242880] = bytes(4) + b'TAIL'
        self.im.fixups.clear()
        with self.assertRaisesRegex(ValueError, 'fixup mismatch'):
            self.run_graph()

    def test_crossing_relocation(self):
        self.secs[1]['relocs'] = [(6, 2, 6)]
        with self.assertRaisesRegex(ValueError, 'invalid literal graph'):
            self.run_graph()

    def test_unsupported_kind(self):
        self.secs[1]['relocs'] = [(0, 2, 20)]
        with self.assertRaisesRegex(ValueError, 'invalid literal graph'):
            self.run_graph()

    def test_overlapping_relocations(self):
        self.secs[1]['relocs'] = [(0, 2, 6), (1, 2, 6)]
        with self.assertRaisesRegex(ValueError, 'overlapping'):
            self.run_graph()

    def test_extra_native_fixup_inside_field(self):
        self.im.fixups.add(5242881)
        with self.assertRaisesRegex(ValueError, 'unexpected native'):
            self.run_graph()

    def test_explicit_binding_validated(self):
        self.sy[2]['section'] = 0
        self.run_graph({'_nested': 5243136})
        with self.assertRaisesRegex(ValueError, 'reference differs'):
            self.run_graph({'_nested': 5243392})

    def test_full_range_not_read_across_section(self):
        self.im.blocks[5242880] = struct.pack('<I', 5243136)
        with self.assertRaisesRegex(ValueError, 'crosses native section'):
            self.run_graph()

    def test_cycle_validated_and_no_recursion_loop(self):
        self.secs[2]['data'] = bytes(4) + b'NODE'
        self.secs[2]['relocs'] = [(0, 1, 6)]
        self.im.blocks[5243136] = struct.pack('<I', 5242880) + b'NODE'
        self.im.fixups.add(5243136)
        self.run_graph()
        self.im.blocks[5243136] = struct.pack('<I', 5242880) + b'FAIL'
        with self.assertRaisesRegex(ValueError, 'contents differ'):
            self.run_graph()

    def test_compiled_relocation_past_native_extent(self):
        self.secs[0]['data'] = bytes(8)
        self.secs[0]['relocs'] = [(4, 1, 6)]
        with self.assertRaises(ValueError):
            self.run_graph()

    def test_rva_field_without_native_highlow(self):
        self.secs[1]['relocs'] = [(0, 2, 7)]
        self.im.blocks[5242880] = struct.pack('<I', 1048832) + b'TAIL'
        self.im.fixups.clear()
        self.run_graph()
        self.im.fixups.add(5242880)
        with self.assertRaisesRegex(ValueError, 'fixup mismatch'):
            self.run_graph()



class GraphEdgeCaseTests(unittest.TestCase):
    setUp = GraphTests.setUp
    run_graph = GraphTests.run_graph

    def test_file_tail_cannot_read_next_physical_section(self):
        class PhysicalOverread(Image):
            def section_for_address(self, address):
                if address == 0x500000:
                    return SimpleNamespace(virtual_address=address, virtual_size=8, file_size=4)
                return super().section_for_address(address)
        self.im = PhysicalOverread(self.im.blocks, self.im.fixups)
        with self.assertRaisesRegex(ValueError, 'crosses native section'):
            self.run_graph()

    def test_native_fixup_crossing_start(self):
        for offset in (-3, -2, -1):
            with self.subTest(offset=offset):
                self.im.fixups.add(0x500000 + offset)
                with self.assertRaisesRegex(ValueError, 'unexpected native'):
                    self.run_graph()
                self.im.fixups.remove(0x500000 + offset)

    def test_nested_generated_binding_cannot_hide_different_contents(self):
        self.sy[2]['name'] = '_@99'
        self.im.blocks[0x500100] = b'wrong\0'
        with self.assertRaisesRegex(ValueError, 'contents differ'):
            resolve_function(self.sy, self.secs, '_f', 0x401000, {'_@99': 0x500100},
                             self.im, 4, content_literals=True)

    def test_nested_generated_binding_is_ignored_for_matching_contents(self):
        self.sy[2]['name'] = '_@99'
        body, _ = resolve_function(self.sy, self.secs, '_f', 0x401000, {'_@99': 0x500200},
                                   self.im, 4, content_literals=True)
        self.assertEqual(body, self.im.read(0x401000, 4))

    def test_real_named_binding_still_delegates(self):
        self.sy[2]['name'] = '_real_global'
        self.im.blocks[0x500100] = b'wrong\0'
        body, _ = resolve_function(self.sy, self.secs, '_f', 0x401000,
                                   {'_real_global': 0x500100}, self.im, 4, content_literals=True)
        self.assertEqual(body, self.im.read(0x401000, 4))

    def test_deep_graph_limit(self):
        nodes = 34
        self.secs[1:] = []
        self.im.blocks = {0x401000: struct.pack('<I', 0x500000)}
        self.im.fixups = set()
        for n in range(nodes):
            index = n + 1
            self.sy[index] = dict(name=f'_node{n}', value=0, section=index + 1, type=0, storage=3)
            address = 0x500000 + n * 32
            last = n == nodes - 1
            self.secs.append(dict(code=False, data=b'END!' if last else bytes(4),
                                  relocs=[] if last else [(0, index + 1, 6)]))
            self.im.blocks[address] = b'END!' if last else struct.pack('<I', address + 32)
            if not last:
                self.im.fixups.add(address)
        with self.assertRaisesRegex(ValueError, 'validation limit'):
            self.run_graph()

    def test_wide_graph_node_limit(self):
        children = GRAPH_NODE_LIMIT
        self.secs[1:] = [dict(code=False, data=bytes(children * 4),
                             relocs=[(n * 4, n + 2, 6) for n in range(children)])]
        self.im.blocks = {0x401000: struct.pack('<I', 0x500000),
                          0x500000: b''.join(struct.pack('<I', 0x510000 + n * 32)
                                           for n in range(children))}
        self.im.fixups = {0x500000 + n * 4 for n in range(children)}
        for n in range(children):
            index = n + 2
            self.sy[index] = dict(name=f'_child{n}', value=0, section=index + 1, type=0, storage=3)
            self.secs.append(dict(code=False, data=b'DATA', relocs=[]))
            self.im.blocks[0x510000 + n * 32] = b'DATA'
        with self.assertRaisesRegex(ValueError, 'validation limit'):
            self.run_graph()

    def test_total_payload_byte_limit(self):
        self.secs[1]['data'] = bytes(GRAPH_BYTE_LIMIT + 4)
        self.im.blocks[0x500000] = struct.pack('<I', 0x500100) + bytes(GRAPH_BYTE_LIMIT)
        with self.assertRaisesRegex(ValueError, 'validation limit'):
            self.run_graph()

if __name__ == "__main__":
    unittest.main()
