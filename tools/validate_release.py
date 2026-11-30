"""Validate release payloads, managed installer metadata/resources and SHA-256 checksums."""
import argparse
import hashlib
import importlib.util
import os
import re
import struct
import subprocess
import tempfile
import zipfile
from pathlib import Path
from icon_formats import executable_icons, ico_images, jpeg_size

ROOT = Path(__file__).resolve().parents[1]
NOTICE_FILES = {
    'LICENSE': 'LICENSE',
    'THIRD-PARTY-NOTICES.txt': 'THIRD-PARTY-NOTICES.txt',
    'MinHook-LICENSE.txt': 'vendor/minhook-1.3.4/LICENSE.txt',
    'SCS-SDK-LICENSE.txt': 'vendor/scs-sdk/sdk_license.txt',
}


def require(condition, message):
    if not condition:
        raise ValueError(message)


def check_pe(path):
    data = path.read_bytes()
    require(len(data) >= 64 and data[:2] == b'MZ', f'{path.name}: missing DOS executable header')
    offset = struct.unpack_from('<I', data, 60)[0]
    require(offset + 26 <= len(data), f'{path.name}: incomplete PE header')
    require(data[offset:offset + 4] == b'PE\0\0', f'{path.name}: missing PE signature')
    require(struct.unpack_from('<H', data, offset + 4)[0] == 0x8664,
            f'{path.name}: release must target x64')
    require(struct.unpack_from('<H', data, offset + 24)[0] == 0x20b,
            f'{path.name}: release must use PE32+')


def inspect_installers(root, names, version):
    """Use .NET Framework reflection-only inspection; no installer code can run."""
    framework = Path(os.environ.get('WINDIR', r'C:\Windows')) / 'Microsoft.NET'
    compiler = next((framework / name / 'v4.0.30319/csc.exe'
                     for name in ('Framework64', 'Framework')
                     if (framework / name / 'v4.0.30319/csc.exe').is_file()), None)
    require(compiler is not None, 'Windows .NET Framework compiler required for installer inspection')
    resources = {
        'ui.icon': root / 'assets/installer.ico',
        'payload.dll': root / 'dist/double_throttle_indicator.dll',
        'payload.ini': root / 'assets/double_throttle_indicator.ini',
        'docs.readme': root / 'README.md',
        'docs.license': root / 'LICENSE',
        'docs.notices': root / 'THIRD-PARTY-NOTICES.txt',
        'docs.minhook': root / 'vendor/minhook-1.3.4/LICENSE.txt',
        'docs.scs': root / 'vendor/scs-sdk/sdk_license.txt',
    }
    expected_metadata = {
        'version': version + '.0', 'file_version': version + '.0',
        'company': 'Just69Glitch', 'product': 'Smart Throttle Indicator',
        'copyright': 'Copyright (c) 2026 Just69Glitch (Smart Throttle Indicator)',
    }

    def run(arguments):
        try:
            result = subprocess.run(list(map(str, arguments)), capture_output=True,
                                    encoding='utf-8-sig', errors='replace', timeout=30)
        except subprocess.SubprocessError as error:
            raise ValueError('Installer inspection failed: ' + str(error)) from error
        require(result.returncode == 0,
                'Installer inspection failed: ' + (result.stderr or result.stdout).strip())
        return result.stdout

    with tempfile.TemporaryDirectory(prefix='dti installer inspection ') as tmp:
        helper = Path(tmp) / 'inspect_installer.exe'
        run([compiler, '/nologo', '/warnaserror+', '/optimize+', '/target:exe',
             '/out:' + str(helper), root / 'tools/inspect_installer.cs'])
        for name, plugin_only in zip(names, (False, True)):
            metadata, actual_resources = {}, {}
            for line in run([helper, root / 'dist' / name]).splitlines():
                parts = line.split('\t')
                if len(parts) == 3 and parts[0] == 'resource':
                    require(parts[1] not in actual_resources,
                            f'{name}: duplicate embedded resource {parts[1]}')
                    actual_resources[parts[1]] = parts[2]
                else:
                    require(len(parts) == 2 and parts[0] not in metadata,
                            f'{name}: malformed inspector metadata')
                    metadata[parts[0]] = parts[1]
            require(metadata.get('mode') == str(plugin_only).lower(),
                    f'{name}: compiled installer mode differs from its edition')
            for key, expected in expected_metadata.items():
                require(metadata.get(key) == expected,
                        f'{name}: installer {key} differs from release metadata')
            expected_resources = dict(resources)
            if not plugin_only:
                expected_resources['payload.scs'] = root / 'dist/double_throttle_indicator.scs'
            require(actual_resources.keys() == expected_resources.keys(),
                    f'{name}: embedded resource scope differs (payload.scs must be '
                    + ('absent)' if plugin_only else 'present)'))
            for key, source in expected_resources.items():
                require(actual_resources[key] == hashlib.sha256(source.read_bytes()).hexdigest(),
                        f'{name}: embedded {key} differs from {source.relative_to(root)}')


