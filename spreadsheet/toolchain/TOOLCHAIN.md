# Native 1.x spreadsheet toolchain

This directory records a working build route. It supersedes the earlier PM
investigation's failed Watcom-hosted ESP/Glue experiment. It does not itself
claim that the spreadsheet's native GUI has passed runtime testing.

## Working host tools

`esp` and `glue` are launchers for the locally built ELF32 tools. They run
through the existing `qemu-i386-static` with an isolated 32-bit glibc sysroot.
No system packages or host configuration were changed.

The source base is PC/GEOS commit
`caa9b436a7e870ca405c68c0a1ac1091f929f2a1`. GNU C 13 with `-m32` built all 98
selected utility, compatibility, assembler and linker C sources. The build
uses `-fgnu89-inline`, `-fcommon`, the Linux compatibility selection, and
explicit local headers/libraries. `pcgeos-gcc32.patch` is the complete patch
against that source commit; `gcc32-source-fixes.patch` is an incremental record
from the prior experiment. The native kernel-library marking repair remains
necessary for `-G 1` and kernel protocol 622.3. `SOURCE-PACKAGE.md` records the
external input layout and `source-package-manifest.json` lists curated files.

The isolated sysroot was extracted from official Ubuntu packages:

- `libc6-i386_2.39-0ubuntu8.9_amd64.deb`
- `libc6-dev-i386_2.39-0ubuntu8.9_amd64.deb`
- `lib32gcc-13-dev_13.3.0-6ubuntu2~24.04.1_amd64.deb`

The tested code-generation steps were:

1. ESP assembled a genuine 16-bit VM object.
2. Glue emitted a DOS MZ containing exactly `B8 34 12 CB` for the probe's
   `mov ax,1234h; retf` code.
3. Glue `-G 1` emitted `proof/tiny-kernel.geo`, which the independent native
   parser accepts as a 1.x geode requiring kernel 622.3.
4. That geode contains a native kernel `FAR_PTR` relocation to ordinal 159
   (decimal, `0x009F`), not a later imported `geos` call convention.

The `proof/geos.geo` and `proof/geos.ldf` files are **link-definition fixtures**,
not replacements for the user's kernel. They must never be installed into an
Ensemble runtime.

## Freestanding 16-bit C

The spreadsheet's portable C modules are compiled by Open Watcom's 16-bit
compiler with:

```text
-ml -zu -ecc -fpc -s -os
-dSHEET_NO_LIBM
-dSHEET_MAX_EVAL_DEPTH=12
-dSHEET_MAX_PARSE_DEPTH=16
```

The large model provides far data and function pointers. `-zu` permits the
native process stack segment to differ from the C data segment. Public APIs
use far C calling conventions; the native bridge pushes parameters right to
left and cleans the stack after the call. Far pointers are four bytes, offset
then segment in memory; pushing them right to left means segment then offset.
Integer returns use AX, and far pointer returns use DX:AX. Watcom floating and
structure returns use compiler scratch data conventions; the native bridge
therefore calls the controller's integer/void APIs instead.

No DOS startup is linked. The MZ is a convenient linker container and must
not be launched as a DOS application. WLINK's `stack segment not found`
warning is expected because the native GEOS thread supplies the stack.

`c16-runtime/selected-members.json` lists the exact isolated Open Watcom
memory/string/integer/float helper objects. Unrestricted `clibl.lib` is not
linked, because it would pull DOS startup and floating-point initialization.
`fdmath.obj` supplies software double arithmetic. `minimal.asm` supplies fixed
zero FPU flags and error returns: underflow becomes zero, overflow/division
errors become IEEE infinity, which the formula engine rejects as a numeric
error. The hardware-only division branch is unreachable while the FPU flag
remains zero. The executable tests explicitly reject executed x87 instructions
and DOS/BIOS interrupts.

The runtime objects came from Open Watcom's official `2020-12-01-Build`
snapshot. Its license is included at `licenses/OpenWatcom.txt`.

## Conversion into native resources

