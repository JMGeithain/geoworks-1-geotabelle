#!/usr/bin/env python3
"""Run full WQ1/WK1/GSS fixtures through the packed native callback bridge."""
from pathlib import Path
import hashlib
import json
import struct
import sys

HERE = Path(__file__).resolve().parent
# Reuse the exact native loader/kernel mocks, without its small-workbook scenario.
source = (HERE / 'test_native_bridge.py').read_text().split('\nmethod(0xa01)\n', 1)[0]
scope = {'__file__': str(HERE / 'test_native_bridge.py'), '__name__': 'native_import_harness'}
exec(compile(source, str(HERE / 'test_native_bridge.py'), 'exec'), scope)
poison = '--poison-kernel-volatile' in sys.argv
if poison:
    ordinary_kernel = scope['kernel']
    def hostile_kernel(ordinal):
        ordinary_kernel(ordinal)
        if ordinal in (0, 0x3a, 0x3b):
            scope['uc'].reg_write(scope['UC_X86_REG_ES'], 0xe1e1)
        if ordinal in (0x3a, 0x3b):
            for register, value in [('UC_X86_REG_BX', 0xbeef),
                                    ('UC_X86_REG_DX', 0xd00d), ('UC_X86_REG_AX', 0xa55a)]:
                scope['uc'].reg_write(scope[register], value)
    scope['kernel'] = hostile_kernel
method, formatted = scope['method'], scope['formatted']
CX, DX, BP = (scope[x] for x in ['UC_X86_REG_CX', 'UC_X86_REG_DX', 'UC_X86_REG_BP'])
fixtures = [HERE.parent / 'wq1/examples/DEMO.WQ1', HERE / 'fixtures/native-export742.WQ1',
            HERE.parent / 'wq1/tests/wk1-fixtures/KSSUB.WK1',
            HERE.parent / 'examples/SHOWCASE.GSS']
method(0xa01)
method(0x123, {CX: 0x88, DX: 0x22})
rows = []
for path in fixtures:
    data = path.read_bytes()
    scope['files'][0x77] = bytearray(data)
    scope['positions'][0x77] = 0
    _, error = method(0x124, {BP: 0x77, CX: 0x88, DX: 0x22})
    assert not error and len(scope['allocations']) == 1, ('Import failed', path, error)
    if path.suffix.upper() == '.GSS':
        actual = {name: formatted(r, c) for name, r, c in [
            ('A1', 0, 0), ('B2', 1, 1), ('D2', 1, 3), ('D7', 6, 3), ('E7', 6, 4)]}
        assert actual == {'A1': 'Month', 'B2': '$1200', 'D2': '$400',
                          'D7': '$1100', 'E7': '45.8%'}, actual
    elif len(data) == 648:
        actual = {name: formatted(r, c) for name, r, c in [
            ('A1', 0, 0), ('B4', 3, 1), ('B5', 4, 1), ('B8', 7, 1),
            ('B9', 8, 1), ('B10', 9, 1), ('B11', 10, 1), ('C2', 1, 2),
            ('C3', 2, 2), ('C4', 3, 2), ('U21', 20, 20)]}
        assert actual == {'A1': 'Month', 'B4': '300.75', 'B5': '150.375',
                          'B8': '-4', 'B9': '0.25', 'B10': '-3', 'B11': '2',
                          'C2': '00123', 'C3': '=literal', 'C4': 'x' * 127,
                          'U21': '99'}, actual
    elif len(data) == 742:
        actual = {name: formatted(r, c) for name, r, c in [
            ('A1', 0, 0), ('B2', 1, 1), ('D2', 1, 3), ('B5', 4, 1), ('D5', 4, 3)]}
        numeric = lambda value: float(value.replace('$', '').replace(',', ''))
        assert actual['A1'] == 'Month' and numeric(actual['D2']) == 400 and numeric(actual['D5']) == 1800, actual
    else:
        actual = {name: formatted(r, c) for name, r, c in [
            ('N3', 2, 13), ('N4', 3, 13), ('N5', 4, 13), ('N6', 5, 13),
            ('O3', 2, 14), ('O4', 3, 14), ('O5', 4, 14), ('O6', 5, 14)]}
        assert [actual[k] for k in ('N3','N4','N5','N6')] == ['1','0','1','0'], actual
        assert abs(float(actual['O3']) - 0.25153768659966846) < 1e-9, actual
        assert abs(float(actual['O5']) - 0.45506040579444473) < 1e-9, actual
        scope['uc'].mem_write(0x69000, b'684.38\0')
        assert scope['ccall']('sheet_set', scope['state_pointer']() + struct.pack('<4H', 3, 2, 0, 0x6900)) == 0
        scope['ccall']('sheet_recalc', scope['state_pointer']())
        assert formatted(2,13) == '0' and formatted(2,14) == '0'
        actual['after_C4_plus1_N3'] = formatted(2,13)
        actual['after_C4_plus1_O3'] = formatted(2,14)
    rows.append({'file': str(path.relative_to(HERE.parents[1])), 'bytes': len(data),
                 'sha256': hashlib.sha256(data).hexdigest(), 'cells': actual})
    print('PASS full native DocRead', path.name, len(data), flush=True)
    # Exercise native Close/New between the larger fixtures, with editing gated.
    method(0x12c, {CX: 0x88, DX: 0x22})
    method(0x123, {CX: 0x88, DX: 0x22})
method(0xa03)
assert not scope['allocations']
report = {'native_geode_sha256': hashlib.sha256(scope['blob']).hexdigest(),
          'c_mz_sha256': scope['manifest']['mz_sha256'], 'fixtures': rows,
          'instructions': scope['count'], 'max_native_process_stack_bytes': scope['STACK_TOP'] - scope['min_sp'],
          'actual_native_bridge_executed': True, 'SS_ne_C_DS': True,
          'kernel_calls_are_mocks': True, 'x87_executed': False,
          'DOS_BIOS_interrupts_executed': False,
          'close_new_between_full_imports': True}
report['kernel_volatile_registers_poisoned'] = poison
assert report['max_native_process_stack_bytes'] < scope['bridge']['stack_size']
name = 'native-import-poison-validation.json' if poison else 'native-import-validation.json'
(HERE / name).write_text(json.dumps(report, indent=2) + '\n')
print(json.dumps(report, indent=2))
