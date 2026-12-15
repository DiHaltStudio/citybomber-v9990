"""Host-only checks: no original arcade media and no emulator required."""
import csv
import hashlib
import importlib.util
from pathlib import Path
import struct
import sys
import tempfile
import unittest
from unittest.mock import patch
import zipfile
import zlib

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "tools"))


def load(name):
    spec = importlib.util.spec_from_file_location(name, ROOT / "tools" / f"{name}.py")
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


class InputCompilerTests(unittest.TestCase):
    def test_integer_timing_and_port_changes(self):
        module = load("make_capture_input")
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            source, output = root / "input.csv", root / "input.inp"
            source.write_text("frame,offset,value\n0,4,123\n61,4,456\n63,-1,0\n")
            module.compile_input(source, output)
            data = output.read_bytes()
            self.assertEqual(len(data[:64]), 64)
            self.assertEqual(data[:8], b"MAMEINP\0")
            raw = zlib.decompress(data[64:])
            self.assertEqual(len(raw), 63 * 98)
            self.assertEqual(struct.unpack_from("<I", raw, 60*98+20)[0], 123)
            self.assertEqual(struct.unpack_from("<I", raw, 61*98+20)[0], 456)
            sec, fraction = struct.unpack_from("<IQ", raw, 61*98)
            self.assertEqual(sec*10**18 + fraction, 61*module.FRAME_ATTOSECONDS)
            first = output.read_bytes()
            module.compile_input(source, output)
            self.assertEqual(first, output.read_bytes())

    def test_end_marker_required(self):
        module = load("make_capture_input")
        with tempfile.TemporaryDirectory() as directory:
            source = Path(directory) / "input.csv"
            source.write_text("frame,offset,value\n0,4,123\n")
            with self.assertRaisesRegex(ValueError, "end-of-input"):
                module.compile_input(source, Path(directory) / "input.inp")

    def test_invalid_timeline_rejected(self):
        module = load("make_capture_input")
        for rows in ("-1,4,0\n1,-1,0\n", "0,3,0\n1,-1,0\n",
                     "0,80,65536\n1,-1,0\n", "1,4,0\n0,-1,0\n"):
            with self.subTest(rows=rows), tempfile.TemporaryDirectory() as directory:
                source = Path(directory) / "input.csv"
                source.write_text("frame,offset,value\n" + rows)
                with self.assertRaises(ValueError):
                    module.compile_input(source, Path(directory) / "input.inp")

    def test_capture_timelines_contain_only_numeric_inputs(self):
        for source in (ROOT / "tools/inputs").glob("*.csv"):
            with source.open() as handle:
                rows = list(csv.DictReader(handle))
            self.assertEqual(int(rows[-1]["offset"]), -1)
            previous = -1
            for row in rows[:-1]:
                frame, offset, value = (int(row[k]) for k in ("frame", "offset", "value"))
                self.assertGreaterEqual(frame, previous)
                self.assertIn(offset, range(0, 81, 4))
                self.assertGreaterEqual(value, 0)
                self.assertLess(value, 1 << (16 if offset == 80 else 32))
                previous = frame


class ReleaseTests(unittest.TestCase):
    def test_contents_checksums_and_reproducibility(self):
        module = load("package_release")
        with tempfile.TemporaryDirectory() as directory:
            module.ROOT = Path(directory)
            manuals = module.ROOT / "docs/manual"
            manuals.mkdir(parents=True)
            for lang in ("en", "es"):
                (manuals / f"manual-{lang}.pdf").write_bytes(b"%PDF-1.7\n" + lang.encode())
            rom = module.ROOT / "game.rom"
            rom.write_bytes(b"AB" + bytes(4*1024*1024-2))
            module.package("v1.0", rom)
            folder = module.ROOT / "release"
            archive = folder / "City-Bomber-V9990-v1.0.zip"
            first = archive.read_bytes()
            with zipfile.ZipFile(archive) as handle:
                self.assertEqual(len(handle.namelist()), 3)
                self.assertEqual(len(handle.read("City-Bomber-v9990.rom")), 4*1024*1024)
                self.assertIsNone(handle.testzip())
            for line in (folder / "City-Bomber-V9990-v1.0-SHA256SUMS.txt").read_text().splitlines():
                digest, filename = line.split()
                self.assertEqual(digest, hashlib.sha256((folder / filename).read_bytes()).hexdigest())
            module.package("v1.0", rom)
            self.assertEqual(first, archive.read_bytes())

    def test_version_cannot_escape_release_directory(self):
        module = load("package_release")
        with self.assertRaises(ValueError):
            module.package("../outside", Path("unused"))

    def test_wrong_rom_size_rejected(self):
        module = load("package_release")
        with tempfile.TemporaryDirectory() as directory:
            rom = Path(directory) / "small.rom"
            rom.write_bytes(bytes(16384))
            with self.assertRaisesRegex(ValueError, "4 MiB"):
                module.package("v1.0", rom)


class OriginalInputTests(unittest.TestCase):
    def test_missing_original_fails_before_creating_output(self):
        module = load("prepare_original")
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            module.ROOT = root
            with self.assertRaisesRegex(SystemExit, "Missing original set"):
                module.setup(root / "absent.zip")
            self.assertEqual(list(root.iterdir()), [])

    def test_chip_hash_mismatch_fails_before_extraction(self):
        import json
        module = load("prepare_original")
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            module.ROOT = root
            (root / "assets").mkdir()
            (root / "assets/original-roms.json").write_text(json.dumps({"chip": "0"*64}))
            source = root / "set.zip"
            with zipfile.ZipFile(source, "w") as archive:
                archive.writestr("chip", b"not the World set")
            with self.assertRaisesRegex(SystemExit, "does not match"):
                module.setup(source)
            self.assertFalse((root / "original").exists())

    def test_missing_chip_has_clear_error(self):
        import json
        module = load("prepare_original")
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            module.ROOT = root
            (root / "assets").mkdir()
            (root / "assets/original-roms.json").write_text(json.dumps({"required-chip": "0"*64}))
            source = root / "set.zip"
            with zipfile.ZipFile(source, "w"):
                pass
            with self.assertRaisesRegex(SystemExit, "Incomplete or invalid"):
                module.setup(source)

    def test_capture_cache_is_bound_to_source_and_not_host_variables(self):
        module = load("prepare_original")
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            module.ROOT = root
            module.CACHE = root / "build/extraction"
            module.TOOLS = root / "tools"
            module.TOOLS.mkdir()
            script = module.TOOLS / "capture.lua"
            script.write_text("-- version one\n")
            with patch.object(module.subprocess, "run") as process:
                with patch.dict(module.os.environ, {"CITY_CUE": "999"}):
                    module.capture(["unused"], "sample", "capture.lua")
                self.assertNotIn("CITY_CUE", process.call_args.kwargs["env"])
                self.assertEqual(process.call_count, 1)
                module.capture(["unused"], "sample", "capture.lua")
                self.assertEqual(process.call_count, 1)
                stale = module.CACHE / "sample/old-data.bin"
                stale.write_bytes(b"old")
                script.write_text("-- version two\n")
                module.capture(["unused"], "sample", "capture.lua")
                self.assertEqual(process.call_count, 2)
                self.assertFalse(stale.exists())


if __name__ == "__main__":
    unittest.main()
