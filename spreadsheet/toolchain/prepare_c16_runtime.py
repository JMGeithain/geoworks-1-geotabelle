#!/usr/bin/env python3
"""Extract only freestanding C16 helpers and assemble the small local FP shim."""
from pathlib import Path
import json
import subprocess

HERE = Path(__file__).resolve().parent
WORKSPACE = HERE.parents[1]
WATCOM = WORKSPACE / 'pm-backport/toolchain-research/watcom'
QEMU = WORKSPACE / 'pm-backport/toolchain-research/qemu-i386-static'
RUNTIME = HERE / 'c16-runtime'
LIBRARY = HERE / 'watcom286/lib286/dos/clibl.lib'
members = [{'module': 'fdmth086.asm', 'object': 'fdmath.obj'},
           {'module': 'memset.c', 'object': 'memset.obj'}]
members += json.loads((RUNTIME / 'selected-members.json').read_text())
for row in members:
    subprocess.run([str(QEMU), str(WATCOM / 'binl/wlib'), '-q', str(LIBRARY),
                    ':' + row['module'] + '=' + row['object']], cwd=RUNTIME, check=True)
subprocess.run([str(QEMU), str(WATCOM / 'binl/wasm'), '-zq', '-fo=minimal.obj',
                'minimal.asm'], cwd=RUNTIME, check=True)
print('Prepared', len(members) + 1, 'freestanding runtime objects; no DOS startup.')
