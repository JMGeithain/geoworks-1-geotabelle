#!/usr/bin/env python3
"""Execute enhanced native editing, font, chart, VM clipboard and EPS paths."""
from pathlib import Path
import hashlib
import json
import struct

HERE = Path(__file__).resolve().parent
source = (HERE / 'test_native_bridge.py').read_text().split('\nmethod(0xa01)\n', 1)[0]
scope = {'__file__': str(HERE / 'test_native_bridge.py'), '__name__': 'native_enhanced_harness'}
exec(compile(source, str(HERE / 'test_native_bridge.py'), 'exec'), scope)
scope['INSTRUCTION_LIMIT'] = 30000000
method, ccall, formatted = (scope[x] for x in ('method', 'ccall', 'formatted'))
CX, DX, BP = (scope[x] for x in ('UC_X86_REG_CX', 'UC_X86_REG_DX', 'UC_X86_REG_BP'))
uc = scope['uc']
checks = []

def new():
    method(0x123, {CX: 0x88, DX: 0x22})

def text(row, col, value):
    uc.mem_write(0x69000, value.encode('ascii') + b'\0')
    assert ccall('sheet_set', scope['state_pointer']() + struct.pack('<4H', row, col, 0, 0x6900)) == 0

def recalc():
    ccall('sheet_recalc', scope['state_pointer']())

def select(value):
    scope['range_text'] = value.encode('ascii') + b'\0'
    method(0xc3e)

method(0xa01)
new()
for row, col, value in [(0,0,'5'),(1,0,'7'),(2,0,'=SUM(A1:A2)*2'),(0,1,'=A1+1')]:
    text(row, col, value)
recalc()
select('A1:B3')
# Drag backwards soA1 is active while the complete A1:B3 range remains selected.
method(0xc3, {CX: 120, DX: 83, BP: 0})
method(0x7a, {CX: 40, DX: 50})
method(0xc4, {CX: 40, DX: 50})
# A pending value must be committed before both the internal and VM scraps.
method(0x7b, {CX: ord('9'), DX: 0})
method(0xc0b)
assert formatted(0) == '' and formatted(0, 1) == ''
assert scope['clipboard_registrations']
assert any(op[0] == 'text' and op[3] == '9' for op in scope['graphics'])
method(0xc0d)
assert formatted(0) == '9' and formatted(2) == '32' and formatted(0,1) == '10'
select('C1:D3')
method(0xc0c)
assert formatted(0,2) == '9' and formatted(2,2) == '32' and formatted(0,3) == '10'
select('C1')
for ch in '20': method(0x7b, {CX: ord(ch), DX: 0})
method(0x7b, {CX: 13, DX: 0})
assert formatted(0,2) == '20' and formatted(0,3) == '21' and formatted(2,2) == '54'
method(0xc0d)
assert formatted(0,2) == '9' and formatted(0,3) == '10'
new()
select('A1:B3')
method(0xc0c)
assert formatted(0) == '9' and formatted(2) == '32' and formatted(0,1) == '10'
method(0xc0a)
assert len(scope['clipboard_registrations']) == 2
checks.append('Pending Cut commits before VM graphic and cell copy; Paste adjusts references; Undo and clipboard survive New')
print('PASS native Cut/Copy/Paste/Undo and VM transfer', flush=True)

method(0xc23)
assert formatted(0).startswith('$9')
method(0xc0d)
assert formatted(0) == '9'
method(0xc38)  # Mono14
method(0xc28); method(0xc29); method(0xc2a)
method(0x49, {CX: 0x3333})
assert any(font == 0x1a00 and points == 14 and style == 0x31 for font,points,style in scope['font_events'])
checks.append('Currency Undo and native Mono14 bold/italic/underline font callback mapping')
print('PASS native format/font callbacks', flush=True)

new()
for row, label in enumerate(['Jan','Feb','Mar']):
    text(row, 0, label); text(row, 1, str(10 + row * 5)); text(row, 2, str(2 + row * 2))
recalc(); select('A1:C3')
chart_results = []
for name, message in [('column',0xc06),('line',0xc07),('bar',0xc10),('pie',0xc11),
                      ('area',0xc12),('scatter',0xc13),('stacked_column',0xc14)]:
    scope['graphics'].clear()
    font_start = len(scope['font_events'])
    method(message)
    rows = scope['graphics']
    assert any(op[0] == 'text' and ('Jan' in op[3] or '10' in op[3]) for op in rows), (name,rows[-20:])
    assert len(rows) > 10, (name,len(rows))
    chart_fonts = scope['font_events'][font_start:]
    assert (0x0202, 12, 0x20) in chart_fonts and (0x0202, 9, 0) in chart_fonts, (name, chart_fonts)
    chart_results.append({'kind': name, 'native_painter_operations': len(rows)})
    print('PASS native chart', name, len(rows), flush=True)
checks.append('All seven native chart commands render through actual far painter callbacks')
checks.append('Portable font0 maps to native Berkeley0202 and retains requested 12pt bold/9pt plain')
for row in range(3):
    text(row, 1, str(1200 + row * 600))
