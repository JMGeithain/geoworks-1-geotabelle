#!/usr/bin/env python3
"""Produce separate native desktop icon overrides; do not alter application bins."""
import hashlib
import json
from pathlib import Path
import build_object_scaffold as objects
from native_bitmap_art import read_art, native_moniker, scale_mono_vertical, save_preview

ROOT = Path(__file__).resolve().parents[3]
HERE = Path(__file__).resolve().parent


def generate():
    source = ROOT / 'spreadsheet/upstream/geocalc/originals/Appl/GeoCalc/Art/mkrGeoCalc.ui'
    artwork = read_art(source)
    bounce = ROOT / 'pm-backport/target-original/GWSVGA/WORLD/EXTRAS/BOUNCE.GEO'
    report = objects.inspector.inspect(bounce)
    binary = bounce.read_bytes()
    output = HERE / 'icon-proposal'
    output.mkdir(exist_ok=True)
    images = [(5, artwork['GeoCalcSCGAMoniker'], True),
              (6, scale_mono_vertical(artwork['GeoCalcLMMoniker'], 18), True),
              (7, artwork['GeoCalcSMMoniker'], False),
              (8, artwork['GeoCalcSCMoniker'], False),
              (9, artwork['GeoCalcLMMoniker'], False),
              (10, artwork['GeoCalcLCMoniker'], False)]
    manifest = {'status': 'Standalone native icon proposal; not integrated or runtime tested.',
                'source': str(source.relative_to(ROOT)),
                'source_sha256': hashlib.sha256(source.read_bytes()).hexdigest(),
                'template': str(bounce.relative_to(ROOT)), 'resources': []}
    for number, art, squished in images:
        row = report['resources'][number]
        block = objects.Block(binary[row['file_offset']:row['file_offset'] + row['size']])
        block.put(0x22, native_moniker(art, squished), 2)
        data = block.pack()
        filename = f'ICON-{number}.bin'
        (output / filename).write_bytes(data)
        save_preview(art, output / f'ICON-{number}.png')
        manifest['resources'].append({'resource': number, 'chunk': 0x22,
            'filename': filename, 'bytes': len(data), 'flags': int(row['flags'], 16),
            'source_moniker': art['name'], 'width': art['width'], 'height': art['height'],
            'color': art['color'], 'squished': squished,
            'derivation': art.get('derivation', 'Original pixel and mask data'),
            'relocations': [{'info': 0x23, 'extra': 0, 'offset': 0}]})
    (output / 'icon-proposal.json').write_text(json.dumps(manifest, indent=2) + '\n')
    print(json.dumps({'output': str(output), 'resources': len(images)}, indent=2))


if __name__ == '__main__':
    generate()
