#!/usr/bin/env python3
"""Execute the packed native bridge and C resources against bounded kernel mocks.

This checks actual 16-bit bridge instructions and its far C ABI; graphics/file
calls are recorded mocks, so it is independent of the real DOSBox UI tests.
"""
from pathlib import Path
import hashlib
import importlib.util
import json
import struct
from unicorn import Uc, UC_ARCH_X86, UC_MODE_16, UC_HOOK_CODE
from unicorn.x86_const import *

HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[1]
spec = importlib.util.spec_from_file_location('native_geodes', ROOT / 'pm-backport/native-binary/inspect_geodes.py')
geodes = importlib.util.module_from_spec(spec)
spec.loader.exec_module(geodes)
path = ROOT / 'spreadsheet/native/GEOSHEET.GEO'
blob = path.read_bytes()
native = geodes.inspect(path)
bridge = json.loads(path.with_suffix('.json').read_text())
manifest = json.loads((HERE / 'app-resources/c-resources.json').read_text())
assert bridge['c_source_mz_sha256'] == manifest['mz_sha256'], 'Rebuild native bridge for current C core'
FIXED_RESOURCES = {row['resource'] for row in native['resources'] if int(row['flags'], 16) & 0x80}
assert 2 in FIXED_RESOURCES, 'R2 publishes raw CS callbacks and must be FIXED for their lifetime'
assert all(row['resource'] in FIXED_RESOURCES for row in manifest['resources']), \
    'Raw C code/data segment pointers require fixed native resources'
segments = {1: 0x3000, 2: 0x1000, 11: 0x2000, 12: 0x4000}
for index, resource in enumerate(r for r in manifest['resources'] if r['resource'] not in segments):
    segments[resource['resource']] = 0x7000 + index * 0x1000
    assert segments[resource['resource']] < 0xd000
NATIVE_GLOBALS = bridge['native_globals']
STACK_TOP = bridge['data_size'] + bridge['stack_size'] - 16
SENTINEL = 0xf0000
KERNEL_STUB = 0xe0000
UI_STUB = 0xd0000
INSTRUCTION_LIMIT = 8000000
POISON_INPUT_HELPER = False
POISON_KERNEL_DF = False
kernel_df_poison_events = 0
C_entry_checks = 0
INPUT_RETURN_STUB = 0xcf000
helper_returns = []
helper_poison_events = 0
C_ENTRY_ADDRESSES = {segments[symbol['resource']] * 16 + symbol['offset']
                     for name, symbol in manifest['symbols'].items()
                     if symbol['resource'] != 12 and name.startswith(
                         ('_app_', '_sheet_', '_chart_', '_eps_', '_wq1_', '_native_sheet_'))}
uc = Uc(UC_ARCH_X86, UC_MODE_16)
uc.mem_map(0, 0x100000)
reserved = [(segments[1] * 16, segments[1] * 16 + bridge['data_size'] + bridge['stack_size']),
            (INPUT_RETURN_STUB, INPUT_RETURN_STUB + 16),
            (0x68000, 0x6b000), (UI_STUB, 0x100000)]
