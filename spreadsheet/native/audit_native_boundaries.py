#!/usr/bin/env python3
"""Reproduce bounded font/default and save-callback evidence from native 1.x."""
from pathlib import Path
import importlib.util
import json
import struct

ROOT = Path(__file__).resolve().parents[2]
spec = importlib.util.spec_from_file_location(
    'native_geodes', ROOT / 'pm-backport/native-binary/inspect_geodes.py')
geodes = importlib.util.module_from_spec(spec)
spec.loader.exec_module(geodes)
target = ROOT / 'pm-backport/target-original/GWSVGA'
output = Path(__file__).resolve().parent / 'readonly-dialog-audit'
output.mkdir(exist_ok=True)


def resource(path, number):
    parsed = geodes.inspect(path)
    entry = parsed['resources'][number]
    contents = path.read_bytes()
    return parsed, contents[entry['file_offset']:entry['file_offset'] + entry['size']]


kernel_path = target / 'KERNEL.EXE'
kernel = kernel_path.read_bytes()
u16 = lambda at: struct.unpack_from('<H', kernel, at)[0]
load = u16(8) * 16
code_start = load + u16(22) * 16
code = kernel[code_start:]
# These bodies were independently located in the native routine table.
# Refuse a different implementation instead of applying modern semantics.
assert code[0x4280:0x428c] == bytes.fromhex('890eb0008916b3008826b200')
assert code[0x42a4:0x42ae] == bytes.fromhex('8b0e4c0732e48b164e07')
assert code[0x43da:0x43df] == bytes.fromhex('e892ff730c')
assert code[0x44b2:0x44b8] == bytes.fromhex('b87b00e865da')
assert code[0x738c:0x7391] == bytes.fromhex('f6c5407409')
assert code[0x741b:0x742b] == bytes.fromhex('f6c5207405e87dffeba95be8fcf9f9c3')
assert u16(58544 + 363 * 2) == 0x3a37
assert code[0x3a37:0x3a3a] == bytes.fromhex('258f8f')
assert code[0x3a54:0x3a58] == bytes.fromhex('8bd8b043')
assert code[0x4a14:0x4a1b] == bytes.fromhex('f60690000e7434')
assert code[0x4a1e:0x4a25] == bytes.fromhex('f606900008751f')
assert u16(58544 + 343 * 2) == 0x37c4
assert code[0x37c8:0x37cb] == bytes.fromhex('a26400')
assert code[0x37e7:0x37ed] == bytes.fromhex('b42f86c4b102')
assert code[0x3971:0x3975] == bytes.fromhex('3c197423')
assert u16(58544 + 349 * 2) == 0x3a78
assert u16(58544 + 354 * 2) == 0x3d06
assert code[0x3d1d:0x3d27] == bytes.fromhex('8ad38bc8b83b00e8f6e1')

klib, font = resource(target / 'SYSTEM/KLIB.GEO', 32)
export = klib['exports'][123]
assert (export['resource'], export['resource_offset']) == (32, 0x1e8)
assert font[0x200:0x205] == bytes.fromhex('e82200730e')
assert font[0x205:0x20a] == bytes.fromhex('e868007309')
assert font[0x213:0x218] == bytes.fromhex('9ac5000000')
assert font[0x220] == 0xf8  # Explicit CLC, not an inferred error convention.

_, destroy = resource(target / 'SYSTEM/KLIB.GEO', 21)
assert code[0x5477:0x547e] == bytes.fromhex('50b82c00e994ca')
assert destroy[0x113:0x11a] == bytes.fromhex('8bdf9a05000000')
assert destroy[0x12d:0x132] == bytes.fromhex('80fa007526')
assert destroy[0x162:0x169] == bytes.fromhex('8bdf9a06000000')
assert destroy[0x169:0x16e] == bytes.fromhex('9ad4000000')
style_geode, style = resource(target / 'SYSTEM/KLIB.GEO', 8)
assert (style_geode['exports'][59]['resource'], style_geode['exports'][59]['resource_offset']) == (8, 0)
assert style[0:12] == bytes.fromhex('8bc18ada26a25b003c00741c')

motif, doc = resource(target / 'SYSTEM/MOTIF.GEO', 26)
assert doc[0x11d1:0x11d9] == bytes.fromhex('b82801e8f5fc7219')
assert doc[0x1285:0x128c] == bytes.fromhex('b828010ee84ffc')
assert doc[0x128f:0x1291] == bytes.fromhex('721a')
assert doc[0x10f6:0x1101] == bytes.fromhex('bb2401e853fd7203e976ff')
assert doc[0xe94:0xe9d] == bytes.fromhex('58500ee8410058722a')
assert doc[0xec7:0xecb] == bytes.fromhex('8bc55d07')
assert doc[0x1506:0x150e] == bytes.fromhex('b82b01e8c0f97204')

report = {
    'scope': 'Read-only checks against exact supplied 1.x instruction bodies; no runtime execution.',
    'kernel_sha256': geodes.inspect(kernel_path)['sha256'],
    'klib_sha256': klib['sha256'], 'motif_sha256': motif['sha256'],
    'optional_allocation_flags': {
        'lock': 'CH40 test at738C increments block lockcount',
        'no_error': 'CH20 test at741B retries; clear20 frees the failed handle and returns STC at7429',
        'result': '4050h optional allocations are locked and fallible in the supplied native implementation.'},
    'recorded_graphics_defaults': {
        'solid_masks': 'QEPS prologue AL19h calls347/356/360; kernel3971 has full-mask fast path',
        'width': 'native349 AX-word width, opcode35 plus word',
        'copy_mix': 'QEPS prologue AL1 calls343; kernel37C4 storesGS64 and records2F',
        'solid_line_style_audit_only': 'QEPS AL0/BL0 calls354; KLIB59 storesGS5B, style0 skips dash data; not added absent an observed dash defect',
        'result': 'Explicit recording defaults preserve opaque fills/borders across target applications.'},
    'text_reference': {
        'setter': 'kernel363/016B entry3A37; AL set/AH reset; always records opcode43',
        'top': 'kernel4A14 skips vertical adjustment when GS90 &0E is zero',
        'baseline': 'GS90 bit08; accent02; bottom04',
        'result': 'AX0E00 explicitly records top-reference while preserving other mode bits.'},
    'font_zero': {
        'set_font': 'kernel366:4266 stores CX/DX/AH literally',
        'missing_font': '436F lookup; 43DA/44B2 call KLIB123',
        'default_font': 'KLIB R32:0213 calls kernel197:42A0',
        'result': 'System default family AND system point size replace missing font attributes.'},
    'gstring_destroy_279': {
        'implementation': 'kernel5477 dispatches KLIB44 R21:010F',
        'input': 'DI recording GState; DL1 retains VM data',
        'result': 'MOV BX,DI selects GState at0113 and0162; SI is not read on the DL1 path.'},
    'callback_0128': {
        'callers': ['MOTIF R26:11D1', 'MOTIF R26:1285'],
        'carry_failure_branches': ['11D7->11F2', '128F->12AB'],
        'result': 'Both native save callers explicitly accept CF failure.'},
    'callback_read_error': {
        'callers': ['MOTIF R26:10F6 method0124 viaE4F', 'MOTIF R26:1506 method012B viaECC'],
        'result': 'Callers test CF; E4F restores methodAX after callback and returns the file handle, discarding callbackAX.'}}
(output / 'boundary-audit.json').write_text(json.dumps(report, indent=2) + '\n')
print(json.dumps(report, indent=2))
