"""Full-capacity catalog, from a mixed folder to console selection and launch."""
import json
from pathlib import Path
import tempfile
import unittest

import test_prepare_library as preparation
import test_library_cheats as cheat_fixtures


class CatalogCapacityTests(unittest.TestCase):
    run_builder = preparation.LibraryPreparationTests.run_builder
    check_native_readers = preparation.LibraryPreparationTests.check_native_readers

    def test_large_catalog_boundary_and_launch(self):
        with tempfile.TemporaryDirectory() as td:
            base = Path(td)
            library = base / "library"
            library.mkdir()
            for i in range(2047):
                (library / f"Game{i:04}.pce").write_bytes(f"HuCard fixture {i}".encode())
            (library / "Z-disc.cue").write_text('FILE "track.bin" BINARY\n TRACK 01 MODE1/2352\n INDEX 01 00:00:00\n')
            (library / "track.bin").write_bytes(bytes(2352))
            extra = library / "Excess.pce"
            extra.write_bytes(b"one too many")
            result = self.run_builder(library, base / "overflow")
            self.assertNotEqual(result.returncode, 0)
            self.assertIn("2048", result.stderr)
            self.assertFalse((base / "overflow").exists())
            extra.unlink()
            raw = (library / "Game2046.pce").read_bytes()
            record = cheat_fixtures.CheatLibraryTests().record(raw)
            database = base / "cheats.json"
            database.write_text(json.dumps({"version": 1, "entries": [record]}))
            result = self.run_builder(library, base / "prepared", "--cheat-database", database)
            self.assertEqual(result.returncode, 0, result.stderr)
            self.check_native_readers(base / "prepared/card", base, 2048)
