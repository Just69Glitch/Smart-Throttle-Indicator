"""Build the native ETS2 indicator UI mod; no external runtime application.

Stock layout: SCS Software ETS2 1.62.3.3, extracted from the user's installed
base_share.scs. The patched layout is an SCS game mod derivative. SCS retains
copyright in its layout; no other proprietary game art is distributed here.
The DDS pixels are our original artwork supplied by the native core exporter.
"""
import argparse
import re
import struct
import zipfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
VERSION = (ROOT / 'VERSION').read_text(encoding='utf-8').strip()
if not re.fullmatch(r'[0-9]+\.[0-9]+\.[0-9]+', VERSION):
    raise ValueError('VERSION must contain a numeric major.minor.patch version')
CONTROL_ID = 19062
CONTROL_NAME = '_nameless.dti.indicator'
LAYOUT_NAME = '_nameless._.indicator.widget'
TEXTURE_BASE = '/material/ui/dti/indicator'
WIDTH, HEIGHT = 128, 64
TESTED_GAME_VERSION = "1.62.3.3"
WORKSHOP_PACKAGE = "ets2_162_3_3"


def add_indicator(stock):
    """Append the control inside the stock bar; native visibility collapses its slot."""
    if CONTROL_NAME in stock or re.search(r'\bid:\s*19062\b', stock):
        raise ValueError('Custom control already exists or its ID is occupied')
    layout = re.search(r'(ui::linear_layout\s*:\s*_nameless\._\.indicator\.widget\s*\{)(.*?)(\n\})', stock, re.S)
    if not layout or not re.search(r'\bid:\s*1000\b', layout.group(2)):
        raise ValueError('Expected native indicator layout ID 1000 is missing')
    body = layout.group(2)
    count_match = re.search(r'(?m)^\s*my_children:\s*(\d+)\s*$', body)
    if not count_match:
        raise ValueError('Indicator layout has no child count')
    count = int(count_match.group(1))
    children = re.findall(r'(?m)^\s*my_children\[(\d+)\]:\s*(\S+)\s*$', body)
    if [int(i) for i, _ in children] != list(range(count)):
        raise ValueError('Indicator layout child count/references are inconsistent')
    for _, name in children:
        if len(re.findall(r'^\S+\s*:\s*' + re.escape(name) + r'\s*\{', stock, re.M)) != 1:
            raise ValueError('Existing indicator child is missing or duplicated: ' + name)
    body = body[:count_match.start(1)] + str(count + 1) + body[count_match.end(1):]
    lines = body.splitlines(keepends=True)
    insertion = max(i for i, line in enumerate(lines) if re.match(r'\s*my_children\[\d+\]:', line)) + 1 if count else next(i for i, line in enumerate(lines) if 'my_children:' in line) + 1
    lines.insert(insertion, f' my_children[{count}]: {CONTROL_NAME}\n')
    patched = stock[:layout.start(2)] + ''.join(lines) + stock[layout.end(2):]
    child = f'''\nui::text : {CONTROL_NAME} {{
 text: "<align vstyle=center><img src={TEXTURE_BASE}.mat width=30 height=18></align>"
 coords_l: 179
 coords_r: 209
 coords_t: 36
 coords_b: 18
 area_l: 1
 area_r: 0
 area_t: 0
 area_b: 1
 id: {CONTROL_ID}
 layer: 16
 tab: -1
 pointer: -1
 my_parent: {LAYOUT_NAME}
}}
'''
    end = patched.rfind('}')
    if end < 0:
        raise ValueError('UI unit file has no closing brace')
    return patched[:end] + child + patched[end:]


def bgra_dds(pixels):
    """Classic uncompressed BGRA8 DDS, one mip and a 512-byte row pitch."""
    if len(pixels) != WIDTH * HEIGHT * 4:
        raise ValueError('Expected exactly 32768 bytes of 128x64 BGRA8 pixels')
    # DDS_HEADER plus DDS_PIXELFORMAT; masks describe byte order B,G,R,A.
    header = [124, 0x100f, HEIGHT, WIDTH, WIDTH * 4, 0, 1]
    header += [0] * 11
    header += [32, 0x41, 0, 32, 0x00ff0000, 0x0000ff00, 0x000000ff, 0xff000000]
    header += [0x1000, 0, 0, 0, 0]
    return b'DDS ' + struct.pack('<31I', *header) + pixels


def texture_object():
    """Binary 2D clamp UI TOBJ; sampler matches the game's plain white UI image."""
    header = bytearray.fromhex('010ab170000000000000000000000000000000000100000002000303020002020000000000010000')
    path = (TEXTURE_BASE + '.dds').encode('ascii')
    return bytes(header) + struct.pack('<II', len(path), 0) + path


def original_work_notice():
    return (
        '\nOriginal artwork and original code by Just69Glitch are licensed under MIT.\n'
        'SCS Software retains ownership of its stock UI layout; that layout is excluded '
        'from the MIT license below.\n\n'
        + (ROOT / 'LICENSE').read_text(encoding='utf-8')
    )


