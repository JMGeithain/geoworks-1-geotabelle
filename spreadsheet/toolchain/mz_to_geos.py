#!/usr/bin/env python3
"""Convert this project's freestanding 16-bit C MZ into native GEOS resources.

The MZ is a linker container, not a DOS program: no DOS startup or stack is
linked. Each packed CODE frame becomes a separate fixed native resource, with
a separate DGROUP resource. It rejects unknown aliases instead of guessing.
Native resources must be fixed because the bridge calls them through far
segment fixups directly. The process thread supplies its separate stack.
"""
from pathlib import Path
import argparse
import hashlib
import json
import re
import struct


def convert(mz_path, map_path, code_resource=11, data_resource=12,
            extra_code_resource_start=14):
    mz_path, map_path = Path(mz_path), Path(map_path)
    raw = mz_path.read_bytes()
    if raw[:2] != b'MZ':
        raise ValueError('Expected the freestanding Watcom MZ container')
    u16 = lambda off: struct.unpack_from('<H', raw, off)[0]
    header_size = u16(8) * 16
    if header_size > len(raw):
        raise ValueError('Invalid MZ header size')
    image = bytearray(raw[header_size:])
    text = map_path.read_text()
    group = re.search(r'^DGROUP\s+([0-9a-f]+):([0-9a-f]+)\s+([0-9a-f]+)\s*$', text, re.I | re.M)
    if not group:
        raise ValueError('No unambiguous DGROUP in the link map')
    data_frame, data_offset, data_size = [int(x, 16) for x in group.groups()]
    data_start = data_frame * 16
    data_actual_start = data_start + data_offset
    data_end = data_actual_start + data_size
    # WLINK packs logical code segments into physical frames. Its segment
    # table, rather than an assumed frame zero, defines those exact frames.
    frames = {}
    for line in text.splitlines():
        match = re.match(r'^(\S+)\s+(\S+)\s+(\S+)\s+([0-9a-f]+):([0-9a-f]+)\s+([0-9a-f]+)\s*$', line, re.I)
        if not match or match[2].upper() != 'CODE':
            continue
        frame, offset, size = [int(match[x], 16) for x in (4, 5, 6)]
        if not size:
            continue
        row = frames.setdefault(frame, {'frame': frame, 'offset_start': offset,
                                        'offset_end': offset + size, 'segments': []})
        row['offset_start'] = min(row['offset_start'], offset)
        row['offset_end'] = max(row['offset_end'], offset + size)
        row['segments'].append(match[1])
    if not frames or data_frame in frames:
        raise ValueError('CODE frames and DGROUP must be present and separate')
    frame_rows = [frames[key] for key in sorted(frames)]
    if code_resource == data_resource or 13 in (code_resource, data_resource):
        raise ValueError('C resources must be distinct and must reserve document resource13')
    used_ids = {code_resource, data_resource, 13}
    next_extra = extra_code_resource_start
    for index, row in enumerate(frame_rows):
        if index == 0:
            row['resource'] = code_resource
        else:
            while next_extra in used_ids:
                next_extra += 1
            row['resource'] = next_extra
            used_ids.add(next_extra)
            next_extra += 1
        row['start'] = row['frame'] * 16 + row['offset_start']
        row['end'] = row['frame'] * 16 + row['offset_end']
    spans = [(row['start'], row['end']) for row in frame_rows]
    spans.append((data_actual_start, data_end))
    ordered_spans = sorted(spans)
    if any(left[1] > right[0] for left, right in zip(ordered_spans, ordered_spans[1:])):
        raise ValueError('CODE and DGROUP actual address ranges overlap')
    known_end = max(end for start, end in spans)
    if len(image) > known_end:
        raise ValueError('Unexpected overlay or data outside known native frames')
    image.extend(bytes(known_end - len(image)))
    resources = {}
    owners = []
    for row in frame_rows:
        base = row['frame'] * 16
        resources[row['resource']] = {
            'resource': row['resource'], 'role': 'C_CODE', 'flags': 0x0A80,
            'original_frame': row['frame'], 'data': bytearray(image[base:row['end']]),
            'relocations': [],
        }
        owners.append((row['start'], row['end'], base, row['resource']))
    resources[data_resource] = {
        'resource': data_resource, 'role': 'C_DATA', 'flags': 0x0080,
        'original_frame': data_frame, 'data': bytearray(image[data_start:data_end]),
        'relocations': [],
    }
    owners.append((data_actual_start, data_end, data_start, data_resource))
    # A physical frame can start at a nonzero paragraph offset. Retain its
    # unused leading bytes so all compiler-produced near offsets remain exact.
    frame_targets = {row['frame']: row['resource'] for row in frame_rows}
    frame_targets[data_frame] = data_resource

    def locate(linear, width=1):
        matches = [(base, resource) for start, end, base, resource in owners
                   if start <= linear and linear + width <= end]
        if len(matches) != 1:
            raise ValueError('Address %#x is not inside exactly one native frame' % linear)
        base, resource = matches[0]
        return resources[resource], linear - base
    seen = set()
    for index in range(u16(6)):
        record = u16(24) + index * 4
        if record + 4 > header_size:
            raise ValueError('MZ relocation lies outside its header')
        offset, segment = struct.unpack_from('<HH', raw, record)
        source = segment * 16 + offset
        if source in seen or source + 2 > len(image):
            raise ValueError('Duplicate or invalid MZ relocation')
        seen.add(source)
        target_frame = struct.unpack_from('<H', image, source)[0]
        if target_frame not in frame_targets:
            raise ValueError('Unsupported MZ target frame %#x at %#x' % (target_frame, source))
        target_resource = frame_targets[target_frame]
        owner, local = locate(source, 2)
        struct.pack_into('<H', owner['data'], local, target_resource)
        owner['relocations'].append({'info': 0x22, 'extra': 0, 'offset': local})
    for row in resources.values():
        if not 0 < len(row['data']) <= 65520:
            raise ValueError('Native frame needs1..65520 bytes; use WLINK PACKCODE60000')
        row['data'].extend(bytes((-len(row['data'])) % 16))
        row['data'] = bytes(row['data'])
        row['relocations'].sort(key=lambda x: x['offset'])

    symbols = {}
    memory_map = text.split('|   Memory Map   |')[-1]
    for line in memory_map.splitlines():
        match = re.match(r'^([0-9a-f]+):([0-9a-f]+)[*+]?\s+(\S+)\s*$', line, re.I)
        if not match:
            continue
        frame, offset, name = int(match[1], 16), int(match[2], 16), match[3]
        linear = frame * 16 + offset
        try:
            owner, local = locate(linear)
        except ValueError as error:
            raise ValueError('Public symbol outside known resources: ' + name) from error
        address = {'resource': owner['resource'], 'offset': local}
        if name in symbols and symbols[name] != address:
            raise ValueError('Ambiguous public symbol: ' + name)
        symbols[name] = address
    return {
        'mz_sha256': hashlib.sha256(raw).hexdigest(), 'map_sha256': hashlib.sha256(text.encode()).hexdigest(),
        'code_resource': code_resource, 'data_resource': data_resource,
        'extra_code_resource_start': extra_code_resource_start,
        'code_frames': frame_rows,
        'original_data_frame': data_frame, 'data_group_offset': data_offset,
        'code_bytes_before_padding': sum(row['offset_end'] for row in frame_rows),
        'data_bytes_before_padding': data_offset + data_size,
        'relocation_count': len(seen), 'resources': [resources[key] for key in sorted(resources)], 'symbols': symbols,
        'limits': ['One or more CODE frames and one DGROUP frame; each<=65520 bytes',
                   'Resource13 reserved for native document objects', 'Fixed native resources required',
                   'The MZ is freestanding; never execute it as a DOS application'],
    }


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('mz', type=Path)
    parser.add_argument('map', type=Path)
    parser.add_argument('output', type=Path)
    parser.add_argument('--code-resource', type=int, default=11)
    parser.add_argument('--data-resource', type=int, default=12)
    parser.add_argument('--extra-code-resource-start', type=int, default=14)
    args = parser.parse_args()
    result = convert(args.mz, args.map, args.code_resource, args.data_resource, args.extra_code_resource_start)
    args.output.mkdir(parents=True, exist_ok=True)
    manifest = {k: v for k, v in result.items() if k != 'resources'}
    manifest['resources'] = []
    for row in result['resources']:
        stem = 'resource-%d' % row['resource']
        (args.output / (stem + '.bin')).write_bytes(row['data'])
        manifest['resources'].append({k: v for k, v in row.items() if k != 'data'})
    (args.output / 'c-resources.json').write_text(json.dumps(manifest, indent=2) + '\n')
    print(json.dumps({'relocations': result['relocation_count'],
                      'resources': [{'id': r['resource'], 'bytes': len(r['data']), 'fixups': len(r['relocations'])} for r in result['resources']],
                      'symbols': len(result['symbols'])}, indent=2))


if __name__ == '__main__':
    main()