`mz_to_geos.py` converts the freestanding MZ and its WLINK map into fixed
native resources:

- Resource 11: first fixed, read-only C code frame (`0x0A80`).
- Resource 12: fixed, writable C data (`0x0080`).
- Resource 13: reserved for the native document object, outside this converter.
- Resources 14 onward: additional fixed, read-only code frames (`0x0A80`).

Every MZ segment relocation becomes a native resource `SEGMENT` fixup
(`info=0x22`). The converter retains each frame's leading paragraph offset,
including nonzero code-frame offsets, and zero-fills uninitialized data.
WLINK `PACKCODE=60000` leaves room for paragraph padding within the native
resource limit. The converter resolves ownership from the actual linear
segment spans, then retains the linker's original offset within the owning
frame. It rejects unsupported frame aliases, overlaps and oversized resources.

`convert()` returns payload bytes, native allocation flags, relocation
dictionaries and public symbol addresses. The native scaffold packer appends
these resources and resolves its far-call placeholders from that symbol map.
The native process keeps its original data/class/stack resource. Only the
bridge changes DS to C data around calls, and callbacks restore C DS before
returning.

To rebuild the current C core:

```text
python3 spreadsheet/toolchain/build_core.py
```

The enhanced build compiles ten modules, listed in `build_core.py`, with code
across R11/R14 and data in R12. `TOOLCHAIN-STATUS.json` records exact sizes,
relocation counts, native stack allocation and tested core hashes.
`app_state_bytes()` reports a separate heap state block. Undo, clipboard and
EPS buffers use additional individual heap blocks below 60 KB. The source
and link map remain the authority if the
controller changes; the native builder resolves each exported function's
resource and offset from the generated manifest.

The native assembly bridge R2 must also be fixed (`0x0A80`). Its OpenApp code
stores physical CS values in the Host/Painter far callback records. Bouncer's
inherited movable code flags (`0x0A72`) do not provide that lifetime guarantee.
If the bridge moves, native method dispatch can reach its new address while
the C state's older AllocateCB/other callback pointers still target its old
address. The native builder therefore passes explicit fixed code flags, and
the test loader rejects movable callback owners before running a scenario.

`test_native_callback_lifetime.py` demonstrates this distinction with a
negative control that forcibly moves R2 after initialization. The next Copy
reaches the stale AllocateCB, matching the failure location isolated by native
phase markers. Its positive test verifies all eight published callbacks belong
to fixed R2, then performs heap churn, Copy and native Save/Read. This models
the pointer-lifetime failure directly; actual GEOS compaction/reactivation
remains a separate runtime acceptance check.

Native bridge fixups use assembler labels for each kernel/UI far-call operand,
C resource segment and data-segment immediate. ESP/Glue resolves an appended
fixup table, which the packer validates and removes from the executable bytes.
This replaced a byte-pattern scan after a new instruction shifted a near-call
displacement to contain 0x9a before an unrelated `mov ax,0xffff`. The scan
mistook those bytes for a kernel far call; the emulator loader rejected the
resulting invalid ordinal. Labels identify the actual operands independently
of instruction values or layout.

`test_multiframe.py` independently links a 96 KB, three-frame assembly probe
and converts it to R11/R14/R15 with data in R12. Actual execution calls R14
through a far pointer in data and calls R15 directly. Its second and third
code frames start at nonzero offsets 14 and 2. The 13-instruction execution
returns AX=0x357E with SS different from DS. This catches relocation errors
that a single-frame application cannot exercise.

## Executed C-core verification

`test_converted_core.py` loads the converted resources at unrelated real-mode
segments, applies their native segment relocations, and executes the actual
16-bit code in Unicorn. SS differs from DS. It performs initialization,
formula evaluation, controller character input and Enter, and numeric/error
cases. `converted-core-validation.json` records the exact tested MZ hash.

The enhanced-core report records its instruction count and checks:

- SUM and dependent recalculation, including an edit through controller APIs.
- Division by zero, numeric overflow, negative square root and cycle errors.
- Integer powers, ROUND, MOD, square root, lazy IF and negative fractions.
- No executed x87 instructions or DOS/BIOS interrupts.

