#!/usr/bin/env python3
"""Record a tested frozen core and hash the curated toolchain source inputs."""
from pathlib import Path
import hashlib
import json

HERE = Path(__file__).resolve().parent
WORKSPACE = HERE.parents[1]


def read(name):
    return json.loads((HERE / name).read_text())


def digest(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def main():
    old = read('TOOLCHAIN-STATUS.json')
    native_hash = digest(WORKSPACE / 'spreadsheet/native/GEOSHEET.GEO')
    native_layout = json.loads((WORKSPACE / 'spreadsheet/native/GEOSHEET.json').read_text())
    if native_layout['output_sha256'] != native_hash:
        raise SystemExit('Native layout manifest does not match the packed application.')
    core = read('converted-core-validation.json')
    manifest = read('app-resources/c-resources.json')
    if core['mz_sha256'] != manifest['mz_sha256']:
        raise SystemExit('Converted-core report is stale; execute the current C16 core first.')
    reports = {
        'native_bridge': 'native-bridge-validation.json',
        'native_full_imports': 'native-import-validation.json',
        'native_full_imports_poisoned': 'native-import-poison-validation.json',
        'native_keyboard_volatile_ABI': 'native-key-ABI-validation.json',
        'native_direction_ABI': 'native-direction-validation.json',
        'native_heap_pressure': 'native-heap-pressure-validation.json',
        'native_callback_lifetime': 'native-callback-lifetime-validation.json',
        'native_enhanced': 'native-enhanced-validation.json',
    }
    status = {
        'format_version': 2,
        'working_host_tools': old['working_host_tools'],
        'native_kernel_probe': old['native_kernel_probe'],
        'native_C_core': core,
        'native_process_layout': {name: native_layout[name] for name in
                                  ['data_size', 'stack_size', 'native_globals',
                                   'bridge_code_bytes', 'c_code_bytes', 'c_data_bytes']},
        'selected_runtime_members': read('c16-runtime/selected-members.json'),
        'multi_frame_conversion': read('multiframe-validation.json'),
        'host_integration': read('host-integration-validation.json'),
        'host_address_undefined_sanitizers': read('host-integration-sanitizer-validation.json'),
    }
    for label in ('host_integration', 'host_address_undefined_sanitizers'):
        for report in status[label]:
            if report['returncode'] or not report.get('sources_sha256'):
                raise SystemExit(label + ' lacks successful frozen-source evidence.')
            for source, expected in report['sources_sha256'].items():
                if digest(WORKSPACE / source) != expected:
                    raise SystemExit(label + ' is stale for ' + source)
    for label, filename in reports.items():
        report = read(filename)
        if report['native_geode_sha256'] != native_hash or report['c_mz_sha256'] != core['mz_sha256']:
            raise SystemExit(filename + ' is stale; run it against the final packed application.')
        status[label] = report
    (HERE / 'TOOLCHAIN-STATUS.json').write_text(json.dumps(status, indent=2) + '\n')

    names = [
        'TOOLCHAIN.md', 'TOOLCHAIN-STATUS.json', 'SOURCE-PACKAGE.md',
        'pcgeos-gcc32.patch', 'gcc32-source-fixes.patch', 'build_gcc32.py',
        'link_gcc32.py', 'esp', 'glue', 'compile_c16.py', 'link_c16.py',
        'build_core.py', 'build_host_tests.py', 'refresh_app_reports.py', 'mz_to_geos.py',
        'prepare_c16_runtime.py', 'fetch_lib286.py', 'watcom-release.json',
        'refresh_release_metadata.py', 'test_converted_core.py',
        'test_native_bridge.py', 'test_native_imports.py',
        'test_native_key_abi.py', 'test_native_direction.py', 'test_native_heap_pressure.py',
        'test_native_callback_lifetime.py',
        'test_native_enhanced.py', 'test_multiframe.py',
        'converted-core-validation.json', 'native-bridge-validation.json',
        'native-import-validation.json', 'native-import-poison-validation.json',
        'native-key-ABI-validation.json', 'native-direction-validation.json',
        'native-heap-pressure-validation.json', 'native-enhanced-validation.json',
        'native-callback-lifetime-validation.json',
        'multiframe-validation.json', 'host-integration-validation.json',
        'host-integration-sanitizer-validation.json',
        'multiframe-proof/multi.asm', 'fixtures/native-export742.WQ1',
        'c16-runtime/minimal.asm', 'c16-runtime/selected-members.json',
        'licenses/OpenWatcom.txt', 'licenses/PCGEOS-Apache-2.0.txt',
    ]
    runtime = ['fdmath.obj', 'memset.obj', 'minimal.obj']
    runtime += [row['object'] for row in status['selected_runtime_members']]
    names += ['c16-runtime/' + name for name in runtime]
    rows = []
    for name in names:
        path = HERE / name
        kind = 'authored_or_validation'
        if name.startswith('licenses/'):
            kind = 'third_party_license'
        elif name.startswith('c16-runtime/') and name.endswith('.obj'):
            kind = 'cached_freestanding_runtime_object'
        elif name.startswith('fixtures/'):
            kind = 'native_import_regression'
        rows.append({'path': path.relative_to(WORKSPACE).as_posix(),
                     'bytes': path.stat().st_size, 'sha256': digest(path), 'kind': kind})
    curated = {
        'scope': 'Curated toolchain portion; app/engine/WQ/chart/EPS/native sources packaged separately',
        'files': rows,
        'exclude': ['source/', 'sysroot/', 'packages/', 'watcom286/', 'python-deps/',
                    'build-gcc32/', 'app-objects/', 'app-resources/', 'host-tests/',
                    'multiframe-proof/*.obj', 'multiframe-proof/*.exe',
                    'multiframe-proof/*.map', 'multiframe-proof/*.lnk',
                    'proof/geos.geo', 'proof/geos.ldf'],
        'external_inputs': 'See SOURCE-PACKAGE.md',
        'runtime_license': 'licenses/OpenWatcom.txt',
        'tested_native_sha256': native_hash,
        'tested_C_mz_sha256': core['mz_sha256'],
    }
    (HERE / 'source-package-manifest.json').write_text(json.dumps(curated, indent=2) + '\n')
    print('Recorded', len(rows), 'curated files,', sum(row['bytes'] for row in rows),
          'bytes; native', native_hash, 'C', core['mz_sha256'])


if __name__ == '__main__':
    main()
