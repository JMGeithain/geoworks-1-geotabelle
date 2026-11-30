#!/usr/bin/env python3
"""Execute the actual converted 16-bit core with independent stack/data segments."""
from pathlib import Path
import json
import struct
from unicorn import Uc, UC_ARCH_X86, UC_MODE_16, UC_HOOK_CODE
from unicorn.x86_const import *
from mz_to_geos import convert

ROOT = Path(__file__).resolve().parent
core = convert(ROOT / 'app-objects/sheet-core.exe', ROOT / 'app-objects/sheet-core.map')
segments = {11: 0x1000, 12: 0x3000}
extra_segments = iter([0x2000, 0x4000, 0x8000])
for resource in core['resources']:
    if resource['resource'] not in segments:
        segments[resource['resource']] = next(extra_segments)
uc = Uc(UC_ARCH_X86, UC_MODE_16)
uc.mem_map(0, 0x100000)
for row in core['resources']:
    payload = bytearray(row['data'])
    for fixup in row['relocations']:
        offset = fixup['offset']
        target = struct.unpack_from('<H', payload, offset)[0]
        struct.pack_into('<H', payload, offset, segments[target])
    uc.mem_write(segments[row['resource']] * 16, bytes(payload))
uc.mem_write(0xf0000, b'\xf4')
uc.mem_write(0xe0000, b'\xcb' * 0x20)
count = [0]
heap = {}
heap_calls = [0, 0]


def trace(machine, address, size, data):
    if address == 0xf0000:
        machine.emu_stop()
        return
    if address in (0xe0000, 0xe0010):
        stack = machine.reg_read(UC_X86_REG_SS) * 16 + machine.reg_read(UC_X86_REG_SP)
        if address == 0xe0000:
            size = struct.unpack('<H', machine.mem_read(stack + 8, 2))[0]
            candidate = 0x90000
            for segment, length in sorted(heap.items()):
                if candidate + size <= segment * 16:
                    break
                candidate = max(candidate, segment * 16 + ((length + 255) & ~255))
            assert candidate + size <= 0xd0000
            segment = candidate // 16
            heap[segment] = size
            machine.mem_write(candidate, bytes(size))
            machine.reg_write(UC_X86_REG_AX, 0)
            machine.reg_write(UC_X86_REG_DX, segment)
            heap_calls[0] += 1
        else:
            offset, segment = struct.unpack('<HH', machine.mem_read(stack + 8, 4))
            assert offset == 0 and segment in heap
            del heap[segment]
            heap_calls[1] += 1
    count[0] += 1
    opcode = bytes(machine.mem_read(address, 1))[0]
    assert opcode not in range(0xD8, 0xE0) and opcode != 0x9B, ('x87 executed', hex(address))
    assert opcode != 0xCD, ('DOS/BIOS interrupt executed', hex(address))


uc.hook_add(UC_HOOK_CODE, trace)


def call(name, parameters=b''):
    symbol = core['symbols'][name]
    cs, ip = segments[symbol['resource']], symbol['offset']
    uc.reg_write(UC_X86_REG_CS, cs)
    uc.reg_write(UC_X86_REG_IP, ip)
    uc.reg_write(UC_X86_REG_DS, segments[12])
    uc.reg_write(UC_X86_REG_SS, 0x7000)
    uc.reg_write(UC_X86_REG_SP, 0xFF00)
    uc.mem_write(0x7FF00, struct.pack('<HH', 0, 0xf000) + parameters)
    uc.emu_start(cs * 16 + ip, 0xf0001, count=3000000)
    assert uc.reg_read(UC_X86_REG_CS) == 0xf000, ('Function did not return', name)
    return uc.reg_read(UC_X86_REG_AX)


state = struct.pack('<HH', 0, 0x5000)
state_size = call('_app_state_bytes')
assert 40000 < state_size < 60000, state_size
host = struct.pack('<10H', 0, 0, 0, 0, 0, 0, 0, 0xe000, 0x10, 0xe000)
uc.mem_write(0x6a000, host)
call('_app_init', state + struct.pack('<HH', 0, 0x6a00))
results = []
for row, text in [(0, '5'), (1, '7'), (2, '=SUM(A1:A2)*2')]:
    uc.mem_write(0x69000, text.encode('ascii') + b'\0')
    status = call('_sheet_set', state + struct.pack('<HHHH', row, 0, 0, 0x6900))
    assert status == 0, status
call('_sheet_recalc', state)


def formatted(row, col=0):
    uc.mem_write(0x68000, bytes(128))
    call('_sheet_format', state + struct.pack('<HHHHH', row, col, 0, 0x6800, 128))
    return bytes(uc.mem_read(0x68000, 128)).split(b'\0')[0].decode('ascii')


assert formatted(2) == '24', formatted(2)
results.append({'formula': '=SUM(A1:A2)*2', 'A1': '5', 'A2': '7', 'display': formatted(2)})
call('_app_character', state + struct.pack('<H', ord('2')))
call('_app_key', state + struct.pack('<HH', 5, 0))
assert formatted(0) == '2'
assert formatted(2) == '18', formatted(2)
results.append({'operation': 'app_character + Enter changes A1 and recalculates', 'A1': formatted(0), 'A3': formatted(2)})
edge_cases = [
    ('=1/0', '#DIV/0!'),
    ('=1e300*1e300', '#NUM!'),
    ('=SQRT(-1)', '#NUM!'),
    ('=B5', '#CYCLE!'),
    ('=B4', '#CYCLE!'),
    ('=(2^-3)*1000', '125'),
    ('=ROUND(12.345,2)', '12.35'),
    ('=MOD(-7,3)', '2'),
    ('=SQRT(9)', '3'),
    ('=2^0.5', '#NUM!'),
    ('=IF(0,1/0,7)', '7'),
    ('-0.125', '-0.125'),
]
for row, (text, expected) in enumerate(edge_cases):
    uc.mem_write(0x69000, text.encode('ascii') + b'\0')
    assert call('_sheet_set', state + struct.pack('<HHHH', row, 1, 0, 0x6900)) == 0
call('_sheet_recalc', state)
for row, (text, expected) in enumerate(edge_cases):
    actual = formatted(row, 1)
    assert actual == expected, (text, actual, expected)
    results.append({'formula': text, 'display': actual, 'expected': expected})
call('_app_dispose', state)
assert not heap, heap
report = {'mz_sha256': core['mz_sha256'], 'converted_native_relocations': core['relocation_count'],
          'resources': [{'id': row['resource'], 'bytes': len(row['data'])} for row in core['resources']],
          'app_state_size': state_size, 'SS_ne_DS': True, 'x87_executed': False,
          'DOS_or_BIOS_interrupts_executed': False, 'instructions': count[0],
          'C_CODE_frames': len(core['code_frames']), 'heap_allocations': heap_calls[0],
          'heap_releases': heap_calls[1], 'results': results}
(ROOT / 'converted-core-validation.json').write_text(json.dumps(report, indent=2) + '\n')
print(json.dumps(report, indent=2))