def package_payload(stock, pixels, workshop=False):
    """Create the shared HUD payload; only Workshop metadata differs."""
    stock, pixels = map(Path, (stock, pixels))
    # Validate all inputs before creating any output.
    ui = add_indicator(stock.read_text(encoding='utf-8-sig'))
    dds = bgra_dds(pixels.read_bytes())
    manifest = '''SiiNunit
{
mod_package : .package {
 package_version: "__DTI_VERSION__"
 display_name: "Smart Throttle Indicator"
 author: "Just69Glitch"
 category[]: "ui"
 compatible_versions[]: "1.62.3.3"
 icon: "mod_icon.jpg"
 description_file: "mod_description.txt"
}
}
'''
    manifest = manifest.replace('__DTI_VERSION__', VERSION)
    if workshop:
        manifest = re.sub(r'(?m)^ (?:display_name|compatible_versions\[\]):.*\n', '', manifest)
    description = """Smart Throttle Indicator

Shows an amber pedal beside the stock speedometer indicators while Smart Throttle Control is engaged.
The icon and its space disappear when released. An optional inactive icon, colors and opacity are configurable.

Requires the matching game-loaded plugin, installed once using the installer.
Enable Smart Throttle Control in the game's Controls settings. No companion app is needed.

Stock UI layout: SCS Software Euro Truck Simulator 2 1.62. Pedal artwork is original.
"""
    description += original_work_notice()
    material = f'''effect : "ui.rfx" {{
 texture : "texture" {{
  source : "{TEXTURE_BASE}.tobj"
  u_address : clamp
  v_address : clamp
  mip_filter : none
 }}
}}
'''
    payload = {
        'manifest.sii': manifest.encode(),
        'mod_icon.jpg': (ROOT / 'assets/mod_icon.jpg').read_bytes(),
        'mod_description.txt': description.encode(),
        'ui/adviser_tachometer.sii': ui.encode(),
        'material/ui/dti/indicator.mat': material.encode(),
        'material/ui/dti/indicator.tobj': texture_object(),
        'material/ui/dti/indicator.dds': dds,
    }
    return payload


def write_package(payload, output, archive):
    """Write an exact tree and a deterministic archive, refusing stale extra files."""
    output, archive = map(Path, (output, archive))
    if output.is_symlink() or any(p.is_symlink() for p in output.rglob('*')):
        raise ValueError('Package output must not contain symbolic links')
    existing = {p.relative_to(output).as_posix() for p in output.rglob('*') if p.is_file()}
    unexpected = existing - payload.keys()
    if unexpected:
        raise ValueError('Unexpected package output files: ' + ', '.join(sorted(unexpected)))
    for name, data in payload.items():
        path = output / name
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_bytes(data)
    archive.parent.mkdir(parents=True, exist_ok=True)
    with zipfile.ZipFile(archive, 'w', compression=zipfile.ZIP_STORED) as destination:
        for name, data in sorted(payload.items()):
            info = zipfile.ZipInfo(name, date_time=(2026, 11, 29, 0, 0, 0))
            info.compress_type = zipfile.ZIP_STORED
            destination.writestr(info, data)
    return archive


def build_package(stock, pixels, output, archive):
    """Build the standalone Mod Manager package for the tested game revision."""
    return write_package(package_payload(stock, pixels), output, archive)


def build_workshop_package(stock, pixels, output, archive):
    """Build SCS Workshop uploader content without executables or default settings.

    The SCS uploader requires one universal fallback. Making it informational
    prevents untested versions from receiving gameplay files.
    https://modding.scssoft.com/wiki/Documentation/Engine/Units/package_version_info
    """
    content = package_payload(stock, pixels, workshop=True)
    versions = f'''SiiNunit
{{
package_version_info : .tested {{
 package_name: "{WORKSHOP_PACKAGE}"
 compatible_versions[]: "{TESTED_GAME_VERSION}"
}}
package_version_info : .unsupported {{
 package_name: "unsupported"
 informational: true
}}
}}
'''
    payload = {'versions.sii': versions.encode()}
    payload.update({WORKSHOP_PACKAGE + '/' + name: data for name, data in content.items()})
    informational = {name: content[name] for name in
                     ('manifest.sii', 'mod_icon.jpg', 'mod_description.txt')}
    informational['mod_description.txt'] = (
        'Smart Throttle Indicator supports Euro Truck Simulator 2 1.62.3.3 only.\n'
        'This informational package contains no HUD modification.\n'
        'Use the tested game revision and matching plugin, or wait for a compatible release.\n'
        + original_work_notice()
    ).encode()
    payload.update({'unsupported/' + name: data for name, data in informational.items()})
    return write_package(payload, output, archive)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--stock', type=Path, default=ROOT / 'assets/stock/adviser_tachometer.sii')
    parser.add_argument('--pixels', type=Path, default=ROOT / 'build/icon_off.bgra')
    parser.add_argument('--output', type=Path, default=ROOT / 'build/mod')
    parser.add_argument('--archive', type=Path, default=ROOT / 'dist/double_throttle_indicator.scs')
    parser.add_argument('--workshop-output', type=Path, default=ROOT / 'build/workshop')
    parser.add_argument('--workshop-archive', type=Path,
                        default=ROOT / f'dist/SmartThrottleIndicator-Workshop-{VERSION}.zip')
    args = parser.parse_args()
    result = build_package(args.stock, args.pixels, args.output, args.archive)
    print(f'Built {result}')
    workshop = build_workshop_package(args.stock, args.pixels, args.workshop_output,
                                      args.workshop_archive)
    print(f'Built {workshop}')


if __name__ == '__main__':
    main()