Native mode uses `SHEET_NO_LIBM`: fractional powers such as `2^0.5` return
`#NUM!`; `SQRT(2)` remains available. This limit must be described in the app's
help rather than implying unrestricted power-function support.

## Executed native bridge verification

`test_native_bridge.py` loads the actual packed application resources and
executes native process methods, the C core, and native callback adapters.
It provides bounded native kernel mocks for allocation, object-message,
graphics and file calls. Globals and stack boundaries come from the generated
`GEOSHEET.json` manifest. A poison-on-free heap supports simultaneous state,
clipboard, Undo and EPS allocations. This verifies bridge instructions and far ABI;
real GEOS window/dialog and file-system behavior requires the separate native
DOSBox runtime tests. The report explicitly marks mocked calls.

`native-bridge-validation.json` records the tested native geode and C hashes.
The report records its exact instruction count and verifies native initialization and close, keyboard-driven
cell/formula entry, grid text, pointer chart selection and color primitives,
GSS save/load including the saved chart range, WQ1 export/reimport, failed-open
preservation, rejection of an unsupported WQ1 save before FileTruncate, and
native Close/New input gating. It uses the actual C3/C4 mouse method IDs.
Save125 and Save129 receive deliberately unrelated CX/DX values; the filename
query must still target the document optr established by New/Read. ES is also
poisoned after allocation, seek, truncate and bounds calls to check that state
bridges establish their native DGroup alias explicitly.
Printable and Backspace edits are tested before Enter: each notifies the native
document controller with4208 while the committed cell retains its old value;
DocWrite then commits and saves the pending edit. The report records29 such
dirty notifications across its complete scenario. The expose regression
retains the first main window if a later expose supplies a different window;
only a matching ViewClosed clears the cached window.
`test_native_imports.py` additionally imports the complete 648-byte DEMO and
the 742-byte file exported by the real native application, plus the 2,442-byte
Lotus 0406 fixture KSSUB.WK1 and styled native v2 SHOWCASE.GSS, with native
Close/New between imports. Its verified
formulas, literal labels, maximum-length text and sparse cells are recorded in
`native-import-validation.json`. Changing C4 in the WK1 fixture changes the
live N3/O3 formulas to zero. The imports observed 12,524 bytes of process
stack use excluding native kernel/UI execution. The process allocation was
raised to 32 KiB to allow room for the real kernel, UI, font and file-driver
calls that these mocks do not execute.
All four imports also pass when mocked file calls poison AX/BX/DX/ES and
allocation poisons ES while retaining required native return values. The
result is recorded in `native-import-poison-validation.json`; no unsupported
BX/ES callee-save assumption is needed by the C callbacks.

`test_native_key_abi.py` lets the actual C `app_input_enabled` helper execute,
then poisons volatile BX/CX/DX/ES on its return while retaining the real AX
result. Seven such helper returns exercise printable input, Enter, Home,
Backspace and key release. This verifies the native method preserves its
input registers across the C call.

`test_native_direction.py` sets DF after mocked graphics, file, heap and VM
returns while retaining required output registers and carry. The real native
bridge direction helper records set DF and clears it at C boundaries without
changing registers or carry. The test checks every observed public C entry,
successful graphics Copy and GSS Save/Read, plus forced FileRead/FileWrite
carry failures and allocation failure. Its report records poison events,
native repairs, forward C entries and executed instruction counts.
It verifies the native boundary repair; it does not itself
establish that a real-kernel failure was caused by DF.

`test_native_heap_pressure.py` bounds ordinary heap availability to 1,024
bytes beyond the initial app state. Single-cell Copy must fit in that space.
The compact native clipboard allocates 184 bytes for the tested numeric A1,
compared with the earlier full-sheet clipboard's 45,842 bytes. Optional locked
allocations use CX=4050h so the kernel may return carry on exhaustion; only
the initial required app-state allocation retains CX=6050h and NO_ERR.
Full Undo and replacement Copy must report failure while retaining the sheet
and old clipboard; after New and relieved memory pressure, Paste must still
recover the previous copied value. The mock rejects a simulated graceful
failure if a request uses NO_ERR, enforcing the native callback's fallible
locked allocation flags. Initial required app-state allocation may retain
NO_ERR. This test exercises the actual C and native adapter, while the OS
allocator remains a mock.

