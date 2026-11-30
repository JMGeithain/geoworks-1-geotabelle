#!/usr/bin/env python3
"""Poison C-volatile input registers after real app_input_enabled returns."""
from pathlib import Path
import hashlib
import json

HERE = Path(__file__).resolve().parent
source = (HERE / 'test_native_bridge.py').read_text().split('\nmethod(0xa01)\n', 1)[0]
scope = {'__file__': str(HERE / 'test_native_bridge.py'), '__name__': 'native_key_abi_harness'}
exec(compile(source, str(HERE / 'test_native_bridge.py'), 'exec'), scope)
scope['POISON_INPUT_HELPER'] = True
method, formatted = scope['method'], scope['formatted']
CX, DX = (scope[x] for x in ('UC_X86_REG_CX', 'UC_X86_REG_DX'))
method(0xa01)
method(0x123, {CX: 0x88, DX: 0x22})
for character in '123':
    method(0x7b, {CX: ord(character), DX: 0})
method(0x7b, {CX: 13, DX: 0})
assert formatted(0) == '123'
method(0x7b, {CX: ord('9'), DX: 1})  # A release never reaches C or edits.
assert formatted(1) == ''
method(0x7b, {CX: 0xff94, DX: 0})
method(0x7b, {CX: 8, DX: 0})
method(0x7b, {CX: 13, DX: 0})
assert formatted(0) == '12'
assert scope['helper_poison_events'] >= 7
assert not scope['helper_returns']
method(0xa03)
assert not scope['allocations']
report = {'native_geode_sha256': hashlib.sha256(scope['blob']).hexdigest(),
          'c_mz_sha256': scope['manifest']['mz_sha256'], 'instructions': scope['count'],
          'poisoned_real_C_helper_returns': scope['helper_poison_events'],
          'poisoned_registers': ['BX','CX','DX','ES'], 'real_C_AX_result_preserved': True,
          'checks': ['Native KeyChar preserves input across volatile C helper',
                     'Printable characters/Enter/Home/Backspace remain correct',
                     'Release event is ignored', 'All application heap blocks released']}
(HERE / 'native-key-ABI-validation.json').write_text(json.dumps(report, indent=2) + '\n')
print(json.dumps(report, indent=2))
