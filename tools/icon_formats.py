"""Read the image and PE resource formats used by the release artwork checks."""
import struct


def jpeg_size(data):
    if data[:2] != b'\xff\xd8':
        raise ValueError('Mod Manager icon must be a JPEG')
    offset = 2
    while offset + 4 <= len(data):
        if data[offset] != 0xff:
            break
        marker = data[offset + 1]
        length = struct.unpack_from('>H', data, offset + 2)[0]
        if length < 2 or offset + 2 + length > len(data):
            break
        if marker in (0xc0, 0xc1, 0xc2):
            height, width = struct.unpack_from('>HH', data, offset + 5)
            return width, height
        offset += 2 + length
    raise ValueError('JPEG has no valid image dimensions')


def ico_images(data):
    if len(data) < 6 or data[:4] != b'\0\0\1\0':
        raise ValueError('Installer icon must be an ICO')
    count = struct.unpack_from('<H', data, 4)[0]
    if not 1 <= count <= 32 or len(data) < 6 + count * 16:
        raise ValueError('Invalid ICO directory')
    images = {}
    for index in range(count):
        width, height, _, _, planes, bits, length, offset = struct.unpack_from('<BBBBHHII', data, 6 + index * 16)
        width, height = width or 256, height or 256
        if width != height or width in images or planes != 1 or bits != 32 or offset < 6 + count * 16:
            raise ValueError('ICO must contain unique square 32-bit images')
        image = data[offset:offset + length]
        if len(image) != length or image[:8] != b'\x89PNG\r\n\x1a\n' or len(image) < 29:
            raise ValueError('ICO image is incomplete or not PNG')
        if struct.unpack_from('>II', image, 16) != (width, height) or image[24:26] != b'\x08\x06':
            raise ValueError('ICO image dimensions/alpha disagree with its directory')
        images[width] = image
    return images


def executable_icons(data):
    """Return the PNG frames referenced by the executable's first native icon group."""
    pe = struct.unpack_from('<I', data, 60)[0]
    optional = pe + 24
    count = struct.unpack_from('<H', data, pe + 6)[0]
    optional_size = struct.unpack_from('<H', data, pe + 20)[0]
    if data[pe:pe + 4] != b'PE\0\0' or struct.unpack_from('<H', data, optional)[0] != 0x20b:
        raise ValueError('Icon validation requires an x64 PE32+ executable')
    sections = []
    for index in range(count):
        section = optional + optional_size + index * 40
        virtual_size, rva, raw_size, raw = struct.unpack_from('<IIII', data, section + 8)
        sections.append((rva, max(virtual_size, raw_size), raw))

    def location(rva):
        for start, size, raw in sections:
            if start <= rva < start + size:
                return raw + rva - start
        raise ValueError('PE resource points outside the executable sections')

    resource_rva = struct.unpack_from('<I', data, optional + 112 + 2 * 8)[0]
    if not resource_rva:
        raise ValueError('Executable has no native resources')
    root = location(resource_rva)

    def entries(relative):
        offset = root + relative
        named, ids = struct.unpack_from('<HH', data, offset + 12)
        if named + ids > 256:
            raise ValueError('Unexpected PE resource directory size')
        return [struct.unpack_from('<II', data, offset + 16 + index * 8) for index in range(named + ids)]

    def images(resource_type):
        types = dict(entries(0))
        if resource_type not in types or not types[resource_type] & 0x80000000:
            raise ValueError('Executable is missing its native icon resources')
        result = {}
        for identifier, child in entries(types[resource_type] & 0x7fffffff):
            if not child & 0x80000000:
                raise ValueError('Invalid resource language directory')
            languages = entries(child & 0x7fffffff)
            if not languages or languages[0][1] & 0x80000000:
                raise ValueError('Invalid native icon resource data')
            rva, size = struct.unpack_from('<II', data, root + languages[0][1])
            offset = location(rva)
            if offset + size > len(data):
                raise ValueError('Incomplete native icon resource')
            result[identifier] = data[offset:offset + size]
        return result

    icons, groups = images(3), images(14)
    if not groups:
        raise ValueError("Executable has no native icon group")
    group = next(iter(groups.values()))
    if group[:4] != b'\0\0\1\0':
        raise ValueError('Invalid native icon group')
    count = struct.unpack_from('<H', group, 4)[0]
    if not 1 <= count <= 32 or len(group) < 6 + count * 14:
        raise ValueError('Invalid native icon group size')
    result = {}
    for index in range(count):
        width, height, _, _, _, _, size, identifier = struct.unpack_from('<BBBBHHIH', group, 6 + index * 14)
        width, height = width or 256, height or 256
        image = icons[identifier]
        if width != height or len(image) != size:
            raise ValueError('Native icon group and frames disagree')
        result[width] = image
    return result