`test_native_enhanced.py` executes all seven chart commands, range entry,
pending Cut, reference-adjusting Paste, Undo, clipboard survival across New,
currency formatting and native font changes. The painter's optional fourth
callback makes the structure 20 bytes. It verifies portable bold/italic/
underline map to native style bits 0x20/0x10/0x01 and records actual native
font/style calls. Portable font zero maps to native Berkeley 0202h;
chart title/label callbacks retain their requested 12/9-point sizes and styles.
Chart-view Cut preserves source cells.
The BAR/SCATTER checks also execute 2,400-valued data through the C16 chart
code and verify the maximum numeric tick's seven-pixel-per-character bound
fits within the 640-pixel canvas. The chart module's separate host regression
covers the minimum 220-pixel canvas and signed coordinate limits.

The enhanced harness models the original UI-library calls 135/127, VM
allocation/locking, and graphics-string creation/end/destruction. It validates
the native 121-byte clipboard transfer header, dimensions, unlocked header,
retained graphics block and recording operations. This checks the actual
bridge's GrSetTextMode prologue: set mask zero and reset mask 0x0e precede
recorded text, preserve unrelated mode bits and establish top reference
independently of the paste target's text state. It does not model raster text
clipping in a real target document. Recording begins in deliberately non-COPY,
empty-mask mock states. Before each recorded primitive, the test requires the
native prologue to establish COPY mix (K343, AL1), solid line/area/text masks
(K347/K356/K360, AL0x19), and one-unit line width (K349, AX1). In this 1.x
contract line width is a word in AX; DX/BX are unrelated. The prologue must
also be present in the retained recording. This also checks the actual
bridge's native graphics clipboard contract; real cross-application paste
requires the separate DOSBox/GeoDraw acceptance test. Both supplied BGI EPS
documents render through the native painter, copy through VM graphics, and
reject editing/Save/SaveAs before any file truncation. Closing the app releases
ordinary heap blocks while the clipboard manager owns registered VM blocks.

`build_host_tests.py` builds both C89 integration programs with the same ten
native source files and depth limits. `host-integration-validation.json`
records the complete commands, check counts and allocation/release balances.
`host-integration-sanitizer-validation.json` records the matching address/
undefined-sanitizer runs and exact source hashes. This workspace disables
LeakSanitizer because its `/proc` inspection is unavailable; balanced explicit
allocation/release counters remain checked.
These complement rather than replace actual C16 execution.

This regression found a native-only compiler error before release. For the
39,430-byte `Sheet` structure assignment, this Watcom snapshot emitted
`mov cx,0xCD03; rep movsw` (104,454 bytes) instead of 0x4D03 words, overwriting
callback pointers and jumping to segment zero during load. Explicit `memcpy`
for the transactional commit produces the correct copy and passes the complete
bridge roundtrip. Retain those explicit copies when editing the controller.

The final save-lifecycle review compared the supplied Notepad's actual 1.x
process methods. Only New123 (R2:00F6) and Read124 (020C) store the CX:DX
document optr. Write125 (0405) and Save129 (03F6) both invoke the internal
writer at0446 without rebinding it. The bridge now follows that distinction;
Save arguments cannot replace its bound document. Notepad's Save129 wrapper
also confirms the BP-to-BX file handle and kernel84 commit sequence. Its
Close12C/12D path at041D permits BX/SI/DI destruction, so importing a different
C compiler's callee-save convention would not explain the native lifecycle
failure. The updated exact native application also reestablishes ES after
FilePos before accessing native state. Real DOSBox Save/Close/Open verification
is recorded separately by the runtime tests.
