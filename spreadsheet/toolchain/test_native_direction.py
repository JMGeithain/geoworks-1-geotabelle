#!/usr/bin/env python3
"""Poison DF at native OS returns and execute real bridge/C boundary repairs."""
from pathlib import Path
import hashlib
import json
import struct

HERE = Path(__file__).resolve().parent
path = HERE / 'test_native_bridge.py'
scope = {'__file__': str(path), '__name__': 'native_direction_harness'}
exec(compile(path.read_text().split('\nmethod(0xa01)\n', 1)[0], str(path), 'exec'), scope)
scope['POISON_KERNEL_DF'] = True
method, ccall, formatted = (scope[name] for name in ('method', 'ccall', 'formatted'))
uc = scope['uc']
CX, DX, BP = (scope['UC_X86_REG_' + name] for name in ('CX', 'DX', 'BP'))
AX = scope['UC_X86_REG_AX']


def native(message, registers=None):
    result = method(message, registers)
    assert not uc.reg_read(scope['UC_X86_REG_EFLAGS']) & 0x400
    return result


def type_cell(value):
    for ch in value:
        native(0x7b, {CX: ord(ch), DX: 0})
    native(0x7b, {CX: 13, DX: 0})


native(0xa01)
native(0x123, {CX: 0x88, DX: 0x22})
type_cell('5')
native(0x49, {CX: 0x3333})
assert formatted(0) == '5'
native(0xc0a)
assert len(scope['clipboard_registrations']) == 1
_, failed = native(0x125, {BP: 0x77, CX: 0xdead, DX: 0xbeef})
assert not failed
saved = bytes(scope['files'][0x77])
scope['document_name'] = b'Sheet.WQ1\0'
_, failed = native(0x125, {BP: 0x77, CX: 0xdead, DX: 0xbeef})
assert not failed and bytes(scope['files'][0x77][:6]) == b'\0\0\2\0\x20\x51', \
    'Filename extension scan must run forward after native object-message return'
scope['document_name'] = b'Sheet.GSS\0'
scope['files'][0x77] = bytearray(saved)
native(0x123, {CX: 0x88, DX: 0x22})
scope['positions'][0x77] = 0
_, failed = native(0x124, {BP: 0x77, CX: 0x88, DX: 0x22})
assert not failed and formatted(0) == '5'

ordinary_kernel = scope['kernel']
fault = None


def faulty_kernel(ordinal):
    if ordinal == 0 and fault == 'allocate':
        scope['carry'](True)
        uc.reg_write(scope['UC_X86_REG_EFLAGS'], uc.reg_read(scope['UC_X86_REG_EFLAGS']) | 0x400)
        scope['kernel_df_poison_events'] += 1
        return
    ordinary_kernel(ordinal)
    if ordinal == 0x3a and fault == 'read':
        scope['carry'](True)
    elif ordinal == 0x3b and fault == 'write':
        scope['carry'](True)


scope['kernel'] = faulty_kernel
fault = 'read'
scope['positions'][0x77] = 0
_, failed = native(0x124, {BP: 0x77, CX: 0x88, DX: 0x22})
assert failed and formatted(0) == '5'
assert all(struct.unpack('<H', uc.mem_read(scope['native_global'](name), 2))[0] == 0
           for name in ('DocHandle', 'DocChunk', 'Dirty'))
fault = None
scope['positions'][0x77] = 0
_, failed = native(0x124, {BP: 0x77, CX: 0x88, DX: 0x22})
assert not failed and formatted(0) == '5'
fault = 'write'
_, failed = native(0x125, {BP: 0x77, CX: 0xdead, DX: 0xbeef})
assert failed and formatted(0) == '5'
fault = 'allocate'
transfers = len(scope['clipboard_registrations'])
native(0xc0a)
assert len(scope['clipboard_registrations']) == transfers and formatted(0) == '5'
fault = None
scope['files'][0x77] = bytearray(saved)
scope['positions'][0x77] = 0
_, failed = native(0x124, {BP: 0x77, CX: 0x88, DX: 0x22})
assert not failed and formatted(0) == '5'

seen = struct.unpack('<H', uc.mem_read(scope['native_global']('DFSeen'), 2))[0]
cleared = struct.unpack('<H', uc.mem_read(scope['native_global']('DFCount'), 2))[0]
assert seen == 1 and cleared > 20 and scope['C_entry_checks'] > 100
native(0xa03)
assert not scope['allocations']
report = {
    'native_geode_sha256': hashlib.sha256(scope['blob']).hexdigest(),
    'c_mz_sha256': scope['manifest']['mz_sha256'],
    'instructions': scope['count'],
    'native_kernel_DF_poison_events': scope['kernel_df_poison_events'],
    'native_DFSeen': seen, 'native_DFCount': cleared,
    'actual_C_entries_checked_forward': scope['C_entry_checks'],
    'kernel_calls_are_mocks': True, 'actual_native_bridge_executed': True,
    'checks': [
        'Native graphics/file/heap/VM returns may set DF while retaining API results and carry',
        'Every observed exported C entry sees forward direction',
        'Native Copy creates graphics and native Save/Read preserve cell data',
        'Native filename extension scan stays forward after an object-message return',
        'Read and Write carry errors remain failures after ABI direction repair',
        'Allocation carry failure aborts Copy without registering a partial transfer',
        'Native helper records observed DF and all application heap blocks are released',
    ],
}
(HERE / 'native-direction-validation.json').write_text(json.dumps(report, indent=2) + '\n')
print(json.dumps(report, indent=2))
