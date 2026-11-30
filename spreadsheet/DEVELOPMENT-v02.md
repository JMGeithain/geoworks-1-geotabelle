# GeoSheet 0.2 implementation record

This is an incremental native PC/GEOS 1.x application. It reuses selected
GeoCalc source algorithms and artwork and adapts the supplied Quattro Pro
Viewer's native clipboard protocol and control layouts. It does not load a
GEOS 2.x GeoCalc geode into the 1.x kernel.

## Inputs and comparison

The target is the supplied GeoWorks Pro 1.2.8.2 installation, kernel protocol
622.3 and UI protocol 693.0. The unchanged VIEWER.GEO input has SHA-256
3d433a39c455a9cea242763dad0e3f681b4196fb7b1a75a08ca47e1aa8aa4a30.
The previous 0.1 native application is recorded in baseline-v01/BASELINE.json;
its SHA-256 begins bace1ffadc546304.

The PC/GEOS source is pinned to
[caa9b436a7e870ca405c68c0a1ac1091f929f2a1](https://github.com/bluewaysw/pcgeos/tree/caa9b436a7e870ca405c68c0a1ac1091f929f2a1).
`upstream/geocalc/UPSTREAM-MANIFEST.json` records the original source/artwork
files, and `PORT-MANIFEST.json` identifies the routines translated into linked
C code. Those originals, their Apache-2.0 license, and notices accompany the
source. Merely inspected routines are distinguished from executed ports.

The Viewer was inventoried both by disassembling its native resources and
by opening its menus and dialogs in the unchanged runtime. The evidence is
`runtime/VIEWER-FEATURE-MATRIX.md`, `VIEWER-INVENTORY.json`, and the selected
screenshots. `viewer-research/analyze_viewer.py` records the binary parsing;
the resource disassemblies and `clipboard-abi.md` give the recovered calls.
The executable header identifies its process class at R1:0040; export 0 at
R1:00CA is the application class, a different object.

The actual Viewer reads worksheets and separate EPS graphs. Its New/Open
and Edit Spreadsheet operations invoke DOS Quattro Pro; they are not native
spreadsheet editing. It has no native Save or Print command. GeoSheet's
editable cells, recalculation, saves, and graph generation are additional
functionality. A same-named EPS file is a separate input, not graph metadata
embedded in WQ1.

## Reuse and the 1.x boundary

| Component | Reused implementation | 1.x adaptation |
| --- | --- | --- |
| Paste bounds and repeat shapes | GeoCalc PasteCheckOffEdge/PasteCheckShapeCompatibility | Sparse bounded Sheet and external heap clipboard |
| Relative references | AdjustForRelativeReference and FormatCellReference steps | Textual A1 references, preserved `$` markers and quoted strings |
| Charts | GeoCalc grouped-position, paired-X scatter, area closure, and cumulative pie-angle algorithms | C89 renderer using native GEOS drawing callbacks |
| Application and chart icons | Pinned GeoCalc UI artwork | 1.x moniker wrappers and color/mono/CGA resource families |
| Toolbar, menus and dialogs | Native 1.x object/control layouts | Actions target the new process and its calculation controller |
| GEOS graphics clipboard | Viewer VM/GString transfer sequence | New selection/chart renderer supplies the GString; original native protocol is retained |
| Quattro EPS | Recovered BGI operator meanings and the supplied EPS prologues | Bounded C path/text decoder; native line/fill/text/font output |

Later Spreadsheet, Parse, Chart and GeoCalc libraries have later imports,
class records and message contracts. Direct relinking would require a much
larger library/kernel port. The selected algorithms were translated with
explicit provenance, while the UI and graphics services stay native to the
supplied 1.x system. The Viewer itself has 37 resources and coupled private
sheet/graph/model classes; its entire process is not a drop-in superclass
for an editable workbook.

## Native bridge and clipboard

The program is a real GEOS geode using native menus, triggers, file dialogs,
windows and drawing services. Watcom compiles the calculation/controller
code in the large memory model with far pointers. The native wrappers obey
the C calling convention with SS different from DS. The AppState and large
clipboard/undo/EPS blocks live in separate locked heap allocations, outside
the process's 32 KiB thread stack. The measured converted-code/bridge peak
was 12,524 bytes; that measurement excludes the real UI, filesystem and font
drivers, so the native process reserves additional stack space.

The recovered clipboard protocol creates a VM-backed graphics string, draws
the selected worksheet or graph into it, finishes the GString, and registers
a native graphics transfer item. The 1.x UI/kernel ordinals and 121B transfer
header layout are recorded in `viewer-research/clipboard-abi.md`. This is
separate from the internal cell clipboard, which preserves formulas and
formats and relocates relative references on paste. Native clipboard output
is graphics for use in GeoWrite/GeoDraw, not a system-wide editable cell
interchange format.

Actual paste testing exposed an inherited graphics-state difference: the
same 20-point-high blue heading pasted with complete text in GeoDraw but
clipped text in GeoWrite. The recording state's default top reference was
not itself in the GString, so replay inherited the destination's baseline
mode. Clipboard recording now explicitly calls native kernel363 with AX0E00
to clear baseline, bottom and accent reference bits. Native recording emits
opcode43 with those masks even when the source already uses top reference.
Coordinates and the destination placement transform remain intact. The
recovered instructions are recorded in the native boundary audits.

A later full-table paste showed complete fills/borders in GeoWrite but only
text in GeoDraw, where the previous selection had different drawing masks.
The recording prologue therefore also sets native solid line/area/text masks
(AL19 through kernel347/356/360), unit line width (AX1 through kernel349),
and copy mixing (AL1 through kernel343). These are the supplied QEPS
renderer’s native values. They make the portable painter's opaque fills and
solid lines explicit without resetting the destination's placement transform.
`native/readonly-dialog-audit/OTHER-GRAPHICS-DEFAULTS.txt` retains the primary
instruction evidence; current execution tests seed conflicting attributes
and check the recorded prologue.

The window handlers follow the original Bounce lifecycle: its
exposure handler at R2:00CD records CX only when its cached view window is
empty and thereafter draws using that stored window. Matching that original
sequence retains the established view until its matching close notification.
The new C
input gate also requires explicit preservation of the incoming keyboard CX/DX
across its C call. Main-menu accelerators are distinct: File Alt+F, Format
Alt+O and Font Alt+N.

The assembly-to-C boundaries explicitly clear the direction flag. Stress
tests deliberately return from mocked native services with DF set and check
that C string operations still run forward. Native filename scanning has
its own guard after the document-controller call. These tests establish the
boundary behavior; they do not establish that DF caused a particular real
runtime failure. Pointer events repaint only after the controller actually
invalidates the view, so movement inside the same cell does not repeatedly
redraw the complete worksheet.

The toolbar and extended menus exhaust the enlarged 71-method process table.
DGroup locations are recorded in GEOSHEET.json; tests must read the manifest
rather than assuming the original 0.1 global addresses. ChartPainter now has
an optional native font/style callback. Its portable bold/italic/underline
bits are translated to native text-style bits, and the source font family
IDs are mapped to fonts actually installed in the supplied runtime.
The chart painter's portable default-font value, zero, maps explicitly to
the installed Berkeley ID 0202. The native missing-font fallback otherwise
substitutes both the system font and its point size, losing the chart's
requested 9- or 12-point size. The recovered native call chain is retained in
`native/readonly-dialog-audit/FONT-ZERO.txt`.

The native bridge resource must also be fixed. The original Bouncer template
marked R2 movable (0A72), while OpenApp placed real CS:offset callback addresses
in the C host and painter tables. Those addresses outlived the native method
call that initially locked R2. The first Open could work, while a later Open
after switching applications stopped inside C before returning from its host
callbacks. The private DocRead probe distinguished that point from repainting
and dialog enabling. The production bridge now uses R2 flags 0A80
(FIXED, CODE, READONLY), matching the lifetime required by those addresses.
The earlier instruction-emulator mocks used stationary resource segments and
did not exercise this relocation hazard; a structural regression now checks
the fixed-resource requirement.

Failed Read callbacks also clear their saved document binding. The native
framework's failure cleanup sends process message zero rather than the
ordinary Close callback, so leaving that binding populated could retain a
reference to a rejected model. This correction is separate from the C
loader's preservation of its old workbook on parse failure.

## Files and memory integrity

The WQ1 codec now retains its column widths, hidden-column bitmap, WINDOW
and margin data and label alignment, in addition to cells, supported
formulas, number formats and opaque cached formula tokens. These are not
claims of complete Quattro Pro formatting or chart-record support.

Native GSS version 2 stores eight appearance bytes per cell, the WQ1 display
metadata, workbook font/size/border preferences, generated chart settings,
and page-copy geometry. The loader still accepts version 1. All bytes are
written explicitly; C structure padding is never the file format. Loading
uses a temporary workbook, and a failed read/validation does not commit a
partial C model. Native document-controller replacement behavior remains a
separate integration boundary described in README.txt.

Copy/paste and formatting operations stage changes before committing. A
failed capacity, reference, shape or allocation check preserves the old
cells and previous Undo state. Opaque imported formulas cannot be relocated
without a real token translator; such a paste is rejected. One-level Undo
uses a separate heap snapshot and recalculates pointer-bearing caches after
restore. Explicit memcpy calls avoid the tested Watcom snapshot's incorrect
large-structure assignment sequence.

The first clipboard implementation copied a complete Sheet and token pool
even for a single cell: 45,842 bytes in the native build. A colored-phase
probe in DOSBox located a Copy stall inside that internal operation, before
any VM/GString call. The replacement stores only selected occupied cells and
their opaque formula tokens in one aligned allocation; a blank selection
still retains its rectangular extent. Chart Copy needs no cell snapshot.
Optional native heap requests now permit allocation failure, which the C
controller reports without replacing the previous clipboard or changing the
workbook. A constrained-heap execution test checks this path separately from
the ample-memory service mocks. The runtime report records whether this
change also resolves the observed native failure.

EPS inputs remain read-only, with Save blocked before file truncation. They
use a separately allocated document and drawing workspace. The parser is
for the Quattro/Borland BGI EPS dialect, not arbitrary PostScript. Capacity
and approximation details are in viewer/README.md.

The enhanced executable crosses 64 KiB of C code. The linker packs individual
code frames below 60,000 bytes. The converter keeps R11 for the first C frame,
R12 for data, R13 for the document controller, and appends further code from
R14. Relocations and exported symbols retain their actual frame resource.
An independent multi-frame execution test checks far calls and data-held
far pointers with SS different from DS.

Native assembly fixups are generated from assembler labels, not a scan for
magic byte patterns. The older scan could read a 9A byte inside a near-call
displacement as a far-call opcode, then mistake a following MOV AX,FFFF for
an import marker. The text-reference insertion exposed the sequence
E8 9A F5 B8 FF FF and produced an invalid kernel ordinal, caught by binary
validation. The assembler now emits a table identifying each exact fixup
operand; the build reads and removes that table after linking. Kernel/UI
imports and resource-segment operands therefore have explicit provenance,
independent of unrelated instruction bytes.

## Validation and reproducibility

The final `VALIDATION.txt` and native runtime report identify the exact tested
GEO hash and actual DOSBox evidence. Host regression and sanitizer tests
check algorithms, codecs, formatting, failure rollback, lifetime balance
and EPS/chart geometry. Unicorn executes converted 16-bit code and the
packed native bridge against recorded service mocks. DOSBox tests then
exercise the real GEOS UI/kernel; mock tests are not evidence of a successful
GeoWrite/GeoDraw paste. Only actual captured runtime results are labeled as
native proof.

`toolchain/SOURCE-PACKAGE.md` gives the pinned compiler/tool inputs and native
build sequence. The release ships the compiled geode so rebuilding is
optional. The ready-to-run setup uses a normal mounted host folder and the
user's supplied runtime. See README.txt for limits and the feature comparison
for Viewer behavior not yet duplicated.