for row in native['resources']:
    resource = row['resource']
    if resource not in segments:
        continue
    payload = bytearray(blob[row['file_offset']:row['file_offset'] + row['size']])
    relocations = blob[row['relocation_offset']:row['relocation_offset'] + row['relocation_bytes']]
    for info, extra, offset in struct.iter_unpack('<BBH', relocations):
        if info == 0x22:
            target = struct.unpack_from('<H', payload, offset)[0]
            struct.pack_into('<H', payload, offset, segments[target])
        elif info == 0:
            ordinal = struct.unpack_from('<H', payload, offset)[0]
            assert ordinal < 0x400, ('Malformed kernel-call relocation', resource, offset, ordinal)
            struct.pack_into('<HH', payload, offset, ordinal * 8, KERNEL_STUB // 16)
        elif info == 0x14:
            assert extra == 0, 'Only the exact native UI import is mocked'
            ordinal = struct.unpack_from('<H', payload, offset)[0]
            struct.pack_into('<HH', payload, offset, ordinal * 8, UI_STUB // 16)
        elif resource != 1:
            raise AssertionError(('Unexpected relocation', resource, info, offset))
    uc.mem_write(segments[resource] * 16, bytes(payload))
    reserved.append((segments[resource] * 16, segments[resource] * 16 + len(payload)))
uc.mem_write(KERNEL_STUB, b'\xcb' * 0x2000)
uc.mem_write(UI_STUB, b'\xcb' * 0x2000)
uc.mem_write(SENTINEL, b'\xf4')
uc.mem_write(INPUT_RETURN_STUB, b'\xcb')
methods = dict(bridge['process_class']['methods'])
count = 0
min_sp = STACK_TOP
allocations = {}
allocation_calls = 0
allocation_peak = 0
allocation_requests = []
allocation_failures = 0
HEAP_BYTE_BUDGET = None
vm_blocks = {}
vm_file = 0x5555
gstrings = {}
clipboard_registrations = []
files = {0x77: bytearray()}
positions = {0x77: 0}
graphics = []
created_windows = []
area_color = text_color = line_color = 0
font_id, font_points, font_style = 0x1000, 10, 0
font_events = []
text_mode_events = []
recording_attribute_events = []
kernel_calls = {}
library_calls = {}
object_messages = {}
document_name = b'Sheet.GSS\0'
range_text = b'A1:A3\0'


def reg(register):
    return uc.reg_read(register)


def carry(value):
    flags = reg(UC_X86_REG_EFLAGS)
    uc.reg_write(UC_X86_REG_EFLAGS, flags | 1 if value else flags & ~1)


def native_global(name):
    return segments[1] * 16 + NATIVE_GLOBALS[name]


def state_pointer():
    segment = struct.unpack('<H', uc.mem_read(native_global('StateSeg'), 2))[0]
    assert segment in allocations
    return struct.pack('<HH', 0, segment)


def claim_memory(size, preferred=None):
    assert 0 < size < 60000
    occupied = reserved + [(s * 16, s * 16 + length) for s, (handle, length) in allocations.items()]
    occupied += [(b['segment'] * 16, b['segment'] * 16 + b['size']) for b in vm_blocks.values() if b.get('segment')]
    candidate = preferred if preferred is not None else 0x45000
    for start, end in sorted(occupied):
        if candidate + size <= start:
            break
        if candidate < end:
            candidate = (end + 255) & ~255
    assert candidate + size < UI_STUB, ('Mock heap exhausted', size, allocations)
    uc.mem_write(candidate, bytes(size))
    return candidate // 16


def kernel(ordinal):
    global area_color, text_color, line_color, font_id, font_points, font_style
    global allocation_calls, allocation_peak, allocation_failures, kernel_df_poison_events
    kernel_calls[ordinal] = kernel_calls.get(ordinal, 0) + 1
    ax, bx, cx, dx = (reg(r) for r in (UC_X86_REG_AX, UC_X86_REG_BX, UC_X86_REG_CX, UC_X86_REG_DX))
    if ordinal == 0:
        allocation_requests.append({'bytes': ax, 'flags': cx})
        if HEAP_BYTE_BUDGET is not None and sum(size for handle, size in allocations.values()) + ax > HEAP_BYTE_BUDGET:
            assert not cx & 0x2000, 'A NO_ERR allocation cannot model graceful memory exhaustion'
            allocation_failures += 1
            carry(True)
        else:
            segment = claim_memory(ax, 0x50000 if allocation_calls == 0 else None)
            allocations[segment] = (segment >> 4, ax)
            allocation_calls += 1
            allocation_peak = max(allocation_peak, len(allocations))
            uc.reg_write(UC_X86_REG_AX, segment)
            uc.reg_write(UC_X86_REG_BX, segment >> 4)
            carry(False)
    elif ordinal == 2:
        matches = [s for s, (handle, size) in allocations.items() if handle == bx]
        assert len(matches) == 1, ('Invalid free', bx)
        segment = matches[0]
        uc.mem_write(segment * 16, b'\xdd' * allocations[segment][1])
        del allocations[segment]
    elif ordinal == 149:
        uc.reg_write(UC_X86_REG_BX, 0x1111)
    elif ordinal == 150:
        # Native GeodeGetResourceHandle preserves the message in AX.
        uc.reg_write(UC_X86_REG_BX, 0x1000 + bx)
    elif ordinal == 211:
        created_windows.append(reg(UC_X86_REG_DI))
        uc.reg_write(UC_X86_REG_DI, 0x2222)
    elif ordinal == 440:
        for r, value in [(UC_X86_REG_AX, 0), (UC_X86_REG_BX, 0), (UC_X86_REG_CX, 639), (UC_X86_REG_DX, 399)]:
            uc.reg_write(r, value)
    elif ordinal == 355:
        area_color = ax
    elif ordinal == 0x167:
        text_color = ax
    elif ordinal == 0x15a:
        line_color = ax
    elif ordinal == 0x16e:
        font_id, font_points = cx, dx
        font_events.append((font_id, font_points, font_style))
    elif ordinal == 0x16a:
        font_style = ((font_style & ~(ax >> 8)) | (ax & 255)) & 255
        font_events.append((font_id, font_points, font_style))
    elif ordinal == 363:
        item = gstrings[reg(UC_X86_REG_DI)]
        assert not item['ended']
        # Begin with non-top vertical reference and unrelated mode bits.
        # The recording must explicitly clear only the native 0x0e field.
        previous = item['text_mode']
        item['text_mode'] = ((previous & ~(ax >> 8)) | (ax & 255)) & 255
        text_mode_events.append((reg(UC_X86_REG_DI), ax & 255, ax >> 8,
                                 previous, item['text_mode']))
        graphics.append(('text_mode', ax & 255, ax >> 8, item['text_mode']))
    elif ordinal in (343, 347, 349, 356, 360):
        item = gstrings[reg(UC_X86_REG_DI)]
        assert not item['ended']
        attribute = {343: 'mix_mode', 347: 'line_mask', 349: 'line_width',
                     356: 'area_mask', 360: 'text_mask'}[ordinal]
        value = ax if ordinal == 349 else ax & 255
        item[attribute] = value
        recording_attribute_events.append((reg(UC_X86_REG_DI), attribute, value))
        graphics.append((attribute, value))
    elif ordinal in (336, 0x13a):
        item = gstrings.get(reg(UC_X86_REG_DI))
        if item is not None:
            assert item['mix_mode'] == 1, 'Recorded drawing must establish native COPY mix mode'
            mask = 'area_mask' if ordinal == 336 else 'line_mask'
            assert item[mask] == 0x19, 'Recorded fills/lines must establish their solid masks'
            if ordinal == 0x13a:
                assert item['line_width'] == 1, 'Recorded lines must establish their one-unit width'
        graphics.append(('fill' if ordinal == 336 else 'line', ax, bx, cx, dx, area_color if ordinal == 336 else line_color))
    elif ordinal == 0x14a:
        item = gstrings.get(reg(UC_X86_REG_DI))
        if item is not None:
            assert not item['text_mode'] & 0x0e, 'Recorded text must use its own top reference'
            assert item['mix_mode'] == 1 and item['text_mask'] == 0x19, \
                'Recorded text must establish COPY mix mode and its solid mask'
        pointer = reg(UC_X86_REG_DS) * 16 + reg(UC_X86_REG_SI)
        graphics.append(('text', ax, bx, bytes(uc.mem_read(pointer, cx)).decode('latin1'), text_color))
    elif ordinal in (0x3a, 0x3b):
        assert bx in files
        pointer = reg(UC_X86_REG_DS) * 16 + dx
        position = positions[bx]
        if ordinal == 0x3b:
            data = bytes(uc.mem_read(pointer, cx))
            if position + cx > len(files[bx]):
                files[bx].extend(bytes(position + cx - len(files[bx])))
            files[bx][position:position + cx] = data
        else:
            data = files[bx][position:position + cx]
            uc.mem_write(pointer, bytes(data))
            uc.reg_write(UC_X86_REG_CX, len(data))
        positions[bx] = position + len(data)
        carry(False)
    elif ordinal in (0x3c, 0x4d):
        assert bx in files
        position = (cx << 16) | dx
        positions[bx] = position
        if ordinal == 0x4d:
            del files[bx][position:]
        carry(False)
    elif ordinal == 169:
        object_messages[ax] = object_messages.get(ax, 0) + 1
        if ax == 0x420e:
            assert (bx, reg(UC_X86_REG_SI)) == (0x88, 0x22), (
                'Filename query must use the document bound by New/Read, not Save callback CX/DX',
                hex(bx), hex(reg(UC_X86_REG_SI)))
            uc.mem_write(cx * 16 + dx, document_name)
        elif ax == 0x2204 and bx == 0x1003 and reg(UC_X86_REG_SI) == 0x1d2:
            uc.mem_write(cx * 16 + dx, range_text)
            uc.reg_write(UC_X86_REG_CX, len(range_text) - 1)
    elif ordinal == 392:
        assert bx == vm_file and ax == 0xffff
        block = 0x2000 + len(vm_blocks)
        vm_blocks[block] = {'size': max(cx, 1), 'segment': None, 'locked': False}
        uc.reg_write(UC_X86_REG_AX, block)
        carry(False)
    elif ordinal == 390:
        assert bx == vm_file and ax in vm_blocks
        block = vm_blocks[ax]
        if block['segment'] is None:
            block['segment'] = claim_memory(block['size'])
        block['locked'] = True
        block['lock_handle'] = 0x6000 + ax
        uc.reg_write(UC_X86_REG_AX, block['segment'])
        uc.reg_write(UC_X86_REG_BP, block['lock_handle'])
    elif ordinal == 391:
        matches = [b for b in vm_blocks.values() if b.get('lock_handle') == reg(UC_X86_REG_BP)]
        assert len(matches) == 1 and matches[0]['locked']
        matches[0]['locked'] = False
    elif ordinal == 281:
        block = reg(UC_X86_REG_SI)
        assert bx == vm_file and block in vm_blocks and ax == 0 and cx == 2
        gstate = 0x3300 + len(gstrings)
        gstrings[gstate] = {'block': block, 'start': len(graphics), 'ended': False,
                           'text_mode': 0xae, 'mix_mode': 0, 'line_mask': 0,
                           'area_mask': 0, 'text_mask': 0, 'line_width': 0}
        uc.reg_write(UC_X86_REG_DI, gstate)
    elif ordinal == 301:
        item = gstrings[reg(UC_X86_REG_DI)]
        item['ended'] = True
    elif ordinal == 279:
        item = gstrings[reg(UC_X86_REG_DI)]
        assert item['ended'] and dx & 255 == 1
        recorded = list(graphics[item['start']:])
        assert ('text_mode', 0, 0x0e, 0xa0) in recorded, \
            'GString must record its top-reference prologue and retain unrelated mode bits'
        expected = {'mix_mode': 1, 'line_mask': 0x19, 'area_mask': 0x19,
                    'text_mask': 0x19, 'line_width': 1}
        assert all(item[name] == value and (name, value) in recorded
                   for name, value in expected.items()), 'GString drawing attributes must be self-contained'
        vm_blocks[item['block']]['graphics'] = recorded
        vm_blocks[item['block']]['text_mode'] = item['text_mode']
        vm_blocks[item['block']]['recording_attributes'] = expected
    elif ordinal in (212, 446, 447, 489, 0x54):
        pass
    else:
        raise AssertionError(('Unmocked native kernel ordinal', ordinal))
    # State bridges must establish ES themselves after an OS call, rather
    # than carrying an accidental native DGroup alias through that call.
    if ordinal in (0, 0x3c, 0x4d, 440):
        uc.reg_write(UC_X86_REG_ES, 0xe1e1)
    if POISON_KERNEL_DF and ordinal in (
            0, 2, 0x3a, 0x3b, 0x3c, 0x4d, 169, 211, 212, 279, 281, 301,
            0x13a, 0x14a, 336, 343, 346, 347, 349, 355, 356, 359, 360,
            362, 363, 366, 390, 391, 392, 440, 446, 447):
        # Do not alter carry or required native API results while simulating
        # an assembly kernel that returns with backward string direction.
        uc.reg_write(UC_X86_REG_EFLAGS, reg(UC_X86_REG_EFLAGS) | 0x400)
        kernel_df_poison_events += 1


def ui_library(ordinal):
    library_calls[ordinal] = library_calls.get(ordinal, 0) + 1
    if ordinal == 135:
        uc.reg_write(UC_X86_REG_BX, vm_file)
    elif ordinal == 127:
        header = reg(UC_X86_REG_AX)
        assert reg(UC_X86_REG_BX) == vm_file and header in vm_blocks
        assert reg(UC_X86_REG_BP) == 0, 'Normal clipboard item, not quick transfer'
        item = vm_blocks[header]
        assert item['segment'] and not item['locked']
        payload = bytes(uc.mem_read(item['segment'] * 16, item['size']))
        assert len(payload) == 121 and struct.unpack_from('<3H', payload) == (0, 0x1111, 0)
        assert b'\0' in payload[6:0x27], 'Native item name must fit the 33-byte field'
        width, height, graph = struct.unpack_from('<HHH', payload, 0x3d)
        assert width and height and graph in vm_blocks and vm_blocks[graph].get('graphics')
        assert struct.unpack_from('<HH', payload, 0x27) == (1, 1)
        clipboard_registrations.append({'header': header, 'graphic': graph,
                                        'width': width, 'height': height,
                                        'operations': len(vm_blocks[graph]['graphics']),
                                        'recorded_top_reference': not bool(vm_blocks[graph]['text_mode'] & 0x0e),
                                        'recording_attributes': vm_blocks[graph]['recording_attributes']})
    else:
        raise AssertionError(('Unmocked native UI ordinal', ordinal))


def trace(machine, address, size, unused):
    global count, min_sp, helper_poison_events, C_entry_checks
    if address == SENTINEL:
        machine.emu_stop()
        return
    count += 1
    min_sp = min(min_sp, reg(UC_X86_REG_SP))
    if address in C_ENTRY_ADDRESSES:
        assert not reg(UC_X86_REG_EFLAGS) & 0x400, ('DF set at C entry', hex(address))
        C_entry_checks += 1
    helper = manifest['symbols'].get('_app_input_enabled')
    if POISON_INPUT_HELPER and helper and address == segments[helper['resource']] * 16 + helper['offset']:
        stack = reg(UC_X86_REG_SS) * 16 + reg(UC_X86_REG_SP)
        helper_returns.append(bytes(uc.mem_read(stack, 4)))
        uc.mem_write(stack, struct.pack('<HH', 0, INPUT_RETURN_STUB // 16))
    if address == INPUT_RETURN_STUB:
        assert helper_returns
        pointer = reg(UC_X86_REG_SP) - 4
        uc.mem_write(reg(UC_X86_REG_SS) * 16 + pointer, helper_returns.pop())
        uc.reg_write(UC_X86_REG_SP, pointer)
        for register, value in [(UC_X86_REG_CX, 0xc3c3), (UC_X86_REG_DX, 0xd4d4),
                                (UC_X86_REG_BX, 0xb2b2), (UC_X86_REG_ES, 0xe5e5)]:
            uc.reg_write(register, value)
        helper_poison_events += 1
    if KERNEL_STUB <= address < KERNEL_STUB + 0x2000:
        assert (address - KERNEL_STUB) % 8 == 0
        kernel((address - KERNEL_STUB) // 8)
        return
    if UI_STUB <= address < UI_STUB + 0x2000:
        assert (address - UI_STUB) % 8 == 0
        ui_library((address - UI_STUB) // 8)
        return
    opcode = bytes(machine.mem_read(address, 1))[0]
    assert opcode not in range(0xd8, 0xe0) and opcode != 0x9b, ('x87', address)
    assert opcode != 0xcd, ('Interrupt', address)


uc.hook_add(UC_HOOK_CODE, trace)


def invoke(resource, offset, parameters=b'', registers=None):
    uc.reg_write(UC_X86_REG_CS, segments[resource])
    uc.reg_write(UC_X86_REG_IP, offset)
    uc.reg_write(UC_X86_REG_DS, segments[1] if resource == 2 else segments[12])
    uc.reg_write(UC_X86_REG_ES, segments[1])
    uc.reg_write(UC_X86_REG_SS, segments[1])
    uc.reg_write(UC_X86_REG_SP, STACK_TOP)
    uc.reg_write(UC_X86_REG_EFLAGS, 0x202)
    uc.mem_write(segments[1] * 16 + STACK_TOP, struct.pack('<HH', 0, SENTINEL // 16) + parameters)
    for register, value in (registers or {}).items():
        uc.reg_write(register, value)
    uc.emu_start(segments[resource] * 16 + offset, SENTINEL + 1, count=INSTRUCTION_LIMIT)
    assert reg(UC_X86_REG_CS) == SENTINEL // 16, ('Did not return', resource, offset,
           hex(reg(UC_X86_REG_CS)), hex(reg(UC_X86_REG_IP)), hex(reg(UC_X86_REG_SP)),
           hex(reg(UC_X86_REG_DS)), positions, kernel_calls)
    assert reg(UC_X86_REG_SP) == STACK_TOP + 4, ('Unbalanced far call stack', resource, offset, reg(UC_X86_REG_SP))
    return reg(UC_X86_REG_AX), reg(UC_X86_REG_EFLAGS) & 1


def method(message, registers=None):
    values = {UC_X86_REG_AX: message}
    values.update(registers or {})
    return invoke(2, methods[message], registers=values)


def ccall(name, parameters=b''):
    symbol = manifest['symbols']['_' + name]
    return invoke(symbol['resource'], symbol['offset'], parameters)[0]


def formatted(row, col=0):
    uc.mem_write(0x68000, bytes(128))
    ccall('sheet_format', state_pointer() + struct.pack('<5H', row, col, 0, 0x6800, 128))
    return bytes(uc.mem_read(0x68000, 128)).split(b'\0')[0].decode('ascii')


method(0xa01)
print('PASS Native OpenApp', flush=True)
assert 0x5000 in allocations
assert struct.unpack('<H', uc.mem_read(native_global('StateSeg'), 2))[0] == 0x5000
# The OS mock does not deliver the queued startup New command: deliver its
# documented process callback explicitly with a nonzero document optr.
method(0x123, {UC_X86_REG_CX: 0x88, UC_X86_REG_DX: 0x22})
for value in ['5', '7', '=SUM(A1:A2)*2']:
    for character in value:
        method(0x7b, {UC_X86_REG_CX: ord(character), UC_X86_REG_DX: 0})
    method(0x7b, {UC_X86_REG_CX: 13, UC_X86_REG_DX: 0})
assert [formatted(n) for n in range(3)] == ['5', '7', '24']
print('PASS Native keyboard/formula', flush=True)
# Printable and Backspace edits must enable the native document Save command
# while still pending; DocWrite commits them without an Enter keystroke.
method(0x7b, {UC_X86_REG_CX: 0xff94, UC_X86_REG_DX: 0})
dirty_before = object_messages.get(0x4208, 0)
for character in '98':
    method(0x7b, {UC_X86_REG_CX: ord(character), UC_X86_REG_DX: 0})
assert object_messages.get(0x4208, 0) >= dirty_before + 2
assert formatted(0) == '5', 'Pending printable edit unexpectedly committed early'
_, error = method(0x125, {UC_X86_REG_BP: 0x77, UC_X86_REG_CX: 0xdead, UC_X86_REG_DX: 0xbeef})
assert not error and formatted(0) == '98' and formatted(2) == '210'
dirty_before_backspace = object_messages.get(0x4208, 0)
method(0x7b, {UC_X86_REG_CX: 8, UC_X86_REG_DX: 0})
assert object_messages.get(0x4208, 0) > dirty_before_backspace
assert formatted(0) == '98', 'Pending Backspace unexpectedly committed early'
_, error = method(0x125, {UC_X86_REG_BP: 0x77, UC_X86_REG_CX: 0xdead, UC_X86_REG_DX: 0xbeef})
assert not error and formatted(0) == '9' and formatted(2) == '32'
method(0x7b, {UC_X86_REG_CX: ord('5'), UC_X86_REG_DX: 0})
method(0x7b, {UC_X86_REG_CX: 13, UC_X86_REG_DX: 0})
assert [formatted(n) for n in range(3)] == ['5', '7', '24']
print('PASS Native pending printable/Backspace Save', flush=True)
method(0x49, {UC_X86_REG_CX: 0x3333})
assert any(row[0] == 'text' and row[3] == '24' for row in graphics), graphics[-30:]
grid_ops = len(graphics)
print('PASS Native expose/grid', flush=True)
# A late popup expose must not replace the document view's window cache.
state_bytes = bytes(uc.mem_read(native_global('StateSeg'), 2))
uc.mem_write(native_global('StateSeg'), b'\0\0')
method(0x49, {UC_X86_REG_CX: 0x4444})
assert struct.unpack('<H', uc.mem_read(native_global('Window'), 2))[0] == 0x3333
assert created_windows[-1] == 0x3333
method(0x57, {UC_X86_REG_CX: 0x4444})
assert struct.unpack('<H', uc.mem_read(native_global('Window'), 2))[0] == 0x3333
method(0x57, {UC_X86_REG_CX: 0x3333})
assert struct.unpack('<H', uc.mem_read(native_global('Window'), 2))[0] == 0
method(0x49, {UC_X86_REG_CX: 0x3333})
uc.mem_write(native_global('StateSeg'), state_bytes)
method(0xc3, {UC_X86_REG_CX: 50, UC_X86_REG_DX: 50, UC_X86_REG_BP: 0})
method(0x7a, {UC_X86_REG_CX: 50, UC_X86_REG_DX: 90})
method(0xc4, {UC_X86_REG_CX: 50, UC_X86_REG_DX: 90})
graphics.clear()
method(0xc06)
assert any(row[0] == 'fill' and row[-1] not in (0, 7, 15) for row in graphics)
chart_ops = len(graphics)
print('PASS Native pointer/chart', flush=True)
method(0x125, {UC_X86_REG_BP: 0x77, UC_X86_REG_CX: 0xdead, UC_X86_REG_DX: 0xbeef})
native_bytes = bytes(files[0x77])
assert native_bytes[:8] == b'GSSHEET1'
print('PASS Native DocWrite GSS', len(native_bytes), flush=True)
# Ordinary Save129 shares the writer but its CX/DX are not the document optr.
_, saved_error = method(0x129, {UC_X86_REG_BP: 0x77, UC_X86_REG_CX: 0xdead, UC_X86_REG_DX: 0xbeef})
assert not saved_error and bytes(files[0x77]) == native_bytes
assert kernel_calls.get(0x54, 0) == 1
method(0x123, {UC_X86_REG_CX: 0x88, UC_X86_REG_DX: 0x22})
assert formatted(2) == ''
method(0x124, {UC_X86_REG_BP: 0x77, UC_X86_REG_CX: 0x88, UC_X86_REG_DX: 0x22})
assert [formatted(n) for n in range(3)] == ['5', '7', '24']
assert len(allocations) == 1, allocations
graphics.clear()
method(0xc06)
assert any(row[0] == 'fill' and row[-1] not in (0, 7, 15) for row in graphics), 'Saved chart range was not recovered'
document_name = b'Sheet.WQ1\0'
method(0x125, {UC_X86_REG_BP: 0x77, UC_X86_REG_CX: 0xdead, UC_X86_REG_DX: 0xbeef})
wq1_bytes = bytes(files[0x77])
assert wq1_bytes[:6] == b'\0\0\2\0\x20\x51'
method(0x123, {UC_X86_REG_CX: 0x88, UC_X86_REG_DX: 0x22})
method(0x124, {UC_X86_REG_BP: 0x77, UC_X86_REG_CX: 0x88, UC_X86_REG_DX: 0x22})
assert [formatted(n) for n in range(3)] == ['5', '7', '24']
assert len(allocations) == 1, allocations
# A truncated import must keep the existing cells, even after temporary allocation.
files[0x77] = bytearray(b'\0\0\2\0\x20\x51\xff\xff')
_, error_carry = method(0x124, {UC_X86_REG_BP: 0x77, UC_X86_REG_CX: 0x88, UC_X86_REG_DX: 0x22})
assert error_carry and formatted(2) == '24' and len(allocations) == 1
assert all(struct.unpack('<H', uc.mem_read(native_global(name), 2))[0] == 0
           for name in ('DocHandle', 'DocChunk', 'Dirty')), 'Failed Read must release its native document binding'
# A nonrepresentable WQ1 formula must be rejected before FileTruncate.
method(0x123, {UC_X86_REG_CX: 0x88, UC_X86_REG_DX: 0x22})
files[0x77] = bytearray(wq1_bytes)
positions[0x77] = 0
uc.mem_write(0x69000, b'=1/0\0')
assert ccall('sheet_set', state_pointer() + struct.pack('<4H', 0, 0, 0, 0x6900)) == 0
ccall('sheet_recalc', state_pointer())
truncations = kernel_calls.get(0x4d, 0)
_, rejected_carry = method(0x125, {UC_X86_REG_BP: 0x77, UC_X86_REG_CX: 0xdead, UC_X86_REG_DX: 0xbeef})
assert rejected_carry and files[0x77] == wq1_bytes
assert kernel_calls.get(0x4d, 0) == truncations
method(0x12c, {UC_X86_REG_CX: 0x88, UC_X86_REG_DX: 0x22})
assert formatted(0) == ''
method(0x7b, {UC_X86_REG_CX: ord('9'), UC_X86_REG_DX: 0})
method(0x7b, {UC_X86_REG_CX: 13, UC_X86_REG_DX: 0})
assert formatted(0) == '', 'Keyboard entered data after native Close'
method(0x123, {UC_X86_REG_CX: 0x88, UC_X86_REG_DX: 0x22})
method(0x7b, {UC_X86_REG_CX: ord('9'), UC_X86_REG_DX: 0})
method(0x7b, {UC_X86_REG_CX: 13, UC_X86_REG_DX: 0})
assert formatted(0) == '9', 'Native New did not restore editing'
method(0xa03)
assert not allocations
report = {'native_geode_sha256': hashlib.sha256(blob).hexdigest(),
          'c_mz_sha256': manifest['mz_sha256'], 'instructions': count,
          'max_native_process_stack_bytes': STACK_TOP - min_sp,
          'SS_ne_C_DS': True, 'x87_executed': False, 'DOS_BIOS_interrupts_executed': False,
          'actual_native_bridge_executed': True, 'kernel_calls_are_mocks': True,
          'ES_poisoned_after_allocation_seek_truncate_bounds': True,
          'grid_operations': grid_ops, 'chart_operations': chart_ops,
          'native_save_bytes': len(native_bytes), 'WQ1_export_bytes': len(wq1_bytes),
          'checks': ['Native OpenApp allocates and initializes far heap state',
                     'Native keyboard methods enter cells and a live formula',
                     'Pending printable/Backspace edits notify DocCtrl4208; Save commits without Enter',
                     'Native expose/painter callbacks draw grid text',
                     'Late popup expose cannot replace document window; only matching ViewClosed clears it',
                     'Native pointer methods select a range; chart callback draws colored bars',
                     'Native DocWrite/DocRead preserve cells, formula and saved chart range',
                     'Save125/129 use the bound document despite unrelated CX/DX callback values',
                     'Native stream callbacks export and reimport WQ1',
                     'Failed import leaves the C workbook unchanged, frees temporary heap and clears native document binding',
                     'Rejected WQ1 save preserves existing bytes and never calls FileTruncate',
                     'Native Close clears workbook and gates editing; Native New restores editing',
                     'Native CloseApp frees application heap'],
          'native_kernel_call_counts': kernel_calls,
          'native_object_message_counts': object_messages,
          'native_globals': NATIVE_GLOBALS, 'C_CODE_frames': len(manifest['code_frames']),
          'heap_allocation_calls': allocation_calls, 'heap_peak_blocks': allocation_peak,
          'font_callback_events': len(font_events), 'UI_library_calls': library_calls}
(HERE / 'native-bridge-validation.json').write_text(json.dumps(report, indent=2) + '\n')
print(json.dumps(report, indent=2))