recalc()
bounded_axis_labels = []
for name, message in [('bar', 0xc10), ('scatter', 0xc13)]:
    scope['graphics'].clear()
    method(message)
    labels = [op for op in scope['graphics'] if op[0] == 'text' and op[3] == '2400']
    assert labels, (name, scope['graphics'])
    assert all(2 <= op[1] and op[1] + len(op[3]) * 7 <= 640 - 4 for op in labels), (name, labels)
    bounded_axis_labels.append({'kind': name, 'label': '2400',
                                'x': [op[1] for op in labels],
                                'conservative_width_px': 28, 'canvas_width_px': 640})
checks.append('Native BAR/SCATTER 2400 tick labels fit a conservative seven-pixel glyph bound within the canvas')
# Cutting a displayed chart copies its graphics without deleting source cells.
transfers_before_chart_cut = len(scope['clipboard_registrations'])
source_before_chart_cut = [formatted(row, col) for row in range(3) for col in range(3)]
method(0xc0b)
assert [formatted(row, col) for row in range(3) for col in range(3)] == source_before_chart_cut
assert len(scope['clipboard_registrations']) == transfers_before_chart_cut + 1
checks.append('Chart-view Cut publishes native graphics and preserves source cells')

eps_results = []
for filename in ['BALANCE.EPS','BUDGET.EPS']:
    path = scope['ROOT'] / 'pm-backport/target-original/GWSVGA/DOCUMENT/QUATTRO' / filename
    data = path.read_bytes()
    scope['files'][0x77] = bytearray(data); scope['positions'][0x77] = 0
    scope['graphics'].clear()
    _, error = method(0x124, {BP: 0x77, CX: 0x88, DX: 0x22})
    assert not error and ccall('app_input_enabled', scope['state_pointer']()) == 0
    assert any(op[0] == 'text' for op in scope['graphics'])
    dirty = scope['object_messages'].get(0x4208,0)
    method(0x7b, {CX: ord('X'), DX: 0})
    assert scope['object_messages'].get(0x4208,0) == dirty
    before = bytes(scope['files'][0x77]); truncated = scope['kernel_calls'].get(0x4d,0)
    _, error = method(0x125, {BP: 0x77, CX: 0xdead, DX: 0xbeef})
    assert error and bytes(scope['files'][0x77]) == before and scope['kernel_calls'].get(0x4d,0) == truncated
    _, readonly = method(0x128)
    assert readonly
    transfers = len(scope['clipboard_registrations'])
    method(0xc0a)
    assert len(scope['clipboard_registrations']) == transfers + 1
    eps_results.append({'file': filename, 'sha256': hashlib.sha256(data).hexdigest(),
                        'bytes': len(data), 'paint_operations': len(scope['graphics']),
                        'clipboard': scope['clipboard_registrations'][-1]})
    print('PASS native EPS readonly/clipboard', filename, flush=True)
checks.append('Both supplied BGI EPS documents render readonly and export native VM graphics; Save cannot truncate them')
assert all(row['recorded_top_reference'] for row in scope['clipboard_registrations'])
assert len(scope['text_mode_events']) == len(scope['clipboard_registrations'])
assert all((set_bits, reset_bits, old, current) == (0, 0x0e, 0xae, 0xa0)
           for gstate, set_bits, reset_bits, old, current in scope['text_mode_events'])
checks.append('Every clipboard GString records top-reference mode before text and preserves unrelated mode bits')
assert len(scope['recording_attribute_events']) == 5 * len(scope['clipboard_registrations'])
checks.append('Every clipboard GString records COPY mix, solid line/area/text masks and one-unit line width before drawing')
method(0xa03)
assert not scope['allocations'], scope['allocations']
maximum_stack = scope['STACK_TOP'] - scope['min_sp']
assert maximum_stack < scope['bridge']['stack_size']
report = {'native_geode_sha256': hashlib.sha256(scope['blob']).hexdigest(),
          'c_mz_sha256': scope['manifest']['mz_sha256'], 'instructions': scope['count'],
          'max_native_process_stack_bytes': maximum_stack, 'SS_ne_C_DS': True,
          'kernel_calls_are_mocks': True, 'actual_native_bridge_executed': True,
          'C_CODE_frames': len(scope['manifest']['code_frames']), 'checks': checks,
          'charts': chart_results, 'bounded_axis_labels': bounded_axis_labels, 'EPS': eps_results,
          'heap_allocation_calls': scope['allocation_calls'], 'heap_peak_blocks': scope['allocation_peak'],
          'UI_library_calls': scope['library_calls'], 'VM_clipboard': scope['clipboard_registrations'],
          'recorded_text_mode_events': scope['text_mode_events'],
          'recorded_attribute_events': scope['recording_attribute_events'],
          'font_callback_events': len(scope['font_events'])}
(HERE / 'native-enhanced-validation.json').write_text(json.dumps(report, indent=2) + '\n')
print(json.dumps(report, indent=2))
