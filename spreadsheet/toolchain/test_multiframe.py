#!/usr/bin/env python3
"""Link and execute96KiB of code relocated into three native GEOS resources."""
from pathlib import Path
import json
import struct
import subprocess
from unicorn import Uc, UC_ARCH_X86, UC_MODE_16, UC_HOOK_CODE
from unicorn.x86_const import *
from mz_to_geos import convert

HERE = Path(__file__).resolve().parent
WORKSPACE = HERE.parents[1]
OUT = HERE / 'multiframe-proof'
WATCOM = WORKSPACE / 'pm-backport/toolchain-research/watcom/binl'
QEMU = WORKSPACE / 'pm-backport/toolchain-research/qemu-i386-static'
subprocess.run([str(QEMU), str(WATCOM / 'wasm'), '-zq', '-fo=multi.obj', 'multi.asm'], cwd=OUT, check=True)
(OUT / 'multi.lnk').write_text('format dos\noption quiet\noption nodefaultlibs\noption packcode=60000\noption start=_probe_entry\noption map=multi.map\nname multi.exe\nfile multi.obj\n')
subprocess.run([str(QEMU), str(WATCOM / 'wlink'), '@multi.lnk'], cwd=OUT, check=True)
core = convert(OUT / 'multi.exe', OUT / 'multi.map')
assert [r['resource'] for r in core['resources']] == [11, 12, 14, 15]
assert len(core['code_frames']) == 3 and core['code_bytes_before_padding'] > 65536
segments = {11: 0x1000, 12: 0x6500, 14: 0x3000, 15: 0x5000}
uc = Uc(UC_ARCH_X86, UC_MODE_16)
uc.mem_map(0, 0x100000)
for resource in core['resources']:
    data = bytearray(resource['data'])
    for fixup in resource['relocations']:
        offset = fixup['offset']
        target = struct.unpack_from('<H', data, offset)[0]
        struct.pack_into('<H', data, offset, segments[target])
    uc.mem_write(segments[resource['resource']] * 16, bytes(data))
count = [0]
def trace(machine, address, size, unused):
    count[0] += 1
    if address == 0x80000:
        machine.emu_stop()
uc.hook_add(UC_HOOK_CODE, trace)
symbol = core['symbols']['_probe_entry']
uc.reg_write(UC_X86_REG_CS, segments[symbol['resource']])
uc.reg_write(UC_X86_REG_IP, symbol['offset'])
uc.reg_write(UC_X86_REG_SS, 0x7000)
uc.reg_write(UC_X86_REG_SP, 0x9000)
uc.reg_write(UC_X86_REG_DS, 0x1234)
uc.mem_write(0x79000, struct.pack('<HH', 0, 0x8000))
uc.mem_write(0x80000, b'\xf4')
uc.emu_start(segments[symbol['resource']] * 16 + symbol['offset'], 0x80001, count=1000)
assert uc.reg_read(UC_X86_REG_CS) == 0x8000
assert uc.reg_read(UC_X86_REG_AX) == 0x357e
assert uc.reg_read(UC_X86_REG_DS) == segments[12]
report = {'mz_sha256': core['mz_sha256'], 'code_frames': core['code_frames'],
          'resources': [{'resource': r['resource'], 'bytes': len(r['data']),
                         'relocations': len(r['relocations'])} for r in core['resources']],
          'symbols': core['symbols'], 'instructions': count[0], 'result': '0x357e',
          'checks': ['ThreeCODE frames above64KiB become R11/R14/R15',
                     'Data staysR12 and native document R13 is reserved',
                     'Far code pointer in data callsR14', 'Direct far call reachesR15',
                     'Independent SS and DS; code/data native segment fixups applied']}
(HERE / 'multiframe-validation.json').write_text(json.dumps(report, indent=2) + '\n')
print(json.dumps(report, indent=2))
