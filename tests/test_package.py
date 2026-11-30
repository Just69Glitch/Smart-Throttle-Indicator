import importlib.util
import re
import struct
import tempfile
import unittest
import zipfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
SCRIPT = ROOT / 'tools' / 'package_mod.py'
SPEC = importlib.util.spec_from_file_location('package_mod', SCRIPT) if SCRIPT.exists() else None
PACKAGE = importlib.util.module_from_spec(SPEC) if SPEC else None
if SPEC:
    SPEC.loader.exec_module(PACKAGE)

STOCK = '''SiiNunit
{
ui::linear_layout : _nameless.1a4.0371 {
 my_children: 2
 my_children[0]: _nameless._.tachometer.widget
 my_children[1]: _nameless._.indicator.widget
 background_id: 0
 id: 100
}
ui::group : _nameless._.tachometer.widget {
 my_children: 0
 id: 2000
}
ui::linear_layout : _nameless._.indicator.widget {
 my_children: 2
 my_children[0]: _nameless.existing.background
 my_children[1]: _nameless.existing.icon
 id: 1000
 background_id: 1001
 inner_padding: 3
}
ui::text : _nameless.existing.background {
 id: 1001
 text: "background"
}
ui::text : _nameless.existing.icon {
 id: 1020
 text: "existing"
}
}
'''

