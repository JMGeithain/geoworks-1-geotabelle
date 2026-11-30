GeoSheet 0.2 for PC/GEOS 1.x — development release

GeoSheet is a native spreadsheet for the supplied GeoWorks Pro / Ensemble
1.2 runtime. It uses native windows, menus, toolbar buttons, file dialogs,
fonts, graphics and clipboard services. The grid and charts are drawn inside
a native GEOS view. Selected GeoCalc algorithms and artwork are reused, and
the supplied Quattro Pro Viewer was disassembled to recover its native
clipboard protocol and UI conventions. DEVELOPMENT-v02.md describes the work
and the source provenance in detail.

INSTALLATION

Close GEOS, copy application/GEOSHEET.GEO into WORLD, and restart GEOS.
Launch GeoSheet Spreadsheet from GeoManager. Keep the DOS filename
GEOSHEET.GEO. This application needs no kernel, UI or video-driver replacement.

The ready-to-run folder also contains an isolated copy of your supplied
installation, GeoSheet, example workbooks and a DOSBox Staging configuration.
It runs from a normal mounted host folder. RUNNING.txt gives the commands.

The target binary interfaces are kernel 622.3 and UI 693.0. Native validation
uses your Pro 1.2.8.2 installation and DOSBox Staging 0.83.0. Other 1.x
releases, physical hardware and other video modes have not been tested for
this release. The native bridge requires an 80286 or later processor.

EDITING AND FORMATTING

Click a cell and type text, a number or a formula beginning with =. Enter
accepts and moves down; Tab moves right. Double click or use Edit Cell to
change existing input. Backspace removes the last character. Escape cancels
an edit or returns from a generated chart. Save accepts a pending cell edit.
The formula bar shows the selected cell's input.

Arrow keys, Home, Page Up and Page Down navigate; the view scrolls to the
current cell. Drag or hold Shift while navigating to select cells. The native
Spreadsheet Range dialog also accepts an address or range such as A1:D7.
Select All selects the occupied sheet's bounding rectangle.

Edit provides Copy, Cut, Paste, Clear and one-level Undo. The internal cell
clipboard preserves formulas and appearance. Paste adjusts relative A1
references and preserves absolute $ references. A larger destination must
be an exact multiple of the copied rectangle, following GeoCalc's repeat
paste rules. Rejected shapes, capacity limits and out-of-range formula
references leave the workbook unchanged. Opaque imported formulas cannot be
relocated; those pastes are rejected. The internal cell clipboard survives
New/Open within the application.

System Copy additionally places a native graphics item on the GEOS clipboard
for pasting into GeoWrite or GeoDraw. It represents the selected worksheet
cells, the displayed generated chart, or an opened EPS chart. It is graphics,
not an editable spreadsheet-cell interchange format. The Viewer graph Copy
sequence supplies the native VM/GString protocol; worksheet graphics are
newly rendered by GeoSheet. The original Viewer used a text-object Copy path
for worksheets, so that detail differs.

Generated and imported chart graphics can exceed GeoWrite's portrait text
width. In the tested default document, GeoWrite clips the right side at its
text margin; GeoDraw shows the complete graphic. Copy does not automatically
fit a chart to the destination application's page.

Format offers general, fixed, percent, currency and scientific numbers,
left/center/right alignment, bold, italic and underline. Font offers the
installed Roman, Sans and Mono families in the supplied sizes. Column widths
and grid borders are controllable. The native page presets (Letter/A4,
portrait/landscape) set a 36-point margin and constrain worksheet graphics
clipboard output. These settings and cell appearance are saved in GSS.

The cell editor appends input at the end. It has no insertion caret, row or
column insertion, fill handle or system text-to-cells paste. Formatting
applies to occupied cells; empty-cell formatting defaults are not a separate
style table. Text widths use bounded approximations rather than a complete
spreadsheet text-layout engine.

FORMULAS

Examples: =A1+B1, =SUM(B2:B7), =IF(B2=0,0,D2/B2), =SQRT(2).
Functions: SUM, AVERAGE, MIN, MAX, COUNT, IF, ABS, SQRT, ROUND, INT, MOD,
AND, OR, NOT, PI, TRUE and FALSE. Arithmetic, comparisons, parentheses,
ranges and absolute references are supported. IF evaluates only its selected
branch. Editing a referenced cell recalculates dependants; errors appear in
cells. Evaluation depth is 12 and parser nesting 16 in the native build.
The ^ operator supports integer exponents; use SQRT for square roots.
Fractional powers such as 2^0.5 produce #NUM! in this software-math build.

GRAPHS

The Graph menu and toolbar offer column, line, horizontal bar, pie, area,
XY scatter and stacked-column charts. Select a range and choose a type.
Click inside the chart, then press Escape to return to the sheet; toolbar
buttons can retain keyboard focus after a click. A single-cell selection
reuses the saved chart range, if present. SHOWCASE.GSS has a saved A1:D7 range
suitable for all types.

