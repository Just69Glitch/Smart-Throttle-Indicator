import hashlib
import importlib.util
import re
import tempfile
import unittest
import zipfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
SPEC = importlib.util.spec_from_file_location('package_mod_release_tests', ROOT / 'tools/package_mod.py')
PACKAGE = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(PACKAGE)
CONTENT_FILES = {
    'manifest.sii', 'mod_description.txt', 'mod_icon.jpg',
    'ui/adviser_tachometer.sii', 'material/ui/dti/indicator.mat',
    'material/ui/dti/indicator.tobj', 'material/ui/dti/indicator.dds',
}
INFO_FILES = {'manifest.sii', 'mod_description.txt', 'mod_icon.jpg'}


class ReleasePackageTests(unittest.TestCase):
    def test_standard_manifest_restricts_exact_tested_revision_and_sole_author(self):
        with tempfile.TemporaryDirectory() as tmp:
            tmp = Path(tmp)
            PACKAGE.build_package(ROOT / 'assets/stock/adviser_tachometer.sii',
                                  ROOT / 'build/icon_off.bgra', tmp / 'mod', tmp / 'mod.scs')
            with zipfile.ZipFile(tmp / 'mod.scs') as archive:
                manifest = archive.read('manifest.sii').decode()
                self.assertEqual(re.findall(r'compatible_versions\[\]:\s*"([^"]+)"', manifest),
                                 ['1.62.3.3'])
                self.assertEqual(re.findall(r'author:\s*"([^"]+)"', manifest), ['Just69Glitch'])

    def test_workshop_layout_is_restricted_and_contains_only_referenced_assets(self):
        self.assertTrue(hasattr(PACKAGE, 'build_workshop_package'),
                        'Workshop package builder is missing')
        with tempfile.TemporaryDirectory() as tmp:
            tmp = Path(tmp)
            stock = ROOT / 'assets/stock/adviser_tachometer.sii'
            pixels = ROOT / 'build/icon_off.bgra'
            PACKAGE.build_package(stock, pixels, tmp / 'mod', tmp / 'mod.scs')
            PACKAGE.build_workshop_package(stock, pixels, tmp / 'workshop', tmp / 'workshop.zip')
            expected = {'versions.sii'}
            expected |= {'ets2_162_3_3/' + name for name in CONTENT_FILES}
            expected |= {'unsupported/' + name for name in INFO_FILES}
            with zipfile.ZipFile(tmp / 'mod.scs') as standard, zipfile.ZipFile(tmp / 'workshop.zip') as workshop:
                self.assertEqual(set(workshop.namelist()), expected)
                self.assertEqual(len(workshop.namelist()), len(expected), 'No duplicate ZIP members')
                versions = workshop.read('versions.sii').decode()
                entries = re.findall(r'package_version_info\s*:\s*\S+\s*{([^}]+)}', versions)
                self.assertEqual(len(entries), 2)
                content = next(x for x in entries if 'ets2_162_3_3' in x)
                self.assertEqual(re.findall(r'compatible_versions\[\]:\s*"([^"]+)"', content),
                                 ['1.62.3.3'])
                self.assertNotIn('informational: true', content)
                fallback = next(x for x in entries if 'unsupported' in x)
                self.assertNotIn('compatible_versions', fallback)
                self.assertIn('informational: true', fallback)
                for prefix in ('ets2_162_3_3/', 'unsupported/'):
                    manifest = workshop.read(prefix + 'manifest.sii').decode()
                    self.assertNotIn('display_name', manifest)
                    self.assertNotIn('compatible_versions', manifest)
                    self.assertEqual(re.findall(r'author:\s*"([^"]+)"', manifest), ['Just69Glitch'])
                    self.assertIn('icon: "mod_icon.jpg"', manifest)
                    self.assertIn('description_file: "mod_description.txt"', manifest)
                    description = workshop.read(prefix + 'mod_description.txt').decode()
                    self.assertIn((ROOT / 'LICENSE').read_text(), description)
                    self.assertIn('Original artwork and original code', description)
                for name in CONTENT_FILES - {'manifest.sii'}:
                    self.assertEqual(workshop.read('ets2_162_3_3/' + name), standard.read(name), name)
                self.assertIn('1.62.3.3', workshop.read('unsupported/mod_description.txt').decode())
                self.assertIn('SCS Software retains ownership',
                              workshop.read('ets2_162_3_3/mod_description.txt').decode())
                self.assertFalse(any(Path(name).suffix.lower() in {'.dll', '.exe', '.ini', '.scs', '.zip'}
                                     for name in workshop.namelist()))
                tree = {p.relative_to(tmp / 'workshop').as_posix(): p.read_bytes()
                        for p in (tmp / 'workshop').rglob('*') if p.is_file()}
                self.assertEqual(tree, {name: workshop.read(name) for name in workshop.namelist()})

    def test_archives_are_deterministic_and_existing_tree_cannot_hide_extra_payload(self):
        self.assertTrue(hasattr(PACKAGE, 'build_workshop_package'),
                        'Workshop package builder is missing')
        with tempfile.TemporaryDirectory() as tmp:
            tmp = Path(tmp)
            stock = ROOT / 'assets/stock/adviser_tachometer.sii'
            pixels = ROOT / 'build/icon_off.bgra'
            for builder, suffix in [(PACKAGE.build_package, 'scs'),
                                    (PACKAGE.build_workshop_package, 'zip')]:
                with self.subTest(builder=builder.__name__):
                    output = tmp / suffix
                    first, second = tmp / ('one.' + suffix), tmp / ('two.' + suffix)
                    builder(stock, pixels, output, first)
                    builder(stock, pixels, output, second)
                    self.assertEqual(hashlib.sha256(first.read_bytes()).digest(),
                                     hashlib.sha256(second.read_bytes()).digest())
                    (output / 'stray.dll').write_bytes(b'forbidden executable')
                    with self.assertRaisesRegex(ValueError, 'Unexpected.*stray.dll'):
                        builder(stock, pixels, output, second)


