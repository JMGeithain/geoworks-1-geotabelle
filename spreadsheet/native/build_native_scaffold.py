#!/usr/bin/env python3
"""Exact PC/GEOS 1.x application scaffold using the supplied native object tree.

This module packs native resources; it does not use modern GEOS class layouts.
The default proof draws a grid in a real native GenView. The spreadsheet engine,
input handlers and document operations are separate implementation work.
"""
from pathlib import Path
import argparse
import hashlib
import importlib.util
import json
import struct

WORKSPACE = Path(__file__).resolve().parents[2]
spec = importlib.util.spec_from_file_location('native_geodes', WORKSPACE / 'pm-backport/native-binary/inspect_geodes.py')
geodes = importlib.util.module_from_spec(spec)
spec.loader.exec_module(geodes)
TEMPLATE = WORKSPACE / 'pm-backport/target-original/GWSVGA/WORLD/EXTRAS/BOUNCE.GEO'
CLASS_OFFSET = 0x40
VIEW_WINDOW = 0x100


class Code:
    def __init__(self):
        self.data = bytearray()
        self.relocations = []
        self.labels = {}
        self.jumps = []

    def label(self, name):
        self.labels[name] = len(self.data)

    def emit(self, data):
        self.data.extend(bytes.fromhex(data) if isinstance(data, str) else data)

    def word(self, value):
        self.emit(struct.pack('<H', value))

    def kernel(self, ordinal):
        self.emit('9a')
        self.relocations.append({'info': 0, 'extra': 0, 'offset': len(self.data)})
        self.emit(struct.pack('<HH', ordinal, 0))

    def jump(self, opcode, label):
        self.emit(opcode)
        self.jumps.append((len(self.data), label))
        self.emit('00')

    def finish(self):
        for pos, label in self.jumps:
            displacement = self.labels[label] - (pos + 1)
            if not -128 <= displacement <= 127:
                raise ValueError('Short branch out of range')
            self.data[pos] = displacement & 255
        return bytes(self.data), list(self.relocations)


def proof_code():
    c = Code()
    c.label('open')
    c.emit('06 1f bf 40 00')       # DS=ES=dgroup, superclass contract
    c.kernel(489)                  # ObjCallSuperNoLock
    c.emit('cb')
    c.label('close')
    c.emit('33 c9 cb')              # no additional state block
    c.label('attach')
    c.emit('bf 40 00')
    c.kernel(489)
    c.emit('cb')
    c.label('view_closed')
    c.emit('c7 06 00 01 00 00 bf 40 00')
    c.kernel(489)
    c.emit('cb')
    c.label('exposed')
    c.emit('89 0e 00 01 8b f9')     # save window, DI=window
    c.kernel(211)                  # GrCreateState, DI=GState
    c.kernel(446)                  # GrBeginUpdate
    c.emit('b8 0f 00')
    c.kernel(355)                  # GrSetAreaColor white
    c.emit('33 c0 33 db b9 80 02 ba a4 01')
    c.kernel(336)                  # white background 640x420
    c.emit('b8 07 00')
    c.kernel(355)                  # header light grey
    c.emit('33 c0 33 db b9 80 02 ba 16 00')
    c.kernel(336)
    c.emit('33 c0 33 db b9 24 00 ba a4 01')
    c.kernel(336)
    c.emit('33 c0')
    c.kernel(355)                  # black grid
    c.emit('b8 24 00')              # x=36, each column 80px
    c.label('vertical')
    c.emit('8b c8 33 db ba a4 01 50')
    c.kernel(336)
    c.emit('58 05 50 00 3d 81 02')
    c.jump('72', 'vertical')
    c.emit('bb 16 00')              # y=22, each row 22px
    c.label('horizontal')
    c.emit('33 c0 b9 80 02 8b d3 53')
    c.kernel(336)
    c.emit('5b 83 c3 16 81 fb a5 01')
    c.jump('72', 'horizontal')
    c.kernel(447)                  # GrEndUpdate
    c.kernel(212)                  # GrDestroyState
    c.emit('cb')
    code, relocs = c.finish()
    methods = [(0x0A01, c.labels['open']), (0x0A03, c.labels['close']),
               (0x0004, c.labels['attach']), (0x0057, c.labels['view_closed']),
               (0x0049, c.labels['exposed'])]
    return code, relocs, methods


