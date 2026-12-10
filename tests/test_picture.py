"""Run the real picture loader against a cartridge/VRAM test boundary."""
import pathlib
import shutil
import subprocess
import tempfile
import unittest

ROOT = pathlib.Path(__file__).resolve().parents[1]


@unittest.skipUnless(shutil.which("cc"), "C compiler unavailable")
class PictureIntegrationTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.tmp = tempfile.TemporaryDirectory()
        cls.executable = pathlib.Path(cls.tmp.name) / "picture-test"
        cls.build = subprocess.run(
            ["cc", "-std=c99", "-pedantic", "-Wall", "-Wextra",
             "-Wno-unknown-pragmas", "-Wno-strict-prototypes", "-Werror",
             "-I", str(ROOT / "vendor/krikzz"), "-I", str(ROOT / "rom"),
             str(ROOT / "tests/picture_fake.c"), str(ROOT / "rom/picture.c"), str(ROOT / "rom/card_io.c"),
             "-o", str(cls.executable)], capture_output=True, text=True,
        )

    @classmethod
    def tearDownClass(cls):
        cls.tmp.cleanup()

    def scenario(self, name):
        self.assertEqual(self.build.returncode, 0, self.build.stderr)
        result = subprocess.run([str(self.executable), name],
                                capture_output=True, text=True)
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertIn(name + " passed", result.stdout)

    def test_gallery_geometry_and_key_validation(self):
        self.scenario("gallery")

    def test_exact_bytes_and_mapping_for_every_slot(self):
        self.scenario("valid")

    def test_palette_upload_uses_one_complete_batch_per_picture(self):
        self.scenario("palette_timing")

    def test_invalid_geometry_slot_and_image_kind_have_no_io(self):
        self.scenario("arguments")

    def test_missing_file_has_no_graphics_or_close(self):
        self.scenario("missing")

    def test_wrong_size_is_rejected_before_any_graphics_write(self):
        self.scenario("size")

    def test_read_errors_close_file_and_do_not_publish_tilemap(self):
        self.scenario("read")

    def test_truncation_during_read_is_reported(self):
        self.scenario("short")

    def test_close_error_is_surfaced_and_read_error_has_priority(self):
        self.scenario("close")

    def test_two_palette_bytes_and_tile_choices_for_every_slot(self):
        self.scenario("two")

    def test_header_palette_and_bitmap_faults_close_before_graphics(self):
        self.scenario("format")

    def test_every_new_read_and_late_close_failure_keeps_tilemap_unpublished(self):
        self.scenario("two_errors")


if __name__ == "__main__":
    unittest.main()