def validate(root, write_checksums=False):
    version = (root / 'VERSION').read_text(encoding='utf-8').strip()
    require(re.fullmatch(r'[0-9]+\.[0-9]+\.[0-9]+', version), 'Invalid VERSION')
    dist = root / 'dist'
    names = ('double_throttle_indicator.dll', 'double_throttle_indicator.scs',
             'double_throttle_indicator.ini', f'SmartThrottleIndicator-Setup-{version}.exe',
             f'SmartThrottleIndicator-Workshop-Plugin-Setup-{version}.exe',
             f'SmartThrottleIndicator-Workshop-{version}.zip')
    for name in names:
        require((dist / name).is_file() and (dist / name).stat().st_size > 0, f'Missing release payload: {name}')
    for name, source in NOTICE_FILES.items():
        require((dist / name).is_file(), f'Missing release notice: {name}')
        require((dist / name).read_bytes() == (root / source).read_bytes(),
                f'Distributed {name} differs from the checked-in notice')
    check_pe(dist / names[0])
    for name in names[3:5]:
        check_pe(dist / name)
    require(jpeg_size((root / "assets/mod_icon.jpg").read_bytes()) == (276, 162),
            "Mod Manager icon must be a 276x162 JPEG")
    expected_icons = ico_images((root / "assets/installer.ico").read_bytes())
    for name in names[3:5]:
        try:
            actual_icons = executable_icons((dist / name).read_bytes())
        except ValueError as error:
            raise ValueError(f'{name}: invalid native icon resources: {error}') from error
        require(actual_icons == expected_icons,
                f'{name}: Installer native icon resources differ from the supplied ICO')
    require((dist / names[2]).read_bytes() == (root / 'assets/double_throttle_indicator.ini').read_bytes(),
            'Distributed INI differs from the checked-in default')
    inspect_installers(root, names[3:5], version)
    # Rebuild into a disposable directory: compare every actual release member and
    # the complete deterministic archive against the original native exporter pixels.
    spec = importlib.util.spec_from_file_location('dti_package_validation', root / 'tools/package_mod.py')
    generator = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(generator)
    with tempfile.TemporaryDirectory(prefix='dti release validation ') as tmp:
        expected = Path(tmp) / 'expected.scs'
        generator.build_package(root / 'assets/stock/adviser_tachometer.sii', root / 'build/icon_off.bgra',
                                Path(tmp) / 'mod', expected)
        actual = dist / names[1]
        with zipfile.ZipFile(actual) as archive:
            require(archive.testzip() is None, 'SCS archive CRC validation failed')
            require(f'package_version: "{version}"' in archive.read('manifest.sii').decode('utf-8'),
                    'SCS manifest version differs from VERSION')
        require(actual.read_bytes() == expected.read_bytes(), 'SCS differs from the reproducible source build')
        expected_workshop = Path(tmp) / 'expected-workshop.zip'
        expected_tree = Path(tmp) / 'workshop'
        generator.build_workshop_package(root / 'assets/stock/adviser_tachometer.sii',
                                         root / 'build/icon_off.bgra',
                                         expected_tree, expected_workshop)
        workshop = dist / names[5]
        with zipfile.ZipFile(workshop) as archive:
            require(archive.testzip() is None, 'Workshop archive CRC validation failed')
            require(len(archive.namelist()) == len(set(archive.namelist())),
                    'Workshop archive contains duplicate package members')
            require(not any(Path(name).suffix.lower() in {'.dll', '.exe', '.ini', '.scs', '.zip'}
                            for name in archive.namelist()),
                    'Workshop archive contains executable, settings or duplicate package files')
        require(workshop.read_bytes() == expected_workshop.read_bytes(),
                'Workshop differs from the reproducible source build')
        upload_tree = root / 'build/workshop'
        require(upload_tree.is_dir(), 'Missing Workshop uploader tree: build/workshop')
        require(not upload_tree.is_symlink() and not any(p.is_symlink() for p in upload_tree.rglob('*')),
                'Workshop uploader tree contains symbolic links')
        actual_files = {p.relative_to(upload_tree).as_posix(): p.read_bytes()
                        for p in upload_tree.rglob('*') if p.is_file()}
        expected_files = {p.relative_to(expected_tree).as_posix(): p.read_bytes()
                          for p in expected_tree.rglob('*') if p.is_file()}
        require(actual_files == expected_files,
                'Workshop uploader tree differs from the reproducible source build')
    # Legal documents travel beside the artifacts, never as unreferenced Workshop files.
    names += tuple(NOTICE_FILES)
    checksums = ''.join(f'{hashlib.sha256((dist / name).read_bytes()).hexdigest()}  {name}\n' for name in names)
    checksum_path = dist / 'SHA256SUMS.txt'
    if write_checksums:
        checksum_path.write_text(checksums, encoding='ascii', newline='\n')
    else:
        require(checksum_path.is_file(), 'Missing SHA256SUMS.txt; run with --write-checksums after building')
        require(checksum_path.read_text(encoding='ascii') == checksums, 'Release checksums differ from SHA256SUMS.txt')
    print(f'Validated {version}: x64 plugin and both setups, installer modes/resources/authorship, '
          f'icons/default INI, reproducible SCS/Workshop content and {len(names)} SHA-256 checksums.')


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--write-checksums', action='store_true')
    args = parser.parse_args()
    try:
        validate(ROOT, args.write_checksums)
    except (OSError, ValueError, zipfile.BadZipFile, KeyError, struct.error) as error:
        parser.exit(1, f'Release validation failed: {error}\n')


if __name__ == '__main__':
    main()
