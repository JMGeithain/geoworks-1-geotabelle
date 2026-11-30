#!/usr/bin/env python3
"""Wrap pinned PC/GEOS bitmap artwork in the proved native 1.x VM format.

Only bitmap pixels/masks are read from the UI source. Object headers and the
GEOS 2.x graphics-string command stream are not copied into native resources.
"""
import re
import struct
from pathlib import Path


def unpackbits(data):
    output = bytearray()
    cursor = 0
    while cursor < len(data):
        control = data[cursor]
        cursor += 1
        if control < 128:
            count = control + 1
            assert cursor + count <= len(data)
            output.extend(data[cursor:cursor + count])
            cursor += count
        elif control > 128:
            assert cursor < len(data)
            output.extend(bytes([data[cursor]]) * (257 - control))
            cursor += 1
    return bytes(output)


def packbits(data):
    output = bytearray()
    cursor = 0
    while cursor < len(data):
        repeat = 1
        while cursor + repeat < len(data) and repeat < 128 and data[cursor + repeat] == data[cursor]:
            repeat += 1
        if repeat >= 3:
            output.extend((257 - repeat, data[cursor]))
            cursor += repeat
            continue
        start = cursor
        cursor += repeat
        while cursor < len(data) and cursor - start < 128:
            repeat = 1
            while cursor + repeat < len(data) and repeat < 128 and data[cursor + repeat] == data[cursor]:
                repeat += 1
            if repeat >= 3:
                break
            cursor += min(repeat, 128 - (cursor - start))
        output.append(cursor - start - 1)
        output.extend(data[start:cursor])
    assert unpackbits(output) == data
    return bytes(output)


def read_art(path):
    result = {}
    text = Path(path).read_text()
    for match in re.finditer(r'visMoniker\s+(\w+)\s*=\s*\{(.*?)^\}', text, re.M | re.S):
        name, body = match.groups()
        bitmap = re.search(r'Bitmap\s*<\s*(\d+)\s*,\s*(\d+)\s*,\s*([^,]+),\s*([^>]+)>', body)
        if not bitmap:
            continue
        width, height = map(int, bitmap.group(1, 2))
        packing, kind = bitmap.group(3, 4)
        color = 'BMF_4BIT' in kind
        masked = 'BMT_MASK' in kind
        assert color == masked, (name, kind)
        source = body[bitmap.end():body.index('GSEndString', bitmap.end())]
        pixels = bytes(int(v, 16) for v in re.findall(r'0x([0-9a-fA-F]{2})\b', source))
        if packing.strip() == 'BMC_PACKBITS':
            pixels = unpackbits(pixels)
        else:
            assert packing.strip() == '0', packing
        mask_bytes = (width + 7) // 8 if masked else 0
        pixel_bytes = (width + 1) // 2 if color else (width + 7) // 8
        assert len(pixels) == height * (mask_bytes + pixel_bytes), (name, len(pixels), width, height)
        result[name] = {'name': name, 'width': width, 'height': height,
                        'color': color, 'mask_bytes': mask_bytes,
                        'pixel_bytes': pixel_bytes, 'pixels': pixels,
                        'source': str(path)}
    assert result, path
    return result


def native_moniker(art, squished=False):
    width, height = art['width'], art['height']
    stride = art['mask_bytes'] + art['pixel_bytes']
    packed = bytearray()
    for row in range(height):
        data = art['pixels'][row * stride:(row + 1) * stride]
        # Keep mask/color plane boundaries, as the native bitmap decoder does.
        if art['mask_bytes']:
            packed.extend(packbits(data[:art['mask_bytes']]))
            packed.extend(packbits(data[art['mask_bytes']:]))
        else:
            packed.extend(packbits(data))
    bitmap = struct.pack('<HHBB', width, height, 1, 0x11 if art['color'] else 0) + packed
    vm_type = (0x60 if squished else 0x40) | (6 if art['color'] else 1)
    return struct.pack('<BHHBH', vm_type, width, height, 0x1a, len(bitmap)) + bitmap + b'\0'


def scale_mono_vertical(art, height):
    assert not art['color'] and not art['mask_bytes']
    stride = art['pixel_bytes']
    pixels = b''.join(art['pixels'][(y * art['height'] // height) * stride:
                                  (y * art['height'] // height + 1) * stride]
                      for y in range(height))
    return dict(art, name=art['name'] + 'CGA', height=height, pixels=pixels,
                derivation='Nearest original bitmap rows, vertical aspect conversion')


def save_preview(art, path, scale=4):
    from PIL import Image
    palette = [(0, 0, 0), (0, 0, 170), (0, 170, 0), (0, 170, 170),
               (170, 0, 0), (170, 0, 170), (170, 85, 0), (170, 170, 170),
               (85, 85, 85), (85, 85, 255), (85, 255, 85), (85, 255, 255),
               (255, 85, 85), (255, 85, 255), (255, 255, 85), (255, 255, 255)]
    image = Image.new('RGBA', (art['width'], art['height']))
    stride = art['mask_bytes'] + art['pixel_bytes']
    for y in range(art['height']):
        row = art['pixels'][y * stride:(y + 1) * stride]
        for x in range(art['width']):
            if art['color']:
                byte = row[art['mask_bytes'] + x // 2]
                index = (byte >> 4) if not x % 2 else byte & 15
                alpha = 255 if row[x // 8] & (0x80 >> (x % 8)) else 0
                image.putpixel((x, y), palette[index] + (alpha,))
            else:
                bit = row[x // 8] & (0x80 >> (x % 8))
                image.putpixel((x, y), (0, 0, 0, 255) if bit else (255, 255, 255, 0))
    image.resize((image.width * scale, image.height * scale), Image.Resampling.NEAREST).save(path)
