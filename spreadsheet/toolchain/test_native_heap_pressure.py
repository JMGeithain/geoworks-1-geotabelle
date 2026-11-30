#!/usr/bin/env python3
"""Execute compact Copy and graceful Undo/Copy failure with a bounded native heap."""
from pathlib import Path
import hashlib
import json
import struct

HERE = Path(__file__).resolve().parent
path = HERE / 'test_native_bridge.py'
scope = {'__file__': str(path), '__name__': 'native_heap_pressure_harness'}
exec(compile(path.read_text().split('\nmethod(0xa01)\n', 1)[0], str(path), 'exec'), scope)
method, ccall, formatted = (scope[name] for name in ('method', 'ccall', 'formatted'))
uc = scope['uc']
CX, DX = (scope['UC_X86_REG_' + name] for name in ('CX', 'DX'))

method(0xa01)
method(0x123, {CX: 0x88, DX: 0x22})
state_bytes = sum(size for handle, size in scope['allocations'].values())
scope['HEAP_BYTE_BUDGET'] = state_bytes + 1024
uc.mem_write(0x69000, b'123\0')
assert ccall('sheet_set', scope['state_pointer']() + struct.pack('<4H', 0, 0, 0, 0x6900)) == 0
ccall('sheet_recalc', scope['state_pointer']())
requests = len(scope['allocation_requests'])
method(0xc0a)
copy_requests = scope['allocation_requests'][requests:]
assert len(copy_requests) == 1 and copy_requests[0]['bytes'] < 1024, copy_requests
assert copy_requests[0]['flags'] == 0x4050
assert len(scope['clipboard_registrations']) == 1 and formatted(0) == '123'
clipboard_bytes = sum(size for handle, size in scope['allocations'].values()) - state_bytes
assert clipboard_bytes == copy_requests[0]['bytes']

before = scope['allocation_failures']
assert ccall('app_snapshot', scope['state_pointer']()) != 0
assert scope['allocation_failures'] == before + 1
assert formatted(0) == '123' and len(scope['allocations']) == 2
# A failed replacement Copy retains the existing small internal clipboard.
scope['HEAP_BYTE_BUDGET'] = state_bytes + clipboard_bytes
method(0xc0a)
assert scope['allocation_failures'] == before + 2
assert len(scope['clipboard_registrations']) == 1 and formatted(0) == '123'
scope['HEAP_BYTE_BUDGET'] = None
method(0x123, {CX: 0x88, DX: 0x22})
assert formatted(0) == ''
method(0xc0c)
assert formatted(0) == '123'
method(0xa03)
assert not scope['allocations']
report = {
    'native_geode_sha256': hashlib.sha256(scope['blob']).hexdigest(),
    'c_mz_sha256': scope['manifest']['mz_sha256'],
    'instructions': scope['count'], 'app_state_bytes': state_bytes,
    'A1_clipboard_bytes': clipboard_bytes,
    'additional_ordinary_heap_budget': 1024,
    'allocation_failures_exercised': scope['allocation_failures'],
    'initial_required_state_flags': scope['allocation_requests'][0]['flags'],
    'fallible_clipboard_flags': copy_requests[0]['flags'],
    'actual_native_bridge_executed': True, 'kernel_calls_are_mocks': True,
    'checks': [
        'Copy A1 allocates under 1KB and publishes native graphics',
        'Locked callback allocations permit carry failure instead of NO_ERR',
        'Full Undo snapshot rejects insufficient memory without changing the sheet',
        'Failed replacement Copy retains previous clipboard and publishes no partial item',
        'Previous clipboard survives New and pastes after memory pressure is relieved',
        'Native Close releases all ordinary application heap blocks',
    ],
}
(HERE / 'native-heap-pressure-validation.json').write_text(json.dumps(report, indent=2) + '\n')
print(json.dumps(report, indent=2))
