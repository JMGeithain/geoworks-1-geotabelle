#!/usr/bin/env python3
"""Prepare a fresh isolated native 1.x application test from the user runtime."""
from pathlib import Path
import argparse
import hashlib
import json
import re
import shutil

ROOT = Path(__file__).resolve().parents[2]
ORIGINAL = ROOT / 'pm-backport/target-original/GWSVGA'


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('application', type=Path)
    parser.add_argument('runtime', type=Path)
    parser.add_argument('--startup')
    parser.add_argument('--original', type=Path, default=ORIGINAL)
    parser.add_argument('--original-mouse', action='store_true')
    args = parser.parse_args()
    application = args.application.resolve()
    runtime = args.runtime.resolve()
    if runtime.exists():
        raise SystemExit('Runtime directory already exists; use a fresh name.')
    app = application.read_bytes()
    if app[:4] != bytes.fromhex('c7 45 cf 53'):
        raise SystemExit('This runner requires a native GEOS 1.x geode.')
    startup = args.startup or app[32:68].split(b'\0', 1)[0].decode('ascii')
    filename = application.name.upper()
    if len(application.stem) > 8 or application.suffix.upper() != '.GEO':
        raise SystemExit('Application filename must be a DOS 8.3 .GEO name.')
    shutil.copytree(args.original, runtime / 'GWSVGA')
    shutil.copy2(application, runtime / 'GWSVGA/WORLD' / filename)
    ini = runtime / 'GWSVGA/GEOS.INI'
    text = ini.read_bytes().decode('latin1')
    # The old INI parser rejects mixed line endings. Replace only the value,
    # leaving every original CRLF untouched.
    text, count = re.subn(r'(?m)^(startup = )GeoManager(?=\r?$)',
                          lambda match: match.group(1) + startup, text)
    if count != 1:
        raise RuntimeError('Expected exactly one welcome startup setting')
    if not args.original_mouse:
        text = re.sub(r'\[mouse\].*?\[modem\]',
                      '[mouse]\r\ndevice = MOUSE.COM or MOUSE.SYS\r\ndriver = GENMOUSE.GEO\r\ninfo = 0\r\n[modem]',
                      text, flags=re.S)
    ini.write_bytes(text.encode('latin1'))
    (runtime / 'dosbox.conf').write_text('''[sdl]
output = texture
texture_renderer = software
window_size = 1024x768
[dosbox]
machine = svga_s3
memsize = 16
[cpu]
core = normal
cpu_cycles = 20000
[mouse]
mouse_capture = onstart
mouse_raw_input = off
mouse_sensitivity = 100
[midi]
mididevice = none
[voodoo]
voodoo = false
[capture]
capture_dir = captures
default_image_capture_formats = raw
[autoexec]
mount c "."
c:
cd GWSVGA
geos
''')
    metadata = {
        'application': filename,
        'application_sha256': hashlib.sha256(app).hexdigest(),
        'startup': startup,
        'native_runtime': str(args.original.resolve()),
        'runtime_copy': str(runtime),
        'native_mouse': 'original' if args.original_mouse else 'GENMOUSE.GEO',
        'emulator': 'DOSBox Staging 0.83.0; normal core, 20000 cycles, 16 MB RAM',
        'note': 'Test setup only; native application feature validation is separate.'
    }
    (runtime / 'environment.json').write_text(json.dumps(metadata, indent=2) + '\n')
    print(json.dumps(metadata, indent=2))


if __name__ == '__main__':
    main()
