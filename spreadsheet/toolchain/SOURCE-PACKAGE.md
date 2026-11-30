# Reproducing the native toolchain

The release source should include the authored files listed in
`source-package-manifest.json`. The large compiler downloads, Ubuntu sysroot,
PC/GEOS checkout, Python package cache, and intermediate SDK experiments are
development dependencies and need not be shipped in the application archive.

## Required external inputs

Python 3 runs the build scripts. Optional icon regeneration also requires
Pillow (`PIL.Image`) to write artwork previews. The supplied prebuilt icon
resources allow a core/bridge rebuild without regenerating icons.

1. PC/GEOS source at commit
   `caa9b436a7e870ca405c68c0a1ac1091f929f2a1` from
   <https://github.com/bluewaysw/pcgeos>. Copy its `Tools` directory to
   `spreadsheet/toolchain/source/Tools`. Normalize CRLF to LF in the copied
   text sources, then apply `pcgeos-gcc32.patch` from that copied root's parent
   with `patch -p1`. This complete patch is relative to that source commit;
   `gcc32-source-fixes.patch` is only the older experiment's incremental record.
   The source repository's Apache 2.0 license is copied at
   `licenses/PCGEOS-Apache-2.0.txt` for the included tool patches.
2. Open Watcom's official 2020-12-01 snapshot:
   <https://github.com/open-watcom/open-watcom-v2/releases/download/2020-12-01-Build/ow-snapshot.tar.gz>.
   Place its `binl` and `h` directories under
   `pm-backport/toolchain-research/watcom`. Place `lib286` under
   `spreadsheet/toolchain/watcom286`. `fetch_lib286.py` performs the latter
   extraction using the included release metadata. The needed Linux programs
   are `wcc`, `wasm`, `wlink`, and `wlib`. Retain `licenses/OpenWatcom.txt` when
   distributing the linked application's runtime helper code.
3. A static 32-bit x86 QEMU user emulator at
   `pm-backport/toolchain-research/qemu-i386-static`. It runs the ELF32 Watcom
   tools without installing system packages. On a host that directly runs
   these ELF32 tools, the scripts can instead invoke the tools directly.
4. GNU C 13 with 32-bit compilation support. This workspace used an isolated
   `spreadsheet/toolchain/sysroot` extracted from the official Ubuntu packages
   `libc6-i386_2.39-0ubuntu8.9_amd64.deb`,
   `libc6-dev-i386_2.39-0ubuntu8.9_amd64.deb`, and
   `lib32gcc-13-dev_13.3.0-6ubuntu2~24.04.1_amd64.deb`.
   `build_gcc32.py` and `link_gcc32.py` record all actual compile/link flags.
   A normal GCC multilib installation can use its system headers/libraries
   after adapting the sysroot paths.
5. The user's supplied Geoworks Pro/Ensemble 1.2 `GWSVGA` directory at
   `pm-backport/target-original/GWSVGA`. The packer reads
   `WORLD/EXTRAS/BOUNCE.GEO` as the exact 1.x process/object/resource template.
   Its required SHA256 is
   `698aa8a78568bccbea7b81709a9777e4bc34cdff0de03418f8f9f5789bf83393`.
   This is a user's runtime input, not part of the application's authored
   source. The packer also uses `pm-backport/native-binary/inspect_geodes.py`;
   include that parser in the source package or adapt its import path.

The native packer additionally needs the generated exact 1.x object resource
payloads under `spreadsheet/native/objects/document-process-scaffold`, the
object-resource builder sources, and `spreadsheet/native/build_native_scaffold.py`,
`build_bridge.py`, and `bridge.asm.in`. Include those outputs and sources as
described in the native directory's documentation. They are application inputs,
not the system's modern GEOS `.ldf` files.

## Build sequence

From the workspace root, with those inputs laid out as above:

```
python3 spreadsheet/toolchain/build_gcc32.py
python3 spreadsheet/toolchain/link_gcc32.py
python3 spreadsheet/toolchain/prepare_c16_runtime.py
python3 spreadsheet/toolchain/build_core.py
python3 spreadsheet/native/build_bridge.py
```

`build_core.py` compiles ten modules: `sheet.c`, `sheet_edit.c`, `wq1.c`,
`wq1_formula.c`, `chart.c`, `chart_sheet.c`, `native_file.c`, `app.c`,
`app_edit.c`, and `eps.c`. It links a freestanding MZ container and converts
it to native fixed resources. WLINK `PACKCODE=60000` limits individual code
frames. R11 contains the first code frame, R12 contains C data, R13 remains
reserved for the native document object, and additional code frames use R14
onward. The enhanced release uses two code resources; exact payload sizes
and relocation counts are recorded in `TOOLCHAIN-STATUS.json` for the tested
candidate.
The link input list comes from the same `SOURCES` list; unrelated stale object
files in the intermediate output directory are excluded.
`build_bridge.py` reads the resulting manifest each time. Every C rebuild
requires a bridge rebuild because function offsets can change. The final
application is `spreadsheet/native/GEOSHEET.GEO`; the MZ is only a development
container and is not the user's program.

