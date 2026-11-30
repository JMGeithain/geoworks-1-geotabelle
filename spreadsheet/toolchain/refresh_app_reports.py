#!/usr/bin/env python3
"""Refresh application reports from successful frozen-source host executions."""
from pathlib import Path
import datetime
import hashlib
import json
import re

HERE = Path(__file__).resolve().parent
WORKSPACE = HERE.parents[1]
APP = WORKSPACE / 'spreadsheet/app'


def digest(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def utc_mtime(path):
    return datetime.datetime.fromtimestamp(path.stat().st_mtime, datetime.timezone.utc).isoformat()


def main():
    optimized = json.loads((HERE / 'host-integration-validation.json').read_text())
    sanitized = json.loads((HERE / 'host-integration-sanitizer-validation.json').read_text())
    for row in optimized + sanitized:
        assert row['returncode'] == 0
        for source, expected in row['sources_sha256'].items():
            assert digest(WORKSPACE / source) == expected, source + ' changed after execution'
    app_rows = [next(row for row in group if row['test'] == 'test_app')
                for group in (optimized, sanitized)]
    report_path = APP / 'TEST-RESULTS-v02.json'
    report = json.loads(report_path.read_text())
    report['evidence_policy'] = ('Reexecuted after compact selected-cell clipboard and final EPS NULL-report cleanup. '
                                 'Exact native math/depth defines used; native UI/kernel execution remains separate.')
    report['runs'] = []
    all_inputs = {}
    for row in app_rows:
        all_inputs.update(row['sources_sha256'])
        line = next(line for line in row['output'].splitlines() if line.startswith('application integration:'))
        counts = re.search(r'(\d+) checks; (\d+) failures; sizeof\(AppState\)=(\d+); allocations=(\d+)/releases=(\d+)', line)
        assert counts
        checks, failures, state, allocations, releases = map(int, counts.groups())
        executable = Path(row['compile'][-1])
        report['runs'].append({
            'kind': 'asan_ubsan_native_compatible_limits' if row['address_undefined_sanitizers'] else 'optimized_native_compatible_limits',
            'compile_command': row['compile'], 'compile_exit': 0,
            'run_command': [str(executable)], 'run_exit': row['returncode'],
            'output': line, 'checks': checks, 'failures': failures,
            'sizeof_AppState_host': state, 'allocations': allocations, 'releases': releases,
            'live_allocations_at_exit': allocations - releases,
            'diagnostics': '\n'.join(value for value in row['output'].splitlines() if value and value != line),
            'executable_sha256': digest(executable), 'executable_mtime_utc': utc_mtime(executable),
            'ASAN_OPTIONS': row.get('ASAN_OPTIONS'),
            'leak_scanner_disable_hook': row.get('leak_scanner_disable_hook', []),
        })
    production = {source: value for source, value in all_inputs.items()
                  if not source.endswith('test_app.c') and not source.endswith('sanitizer_config.c')}
    tests = {source: value for source, value in all_inputs.items() if source not in production}
    report['production_sha256'] = production
    report['test_source_sha256'] = tests
    report['source_mtime_utc'] = {source: utc_mtime(WORKSPACE / source) for source in all_inputs}
    report['sanitizer_limit'] = ('LeakSanitizer process scanning alone is disabled by the test-only '
                                 '__lsan_is_turned_off hook in spreadsheet/wq1/tests/sanitizer_config.c '
                                 'because /proc inspection is unavailable. AddressSanitizer and '
                                 'UndefinedBehaviorSanitizer remain active. Allocation/release counts are checked independently.')
    report_path.write_text(json.dumps(report, indent=2) + '\n')

    integration_path = APP / 'V02-INTEGRATION-RESULTS.json'
    integration = json.loads(integration_path.read_text())
    v2_rows = [next(row for row in group if row['test'] == 'test_native_v2')
               for group in (optimized, sanitized)]
    current_inputs = v2_rows[-1]['sources_sha256']
    integration['source_sha256'] = {source.removeprefix('spreadsheet/'): value
                                   for source, value in current_inputs.items()
                                   if not source.endswith('test_native_v2.c') and not source.endswith('sanitizer_config.c')}
    integration['test_source_sha256'] = {source: value for source, value in current_inputs.items()
                                        if source.endswith('test_native_v2.c') or source.endswith('sanitizer_config.c')}
    integration['leak_check'] = report['sanitizer_limit']
    integration['executions'] = v2_rows
    integration_path.write_text(json.dumps(integration, indent=2) + '\n')
    print('Refreshed application reports from current optimized and ASan/UBSan executions.')


if __name__ == '__main__':
    main()