class PackageTests(unittest.TestCase):
    def require_generator(self):
        self.assertIsNotNone(PACKAGE, 'native HUD package generator is not implemented')
        return PACKAGE

    def test_appends_child_and_preserves_existing_units(self):
        p = self.require_generator()
        result = p.add_indicator(STOCK)
        self.assertIn('my_children: 3', result)
        self.assertIn('my_children[0]: _nameless.existing.background', result)
        self.assertIn('my_children[1]: _nameless.existing.icon', result)
        self.assertIn('my_children[2]: _nameless.dti.indicator', result)
        self.assertIn('background_id: 1001', result)
        self.assertIn('inner_padding: 3', result)
        self.assertEqual(len(re.findall(r'\bid:\s*19062\b', result)), 1)
        self.assertIn('width=30 height=18', result)
        self.assertIn('my_parent: _nameless._.indicator.widget', result)
        self.assertIn('text: "existing"', result)

    def test_rejects_already_patched_or_invalid_stock(self):
        p = self.require_generator()
        for bad in ('SiiNunit {}', STOCK.replace('my_children: 2', 'my_children: 3'), STOCK.replace('id: 1020', 'id: 19062'), p.add_indicator(STOCK)):
            with self.subTest(bad=bad[:30]):
                with self.assertRaises(ValueError):
                    p.add_indicator(bad)

    def test_dds_layout_masks_pitch_and_exact_pixels(self):
        p = self.require_generator()
        pixels = bytes((17, 31, 47, 255)) * (128 * 64)
        data = p.bgra_dds(pixels)
        self.assertEqual(data[:4], b'DDS ')
        self.assertEqual(struct.unpack_from('<I', data, 4)[0], 124)
        self.assertEqual(struct.unpack_from('<III', data, 12), (64, 128, 512))
        self.assertEqual(struct.unpack_from('<I', data, 28)[0], 1)
        self.assertEqual(struct.unpack_from('<8I', data, 76), (32, 65, 0, 32, 0x00ff0000, 0x0000ff00, 0x000000ff, 0xff000000))
        self.assertEqual(len(data), 128 + 128 * 64 * 4)
        self.assertEqual(data[128:], pixels)
        with self.assertRaises(ValueError):
            p.bgra_dds(pixels[:-4])

    def test_build_resolves_material_tobj_and_texture_and_archives(self):
        p = self.require_generator()
        with tempfile.TemporaryDirectory() as tmp:
            base = Path(tmp)
            source = base / 'stock.sii'
            source.write_text(STOCK)
            pixels = base / 'off.bgra'
            pixels.write_bytes(bytes((40, 40, 40, 255)) * (128 * 64))
            output = base / 'mod'
            archive = base / 'indicator.scs'
            p.build_package(source, pixels, output, archive)
            expected = {'manifest.sii', 'mod_description.txt', 'mod_icon.jpg', 'ui/adviser_tachometer.sii', 'material/ui/dti/indicator.mat', 'material/ui/dti/indicator.tobj', 'material/ui/dti/indicator.dds'}
            with zipfile.ZipFile(archive) as z:
                self.assertEqual(set(z.namelist()), expected)
                self.assertTrue(all(x.compress_type == zipfile.ZIP_STORED for x in z.infolist()))
                manifest = z.read('manifest.sii').decode()
                self.assertIn('display_name: "Smart Throttle Indicator"', manifest)
                self.assertIn('icon: "mod_icon.jpg"', manifest)
                self.assertEqual(z.read('mod_icon.jpg'), (ROOT / 'assets/mod_icon.jpg').read_bytes())
                self.assertIn('Smart Throttle Control', z.read('mod_description.txt').decode())
                self.assertIn('compatible_versions[]: "1.62.3.3"', manifest)
                self.assertIn('category[]: "ui"', manifest)
                self.assertEqual(z.read('material/ui/dti/indicator.dds'), (output / 'material/ui/dti/indicator.dds').read_bytes())
            mat = (output / 'material/ui/dti/indicator.mat').read_text()
            self.assertIn('effect : "ui.rfx"', mat)
            self.assertIn('/material/ui/dti/indicator.tobj', mat)
            tobj = (output / 'material/ui/dti/indicator.tobj').read_bytes()
            self.assertEqual(tobj[:4], bytes.fromhex('010ab170'))
            self.assertTrue(tobj.endswith(b'/material/ui/dti/indicator.dds'))
            self.assertEqual(struct.unpack_from('<I', tobj, 40)[0], len(b'/material/ui/dti/indicator.dds'))

    def test_real_stock_tree_preserves_all_existing_children(self):
        p = self.require_generator()
        stock_path = ROOT / 'assets/stock/adviser_tachometer.sii'
        self.assertTrue(stock_path.exists(), 'stock UI must be included for reproducible rebuilds')
        stock = stock_path.read_text(encoding='utf-8-sig')
        patched = p.add_indicator(stock)
        old_strip = re.search(r'ui::linear_layout\s*:\s*_nameless\._\.indicator\.widget\s*\{(.*?)\n\}', stock, re.S).group(1)
        new_strip = re.search(r'ui::linear_layout\s*:\s*_nameless\._\.indicator\.widget\s*\{(.*?)\n\}', patched, re.S).group(1)
        self.assertIn('my_children: 17', new_strip)
        self.assertIn('my_children[16]: _nameless.dti.indicator', new_strip)
        self.assertIn('background_id: 1001', new_strip)
        old_row = re.search(r'ui::linear_layout\s*:\s*_nameless\.1a4\.0371\s*\{(.*?)\n\}', stock, re.S).group(1)
        row = re.search(r'ui::linear_layout\s*:\s*_nameless\.1a4\.0371\s*\{(.*?)\n\}', patched, re.S).group(1)
        self.assertEqual(row, old_row, 'icon must remain inside the native bar, not a separate HUD-row item')
        for index in range(16):
            pattern = rf'my_children\[{index}\]:\s*([^\s]+)'
            block = re.search(r'ui::linear_layout\s*:\s*_nameless\._\.indicator\.widget\s*\{(.*?)\n\}', stock, re.S).group(1)
            child = re.search(pattern, block).group(1)
            self.assertIn(f'my_children[{index}]: {child}', patched)
        names = re.findall(r'^\S+\s*:\s*(\S+)\s*\{', patched, re.M)
        self.assertEqual(len(names), len(set(names)))

if __name__ == '__main__':
    unittest.main()
