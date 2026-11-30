#!/usr/bin/env python3
"""Build host integration checks with the exact ten native core C sources."""
from pathlib import Path
import json
import hashlib
import os
import shlex
import subprocess
import sys
from build_core import SOURCES, WORKSPACE

HERE = Path(__file__).resolve().parent
OUT = HERE / 'host-tests'
OUT.mkdir(exist_ok=True)
sanitize = '--sanitize' in sys.argv
optimization = ['-O1', '-g', '-fsanitize=address,undefined', '-fno-omit-frame-pointer'] if sanitize else ['-O2']
flags = optimization + ['-std=c89', '-pedantic', '-Wall', '-Wextra', '-Werror',
         '-DSHEET_NO_LIBM', '-DSHEET_MAX_EVAL_DEPTH=12', '-DSHEET_MAX_PARSE_DEPTH=16']
results = []
for name in ('test_app', 'test_native_v2'):
    stem = name + ('-sanitized' if sanitize else '')
    inputs = set(SOURCES + ['spreadsheet/app/' + name + '.c', 'spreadsheet/app/paint_grid.inc'])
    sanitizer_hook = ['spreadsheet/wq1/tests/sanitizer_config.c'] if sanitize else []
    inputs.update(sanitizer_hook)
    for directory in ('app', 'engine', 'wq1', 'chart', 'viewer'):
        inputs.update(p.relative_to(WORKSPACE).as_posix() for p in (WORKSPACE / 'spreadsheet' / directory).glob('*.h'))
    hashes = {p: hashlib.sha256((WORKSPACE / p).read_bytes()).hexdigest() for p in sorted(inputs)}
    command = shlex.split(os.environ.get('CC', 'cc')) + flags + SOURCES
    command += ['spreadsheet/app/' + name + '.c'] + sanitizer_hook + ['-lm', '-o', str(OUT / stem)]
    compiled = subprocess.run(command, cwd=WORKSPACE, text=True, capture_output=True)
    (OUT / (stem + '-compile.log')).write_text(compiled.stdout + compiled.stderr)
    if compiled.returncode:
        raise SystemExit(compiled.stdout + compiled.stderr)
    if any(hashlib.sha256((WORKSPACE / p).read_bytes()).hexdigest() != value for p, value in hashes.items()):
        raise SystemExit('Source changed during compilation; rerun a frozen snapshot.')
    tested = subprocess.run([str(OUT / stem)], cwd=WORKSPACE, text=True, capture_output=True)
    (OUT / (stem + '-run.log')).write_text(tested.stdout + tested.stderr)
    results.append({'test': name, 'compile': command, 'returncode': tested.returncode,
                    'output': tested.stdout + tested.stderr, 'sources_sha256': hashes,
                    'address_undefined_sanitizers': sanitize,
                    'ASAN_OPTIONS': os.environ.get('ASAN_OPTIONS', '') if sanitize else None,
                    'leak_scanner_disable_hook': sanitizer_hook})
    print(stem + ':', tested.stdout + tested.stderr, flush=True)
    if tested.returncode:
        raise SystemExit(tested.returncode)
report = 'host-integration-sanitizer-validation.json' if sanitize else 'host-integration-validation.json'
(HERE / report).write_text(json.dumps(results, indent=2) + '\n')