A single column plots its values against row numbers. With multiple columns,
the first supplies category labels and up to three following columns supply
numeric series. An initial text row supplies series names. Pie uses the first
numeric series, ignoring missing/zero entries; negative values are rejected.
Scatter with two or three numeric series uses the first as X and the others
as Y; a single series uses row indices as X. Area fills each series to zero
and preserves gaps. Stacked columns accumulate positive and negative values
separately. Chart validation rejects invalid or overflowing data.

Charts support at most 32 data points and three numeric series. They are
views of a selected range, not movable embedded sheet objects. Chart titles
and legends derive from the data. There is no chart-properties dialog or
native printing command in this release.

FILES AND VIEWER COMPATIBILITY

File / Open detects native GSS, DOS Quattro Pro WQ1 and supported Quattro/BGI
EPS charts by content. The common import codec also recognizes Lotus WK1 BOF 0x0406 (2.x), with
supported inline-reference formulas; older 0x0404/0x0405 files are rejected. EPS viewing is read-only;
its Save path is blocked before truncating a file. Use Copy to transfer the
viewed vector graphics. This is a bounded decoder for Quattro/Borland BGI EPS,
not a general PostScript interpreter; see source/spreadsheet/viewer/README.md.

Use Save/Save As with .GSS for native workbooks. GSS version 2 stores cells,
formulas, number formats, appearance, chart settings, display metadata and
page-copy settings. Version 1 files from GeoSheet 0.1 still open. See
source/spreadsheet/app/GSS-FORMAT.md for the exact format.

For Quattro export, choose Transfer / Export WQ1 and enter a .WQ1 filename in
the native Save As dialog. The .WQ1 extension chooses the WQ1 writer; other
extensions choose GSS. Use only .GSS or .WQ1 for new saved workbooks. Export
makes that file the active document; Save As to .GSS returns to native format.
Fonts and generated charts require a GSS copy.

WQ1 preserves values, labels, supported formulas, supported number formats,
column widths, hidden columns and label alignment. WINDOW/margin metadata
is retained. It does not import every style, graph or macro record; macros
are never executed. The Viewer likewise reads separately written EPS graphs,
not WQ1 graph settings. WQ2/WB1/WB2 and modern Quattro formats are unsupported.

Unsupported imported WQ1 numeric formulas remain explicitly cached/external,
with original token bytes retained for re-export (32 formulas/4096 bytes).
They do not recalculate. Editing replaces that formula. Moving an opaque
formula is rejected. New formulas outside the supported subset, or returning
text/errors, cannot be exported to WQ1. Numeric cells retain binary doubles;
formula constants pass through decimal text and may differ in their lowest
bits. Unsupported Lotus tokens are not fabricated as Quattro tokens.

This release reproduces useful Viewer display/transfer controls and adds
native editing, saving and chart generation. It is not a complete Viewer
clone. Matching-basename chart/sheet switching is manual through Open; there
is one active workbook, no tiled document windows, no external Q.EXE launcher,
no More Fonts/custom-size picker and no arbitrary custom page-size dialog.
The original Viewer has no native Save or Print command; its editing commands
launch DOS Quattro Pro. The included feature matrix records the comparison.

LIMITS AND SAVE BEHAVIOR

Occupied cells: 256, anywhere from A1 through IV8192.
Input per cell: 127 bytes. Numeric magnitude: at most 1e300.
Charts: 32 points/3 series. Character input: DOS byte strings; ASCII tested.

The 256-cell limit counts populated cells, not an allocated 256-by-8192 grid.
Imports exceeding the limit fail. The native document controller can close
the current document before loading another; save changes before switching.
The C loader never commits a partial import. Format validation occurs before
an existing destination is truncated. Ordinary Save then writes in place;
a physical write failure such as disk-full can leave a partial disk file,
while the workbook remains in memory. Save As to a new filename retains the
old disk copy. This remains a development release; evaluate it on copies.

SOURCE, LICENSES AND EVIDENCE

The source includes the C89 engine, codecs, editor/controller, chart/EPS
renderers, native assembly bridge, UI/artwork builders, tests and curated
rebuild scripts. The application is already compiled; rebuilding is optional.
Toolchain inputs and commands are in source/spreadsheet/toolchain/SOURCE-PACKAGE.md.

VALIDATION.txt and v02-runtime-validation.json distinguish real DOSBox/GEOS
checks from host tests and instruction-emulator mocks. Screenshots are actual
captures, with their tested application hash recorded in the index.

Newly authored code uses the included MIT terms. The GeoCalc-derived engine
paste module, chart renderer and pinned artwork retain Apache-2.0 terms;
upstream/geocalc contains their originals, license, notices and exact mapping.
Viewer-derived native sequences and object templates, your GEOS runtime,
Open Watcom helpers and external tools retain their original ownership and
licenses. The supplied GEOS runtime is returned for your testing and is not
relicensed by this project.