def pack(output, code, code_relocations, methods, *, initialized=None,
         data_size=0x200, stack_size=8192, template=TEMPLATE,
         object_resources=None, long_name='Sheet1 Spreadsheet',
         permanent_name='sheet1', token=b'SHT1', extra_resources=None,
         globals_start=VIEW_WINDOW, release=(0, 1, 0, 0), code_flags=None,
         extra_imports=()):
    source = template.read_bytes()
    report = geodes.inspect(template)
    assert report['format'] == 'GEOS 1.x geode'
    assert report['permanent_name'] == 'bounce'
    assert report['kernel_protocol'] == [622, 3]
    assert report['imports'][0]['name'] == 'ui'
    assert len(methods) <= 128
    assert 0x52 + len(methods) * 6 <= globals_start <= data_size
    original_resources = []
    for row in report['resources']:
        pos = row['file_offset']
        original_resources.append((bytearray(source[pos:pos + row['size']]),
            bytearray(source[row['relocation_offset']:row['relocation_offset'] + row['relocation_bytes']])))

    # TPD1X is 64 bytes; stackBot is word20. The native process class has
    # an 18-byte header followed by method IDs and corresponding far pointers.
    class_bytes = bytearray(original_resources[1][0][0x40:0x52])
    struct.pack_into('<H', class_bytes, 6, len(methods))
    dgroup = bytearray(data_size)
    dgroup[:64] = original_resources[1][0][:64]
    struct.pack_into('<H', dgroup, 20, data_size)
    dgroup[0x40:0x52] = class_bytes
    dgroup_relocs = bytearray(struct.pack('<BBH', 0x11, 0, 0x40) + struct.pack('<BBH', 0x12, 0, 0x42))
    pos = 0x52
    for message, address in methods:
        struct.pack_into('<H', dgroup, pos, message)
        pos += 2
    for message, address in methods:
        struct.pack_into('<HH', dgroup, pos, address, 2)
        dgroup_relocs.extend(struct.pack('<BBH', 0x22, 0, pos + 2))
        pos += 4
    assert pos <= globals_start
    if initialized:
        for offset, value in initialized:
            assert globals_start <= offset and offset + len(value) <= data_size
            dgroup[offset:offset + len(value)] = value

    resources = list(original_resources)
    if object_resources:
        for resource_index, pair in object_resources.items():
            payload, records = pair
            resources[resource_index] = (bytearray(payload), bytearray(records))
    resources[1] = (dgroup, dgroup_relocs)
    code = bytearray(code)
    code.extend(bytes((-len(code)) % 16))
    resources[2] = (code, bytearray(b''.join(struct.pack('<BBH', r['info'], r.get('extra', 0), r['offset']) for r in code_relocations)))
    flags = [int(r['flags'], 16) for r in report['resources']]
    if code_flags is not None:
        flags[2] = code_flags
    if extra_resources:
        for resource in extra_resources:
            assert resource['resource'] == len(resources)
            records = b''.join(struct.pack('<BBH', r['info'], r.get('extra', 0), r['offset']) for r in resource['relocations'])
            resources.append((bytearray(resource['data']), bytearray(records)))
            flags.append(resource['flags'])
    if not object_resources or 3 not in object_resources:
        ui = resources[3][0]
        # Exact native 1.x primary+view objects recovered from this template.
        assert struct.unpack_from('<H', ui, 0x4E + 0x10)[0] == 0x2A
        struct.pack_into('<H', ui, 0x4E + 0x10, 0x38)  # omit On/Off group
        assert struct.unpack_from('<HH', ui, 0x12E + 0x32) == (200, 70)
        struct.pack_into('<HH', ui, 0x12E + 0x32, 640, 420)
    for payload, reloc in resources:
        payload[:] = payload.replace(b'Bounce\0', b'Sheet1\0')
        payload[:] = payload.replace(b'BONC', b'SHT1')
    table_start = report['table_offsets']['resource_sizes']
    count = len(resources)
    tables = {'resource_sizes': table_start, 'resource_positions': table_start + count * 2,
              'resource_relocation_sizes': table_start + count * 6,
              'resource_flags': table_start + count * 8, 'end': table_start + count * 10}
    # Additional library imports (GeoTabelle: spool for the PrintControl, as
    # in Notizblock) follow the ui import; 14 bytes each: name, attributes,
    # protocol. Resource tables move behind them.
    result = bytearray(source[:table_start])
    for name, attributes, protocol in extra_imports:
        result += name.encode('ascii').ljust(8, b' ') + struct.pack('<3H', attributes, *protocol)
    if extra_imports:
        imports = len(report['imports']) + len(extra_imports)
        struct.pack_into('<H', result, 0xD2, imports)
        struct.pack_into('<H', result, 0x114, imports)
        table_start = len(result)
        tables = {'resource_sizes': table_start, 'resource_positions': table_start + count * 2,
                  'resource_relocation_sizes': table_start + count * 6,
                  'resource_flags': table_start + count * 8, 'end': table_start + count * 10}
    result += bytearray(count * 10)
    struct.pack_into('<H', result, 0xD0, count)
    struct.pack_into('<H', result, 0x118, count)
    assert len(token) == 4
    assert len(long_name.encode('ascii')) <= 35
    assert len(permanent_name.encode('ascii')) <= 8
    result[20:24] = token
    result[32:68] = long_name.encode('ascii').ljust(36, b'\0')
    result[0xF4:0xFC] = permanent_name.encode('ascii').ljust(8, b' ')
    result[0x100:0x104] = token
    struct.pack_into('<H', result, 0xD6, stack_size)
    # App version/protocol is independent of imported kernel/UI protocols.
    for offset in (8, 0xE6):
        struct.pack_into('<4H', result, offset, *release)
    for offset in (16, 0xEE):
        struct.pack_into('<2H', result, offset, 1, 0)
    for index, (payload, reloc) in enumerate(resources):
        assert len(payload) % 16 == 0
        struct.pack_into('<H', result, tables['resource_sizes'] + index * 2, len(payload))
        struct.pack_into('<I', result, tables['resource_positions'] + index * 4, len(result))
        struct.pack_into('<H', result, tables['resource_relocation_sizes'] + index * 2, len(reloc))
        struct.pack_into('<H', result, tables['resource_flags'] + index * 2, flags[index])
        result.extend(payload)
        result.extend(reloc)
    output.parent.mkdir(parents=True, exist_ok=True)
    output.write_bytes(result)
    verified = geodes.inspect(output)
    assert not verified['validation_errors'], verified['validation_errors']
    if code_flags is not None:
        assert int(verified['resources'][2]['flags'], 16) == code_flags
    manifest = {'scope': 'Native application scaffold/grid proof; spreadsheet features not yet integrated',
                'template_sha256': hashlib.sha256(source).hexdigest(),
                'output_sha256': hashlib.sha256(result).hexdigest(),
                'kernel_protocol': verified['kernel_protocol'], 'imports': verified['imports'],
                'process_class': {'resource': 1, 'offset': 64, 'methods': methods},
                'data_size': data_size, 'stack_size': stack_size,
                'application_release': list(release),
                'validation_errors': verified['validation_errors']}
    output.with_suffix('.json').write_text(json.dumps(manifest, indent=2) + '\n')
    return manifest


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('output', type=Path)
    args = parser.parse_args()
    code, relocs, methods = proof_code()
    print(json.dumps(pack(args.output, code, relocs, methods), indent=2))