class ReleaseValidationTests(unittest.TestCase):
    def setUp(self):
        import shutil
        import sys
        version = (ROOT / 'VERSION').read_text().strip()
        for name in (f'SmartThrottleIndicator-Setup-{version}.exe',
                     f'SmartThrottleIndicator-Workshop-Plugin-Setup-{version}.exe',
                     'double_throttle_indicator.dll'):
            self.assertTrue((ROOT / 'dist' / name).is_file(),
                            'Build both current-version installers before release integration tests')
        self.temporary = tempfile.TemporaryDirectory()
        self.addCleanup(self.temporary.cleanup)
        self.root = Path(self.temporary.name)
        for name in ('assets', 'tools', 'vendor'):
            shutil.copytree(ROOT / name, self.root / name)
        (self.root / 'build').mkdir()
        shutil.copy2(ROOT / 'build/icon_off.bgra', self.root / 'build/icon_off.bgra')
        shutil.copy2(ROOT / 'VERSION', self.root / 'VERSION')
        self.version = (self.root / 'VERSION').read_text().strip()
        self.dist = self.root / 'dist'
        self.dist.mkdir()
        self.names = (
            'double_throttle_indicator.dll', 'double_throttle_indicator.scs',
            'double_throttle_indicator.ini', f'SmartThrottleIndicator-Setup-{self.version}.exe',
            f'SmartThrottleIndicator-Workshop-Plugin-Setup-{self.version}.exe',
            f'SmartThrottleIndicator-Workshop-{self.version}.zip',
        )
        shutil.copy2(ROOT / 'dist/double_throttle_indicator.dll', self.dist / self.names[0])
        shutil.copy2(ROOT / 'assets/double_throttle_indicator.ini', self.dist / self.names[2])
        for name in self.names[3:5]:
            shutil.copy2(ROOT / 'dist' / name, self.dist / name)
        PACKAGE.build_package(ROOT / 'assets/stock/adviser_tachometer.sii',
                              ROOT / 'build/icon_off.bgra', self.root / 'build/mod',
                              self.dist / self.names[1])
        PACKAGE.build_workshop_package(ROOT / 'assets/stock/adviser_tachometer.sii',
                                       ROOT / 'build/icon_off.bgra', self.root / 'build/workshop',
                                       self.dist / self.names[5])
        for name in ('LICENSE', 'THIRD-PARTY-NOTICES.txt', 'README.md'):
            shutil.copy2(ROOT / name, self.root / name)
        self.notices = {
            'LICENSE': 'LICENSE',
            'THIRD-PARTY-NOTICES.txt': 'THIRD-PARTY-NOTICES.txt',
            'MinHook-LICENSE.txt': 'vendor/minhook-1.3.4/LICENSE.txt',
            'SCS-SDK-LICENSE.txt': 'vendor/scs-sdk/sdk_license.txt',
        }
        for name, source in self.notices.items():
            shutil.copy2(ROOT / source, self.dist / name)
        sys.path.insert(0, str(ROOT / 'tools'))
        self.addCleanup(lambda: sys.path.remove(str(ROOT / 'tools')))
        spec = importlib.util.spec_from_file_location('validate_release_tests', ROOT / 'tools/validate_release.py')
        self.validator = importlib.util.module_from_spec(spec)
        spec.loader.exec_module(self.validator)

    def test_checksums_cover_six_payloads_and_supplied_license_notices(self):
        self.validator.validate(self.root, write_checksums=True)
        text = (self.dist / 'SHA256SUMS.txt').read_text()
        names = [line.split('  ', 1)[1] for line in text.splitlines()]
        self.assertEqual(names, list(self.names) + list(self.notices))
        for line in text.splitlines():
            digest, name = line.split('  ', 1)
            self.assertEqual(digest, hashlib.sha256((self.dist / name).read_bytes()).hexdigest())
        self.validator.validate(self.root)

    def test_workshop_tampering_fails_reproducibility_validation(self):
        with zipfile.ZipFile(self.dist / self.names[5], 'a') as archive:
            archive.writestr('stray.dll', b'forbidden')
        with self.assertRaisesRegex(ValueError, 'Workshop'):
            self.validator.validate(self.root, write_checksums=True)

    def test_second_installer_requires_matching_native_icon(self):
        (self.dist / self.names[4]).write_bytes((self.dist / self.names[0]).read_bytes())
        with self.assertRaisesRegex(ValueError, 'Workshop-Plugin-Setup|icon'):
            self.validator.validate(self.root, write_checksums=True)

    def test_supplied_license_must_match_source(self):
        (self.dist / 'LICENSE').write_text('incorrect notice')
        with self.assertRaisesRegex(ValueError, 'LICENSE'):
            self.validator.validate(self.root, write_checksums=True)

    def test_missing_each_required_notice_fails_validation(self):
        for name in self.notices:
            with self.subTest(name=name):
                path = self.dist / name
                original = path.read_bytes()
                path.unlink()
                try:
                    with self.assertRaisesRegex(ValueError, name.replace('.', r'\.')):
                        self.validator.validate(self.root, write_checksums=True)
                finally:
                    path.write_bytes(original)

    def test_swapped_installer_editions_are_rejected(self):
        originals = [(self.dist / name).read_bytes() for name in self.names[3:5]]
        for target, source in [(0, 1), (1, 0)]:
            with self.subTest(edition=self.names[3 + target]):
                path = self.dist / self.names[3 + target]
                path.write_bytes(originals[source])
                try:
                    with self.assertRaisesRegex(ValueError, 'mode|payload.scs|edition'):
                        self.validator.validate(self.root, write_checksums=True)
                finally:
                    path.write_bytes(originals[target])

    def test_embedded_plugin_payload_must_match_distributed_dll(self):
        path = self.dist / self.names[0]
        original = path.read_bytes()
        path.write_bytes(original[:-1] + bytes([original[-1] ^ 1]))
        with self.assertRaisesRegex(ValueError, 'payload.dll'):
            self.validator.validate(self.root, write_checksums=True)

    def test_embedded_documentation_must_match_current_sources(self):
        (self.root / 'README.md').write_text('stale embedded documentation')
        with self.assertRaisesRegex(ValueError, 'docs.readme'):
            self.validator.validate(self.root, write_checksums=True)

if __name__ == '__main__':
    unittest.main()
