import importlib.util
import struct
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
SPEC = importlib.util.spec_from_file_location('icon_formats', ROOT / 'tools/icon_formats.py')
ICONS = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(ICONS)


class ArtworkTests(unittest.TestCase):
    def test_mod_manager_jpeg_has_required_dimensions(self):
        self.assertEqual(ICONS.jpeg_size((ROOT / 'assets/mod_icon.jpg').read_bytes()), (276, 162))

    def test_installer_icon_contains_small_and_high_dpi_alpha_images(self):
        images = ICONS.ico_images((ROOT / 'assets/installer.ico').read_bytes())
        self.assertEqual(set(images), {16, 20, 24, 32, 40, 48, 64, 128, 256})

    def test_invalid_or_truncated_icon_inputs_are_refused(self):
        for value in (b'', b'PNG', b'\0\0\1\0\x09\0', b'\xff\xd8\xff\xe0\0\x20'):
            with self.subTest(value=value):
                with self.assertRaises((ValueError, struct.error)):
                    ICONS.jpeg_size(value)
                with self.assertRaises((ValueError, struct.error)):
                    ICONS.ico_images(value)


if __name__ == '__main__':
    unittest.main()