Do not replace the explicit `memcpy` calls that commit a loaded `Sheet` with
large structure assignments. The tested Watcom snapshot generated an incorrect
signed word count for the 39,430-byte `Sheet` assignment, copying 104,454 bytes
and destroying native callback pointers. The bridge execution regression caught
this native-only compiler issue; explicit `memcpy` avoids it.

## Independent execution checks

Install Unicorn 2.1.4 into a local Python environment, then run:

```
PYTHONPATH=spreadsheet/toolchain/python-deps python3 spreadsheet/toolchain/test_converted_core.py
PYTHONPATH=spreadsheet/toolchain/python-deps python3 spreadsheet/toolchain/test_multiframe.py
PYTHONPATH=spreadsheet/toolchain/python-deps python3 spreadsheet/toolchain/test_native_bridge.py
PYTHONPATH=spreadsheet/toolchain/python-deps python3 spreadsheet/toolchain/test_native_key_abi.py
PYTHONPATH=spreadsheet/toolchain/python-deps python3 spreadsheet/toolchain/test_native_direction.py
PYTHONPATH=spreadsheet/toolchain/python-deps python3 spreadsheet/toolchain/test_native_heap_pressure.py
PYTHONPATH=spreadsheet/toolchain/python-deps python3 spreadsheet/toolchain/test_native_callback_lifetime.py
PYTHONPATH=spreadsheet/toolchain/python-deps python3 spreadsheet/toolchain/test_native_enhanced.py
PYTHONPATH=spreadsheet/toolchain/python-deps python3 spreadsheet/toolchain/test_native_imports.py
PYTHONPATH=spreadsheet/toolchain/python-deps python3 spreadsheet/toolchain/test_native_imports.py --poison-kernel-volatile
python3 spreadsheet/toolchain/build_host_tests.py
python3 spreadsheet/toolchain/build_host_tests.py --sanitize
python3 spreadsheet/toolchain/refresh_app_reports.py
```

The converted-core check executes actual 16-bit C with SS different from DS.
The multi-frame proof links 96 KB of assembly and executes far calls across
three native code resources, including a far code pointer held in data.
The native checks execute the packed method bridge, C code, and callback
adapters with recorded kernel graphics, file, UI-library and VM-clipboard
mocks. Their reports explicitly identify the mocks. These are separate from
DOSBox testing of the real GEOS UI/kernel and real GeoDraw clipboard paste.
These checks require no DOS startup, DOS interrupts, or executed x87 operations.
The full-import check uses the codec's `examples/DEMO.WQ1`, its actual Lotus
0406 fixture `tests/wk1-fixtures/KSSUB.WK1`, the styled native v2 workbook
`spreadsheet/examples/SHOWCASE.GSS`, and the recorded real-native
export in `toolchain/fixtures/native-export742.WQ1` (SHA256
`3c5146dfdcc166d86f14407578d00859a7664b3391464aec12d9e01a0ecd4d83`).
Its optional `--poison-kernel-volatile` mode also changes AX/BX/DX/ES after
mocked file reads and ES after allocation, while retaining required kernel
return values. All four full imports pass this independent callback ABI
check. The native keyboard check also poisons BX/CX/DX/ES after the real
`app_input_enabled` helper returns while preserving its actual AX result.
The direction test sets DF after mocked graphics, file, heap and VM calls,
executes the real native direction repair, and checks that observed C entries
have DF clear. Native counters record the repairs. Read/write/allocation
carry errors remain failures in this mode.
The heap-pressure check permits only 1,024 extra ordinary heap bytes after
the app state. Copying A1 must fit that budget; full Undo and replacement Copy
failures must preserve the workbook and existing clipboard. These are bounded
allocator mocks, separate from conventional-memory testing in real GEOS.
The callback-lifetime check also requires native bridge R2 to be FIXED. It
demonstrates a stale AllocateCB in a negative control that forcibly moves R2
after OpenApp cached its physical CS, then checks fixed-owner callbacks during
heap churn, Copy and Save/Read. This is controlled relocation in the emulator,
not execution of the real GEOS compactor.

The enhanced test reads the user's supplied `BALANCE.EPS` and `BUDGET.EPS`
from `GWSVGA/DOCUMENT/QUATTRO`. These are external test inputs and are not
redistributed by this toolchain manifest. It tests seven chart kinds, editing,
Undo, native font callbacks, native VM graphics recording with an explicit
top-reference text-mode prologue plus COPY/solid-mask/unit-width attributes,
and read-only EPS
save guards. The host recipe builds both application test programs from the
same ten C files used by the native build.
Its reports record the compiled source/header hashes. AddressSanitizer and
UndefinedBehaviorSanitizer run with leak scanning disabled by the test-only
`__lsan_is_turned_off` hook in `spreadsheet/wq1/tests/sanitizer_config.c`,
because LeakSanitizer cannot inspect `/proc` in this restricted workspace.
The test harness independently checks allocation/release balances. The hook
is not compiled into the native application.

`prepare_c16_runtime.py` regenerates 21 freestanding runtime objects. The
curated source package retains these small cached objects and their Open
Watcom license; `strncmp` and `strstr` are needed by the EPS reader. It omits
compiler downloads, generated MZ files, intermediate objects, Python packages
and complete upstream checkouts. After testing a frozen candidate, run
`refresh_release_metadata.py` to refresh validation summaries and curated
file hashes. A native rebuild is necessary whenever C symbol offsets change.
