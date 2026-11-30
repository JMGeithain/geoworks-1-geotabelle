#!/usr/bin/env python3
"""Check raw callback ownership and demonstrate stale CS under a moved R2 control."""
from pathlib import Path
import hashlib
import json
import struct

HERE = Path(__file__).resolve().parent
path = HERE / 'test_native_bridge.py'
source = path.read_text().split('\nmethod(0xa01)\n', 1)[0]


def harness():
    scope = {'__file__': str(path), '__name__': 'native_callback_lifetime_harness'}
    exec(compile(source, str(path), 'exec'), scope)
    scope['method'](0xa01)
    scope['method'](0x123, {scope['UC_X86_REG_CX']: 0x88, scope['UC_X86_REG_DX']: 0x22})
    return scope


def callbacks(scope):
    result = {}
    for record, names in [('Host', ['invalidate', 'changed', 'allocate', 'release']),
                          ('Painter', ['line', 'fill', 'text', 'font'])]:
        base = scope['native_global'](record)
        for index, name in enumerate(names):
            result[record + '.' + name] = struct.unpack('<HH', scope['uc'].mem_read(base + 4 + index * 4, 4))
    return result


class StaleCallback(Exception):
    pass


# Negative control: deliberately remove the fixed-resource lifetime guarantee.
# This models a compactor moving the bridge after OpenApp cached physical CS;
# it does not claim to execute the real GEOS heap manager.
control = harness()
old_segment = control['segments'][2]
old_base = old_segment * 16
row = next(row for row in control['native']['resources'] if row['resource'] == 2)
new_segment = 0x9000
control['uc'].mem_write(new_segment * 16, bytes(control['uc'].mem_read(old_base, row['size'])))
control['uc'].mem_write(old_base, b'\xcc' * row['size'])
control['segments'][2] = new_segment
control['reserved'].append((new_segment * 16, new_segment * 16 + row['size']))
stale_address = None


def trap_stale(machine, address, size, unused):
    global stale_address
    stale_address = address
    raise StaleCallback('Cached callback still targets the old physical CS')


control['uc'].hook_add(control['UC_HOOK_CODE'], trap_stale, begin=old_base, end=old_base + row['size'] - 1)
try:
    control['method'](0xc0a)
except StaleCallback:
    pass
else:
    raise AssertionError('Forced movable-bridge control did not expose a stale callback')
assert stale_address == old_base + callbacks(control)['Host.allocate'][0]

scope = harness()
original = callbacks(scope)
for name, (offset, segment) in original.items():
    assert segment == scope['segments'][2] and 0 <= offset < row['size'], name
    assert 2 in scope['FIXED_RESOURCES'], name + ' owner is not fixed'
state = scope['state_pointer']()
scope['uc'].mem_write(0x69000, b'123\0')
assert scope['ccall']('sheet_set', state + struct.pack('<4H', 0, 0, 0, 0x6900)) == 0
scope['ccall']('sheet_recalc', state)
# Heap churn calls the actual stored AllocateCB/ReleaseCB repeatedly. A
# flag-respecting compactor must leave R2/R11/R12/R14 fixed throughout.
for unused in range(4):
    assert scope['ccall']('app_snapshot', state) == 0
    scope['ccall']('app_release_undo', state)
assert callbacks(scope) == original
scope['method'](0xc0a)
assert len(scope['clipboard_registrations']) == 1 and scope['formatted'](0) == '123'
_, failed = scope['method'](0x125, {scope['UC_X86_REG_BP']: 0x77,
                                    scope['UC_X86_REG_CX']: 0xdead, scope['UC_X86_REG_DX']: 0xbeef})
assert not failed
scope['method'](0x123, {scope['UC_X86_REG_CX']: 0x88, scope['UC_X86_REG_DX']: 0x22})
_, failed = scope['method'](0x124, {scope['UC_X86_REG_BP']: 0x77,
                                    scope['UC_X86_REG_CX']: 0x88, scope['UC_X86_REG_DX']: 0x22})
assert not failed and scope['formatted'](0) == '123'
scope['method'](0xa03)
assert not scope['allocations']
report = {
    'native_geode_sha256': hashlib.sha256(scope['blob']).hexdigest(),
    'c_mz_sha256': scope['manifest']['mz_sha256'],
    'instructions': scope['count'], 'published_callbacks': original,
    'callback_owner_resource': 2, 'callback_owner_flags': row['flags'],
    'fixed_C_resource_ids': sorted(resource['resource'] for resource in scope['manifest']['resources']),
    'negative_control_forced_R2_relocation': True,
    'negative_control_stale_allocate_callback_detected': True,
    'negative_control_old_segment': old_segment, 'negative_control_new_segment': new_segment,
    'kernel_calls_are_mocks': True, 'real_kernel_compaction_executed': False,
    'checks': [
        'All published raw Host/Painter CS pointers belong to fixed bridge R2',
        'C code/data segment targets are fixed native resources',
        'Forced movable-R2 negative control reaches stale AllocateCB after bridge relocation',
        'Stored callbacks remain usable through heap churn, Copy and native Save/Read',
        'Native Close releases all ordinary heap blocks',
    ],
}
(HERE / 'native-callback-lifetime-validation.json').write_text(json.dumps(report, indent=2) + '\n')
print(json.dumps(report, indent=2))
