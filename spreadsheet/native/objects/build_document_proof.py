#!/usr/bin/env python3
"""Build a native document-control execution probe, without spreadsheet I/O.

This test app has the native grid and genuine Notepad-derived document controls.
Document callbacks only return success. Use solely to test opening and cancelling
the native filename dialogs; do not save meaningful data with this probe.
"""
import importlib.util
import json
from pathlib import Path

HERE = Path(__file__).resolve().parent
spec = importlib.util.spec_from_file_location('native', HERE.parent / 'build_native_scaffold.py')
native = importlib.util.module_from_spec(spec)
spec.loader.exec_module(native)


def main():
    output = HERE / 'document-proof'
    output.mkdir(exist_ok=True)
    code, relocs, methods = native.proof_code()
    # Retain the native document optr for a debugger; no file contents are
    # read or written by this isolated dialog probe.
    new_callback = len(code)
    code += bytes.fromhex('89 0e 02 01 89 16 04 01 f8 cb')
    success_callback = len(code)
    code += bytes.fromhex('f8 cb')
    ffff_callback = len(code)
    code += bytes.fromhex('b8 ff ff f8 cb')
    methods += [(0x0123, new_callback), (0x0124, new_callback),
                (0x0125, ffff_callback), (0x0128, ffff_callback),
                (0x0129, success_callback), (0x012a, success_callback),
                (0x012b, new_callback), (0x012c, success_callback),
                (0x012d, success_callback)]
    resources = {n: ((HERE / 'document-scaffold' / name).read_bytes(),
                     bytes.fromhex('23 00 00 00'))
                 for n, name in [(3, 'INTERFACE.bin'), (4, 'APP.bin')]}
    manifest = native.pack(output / 'DOCPROBE.GEO', code, relocs, methods,
                           data_size=0x200, stack_size=16384,
                           object_resources=resources,
                           long_name='GeoSheet Dialog Probe',
                           permanent_name='docprobe', token=b'SHET')
    manifest['scope'] = 'Native UI execution probe only: callbacks return success without reading or writing contents.'
    manifest['actions'] = ['Open native File menu', 'Open and cancel native Save As',
                           'Open and cancel native Open']
    (output / 'DOCPROBE.json').write_text(json.dumps(manifest, indent=2) + '\n')
    print(json.dumps({'geode': str(output / 'DOCPROBE.GEO'),
                      'bytes': (output / 'DOCPROBE.GEO').stat().st_size}, indent=2))


if __name__ == '__main__':
    main()
