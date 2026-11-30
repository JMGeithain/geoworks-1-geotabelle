# GeoCalc source reuse for the native 1.x spreadsheet

The source revision is `caa9b436a7e870ca405c68c0a1ac1091f929f2a1` of
<https://github.com/bluewaysw/pcgeos>. `extract_upstream.py` reproducibly copies
unmodified originals and records their SHA-256 and git blob IDs in
`UPSTREAM-MANIFEST.json`. The root upstream Apache-2.0 license and the source
copyright headers accompany the copies.

The originals are the later GeoCalc application, its Spreadsheet/Parse
libraries and Chart library. They depend on later object classes, VM cell
storage, parser tokens, controllers, floating-point services and drawing
objects. The existing native 1.x adapters therefore remain necessary. Small
algorithms and original bitmap pixels can be ported directly without loading
the later binaries or changing the 1.x kernel/UI ABI.

## Bounded executable translations implemented in this revision

| Original file | Original routine | Portable destination/purpose | Required adaptation |
| --- | --- | --- | --- |
| `Library/Parse/parseEval.asm` | `AdjustForRelativeReference` | Formula reference relocation helper | Keep absolute dimensions; add offset to relative dimensions; check rows/columns before storing. Parse textual A1 tokens rather than the later token buffer. |
| `Library/Parse/parseFormat.asm` | `FormatCellReference` | Re-emit translated A1 formula references | Preserve the row and column dollar markers; use the existing bounded text writer. |
| `Library/Spreadsheet/Spreadsheet/spreadsheetPaste.asm` | `PasteCheckOffEdge` | Paste extent validation | Compute destination plus scrap size minus one, and reject either axis beyond the sheet. Use widened arithmetic to avoid 16-bit overflow. |
| `Library/Spreadsheet/Spreadsheet/spreadsheetPaste.asm` | `PasteCheckShapeCompatibility` | Repeated range-paste validation | A single-cell selection accepts the scrap; larger selections must have row and column extents divisible by the scrap extents. |

The translations are implemented in `../../engine/sheet_edit.c`, under the
Apache-2.0 notice in that source. `sheet_paste_extent` and `sheet_paste_shape`
preserve the original branch order and inclusive extent/repeat rules.
`relocate_dimension` and `translated_reference` retain the original separate
row/column absolute checks and formatting marker sequence, using textual A1
coordinates in place of the later library's token structs. The scanner around
these helpers is newly authored bounded C; it skips quoted strings, complete
number tokens and non-reference names.

The portable test `engine/test_edit.c` executes the translated helpers and
checks mixed absolute references, quoted strings, exponents, output limits,
in-place translation, paste off-edge checks, repeating shape rules, formula
copy/recalculation, sparse ranges and appearance. The new edit suite passed
107 checks in optimized C89 and ASan/UBSan builds with the native recursion
settings. The new source also compiled with the production Watcom C16 flags.
Native linking and application UI tests remain separate integration steps.

## Editing and format behavior references

These sources are useful but should not be described as executable reuse
unless their implementations are actually translated and linked.

- `Library/Spreadsheet/UI/uiEditBar.asm`: `EBCEditKbdChar`, `EBCCheckStart`,
  `EBCCheckEnd`, `EBCCancel`, `EBCEnter`. The original edit bar uses the native
  text selection to test cursor boundaries. It commits and passes navigation
  onward at a boundary, and sends cancel separately. A bounded C edit buffer
  can expose cursor insertion/deletion/Home/End while preserving these
  commit/cancel rules.
- `Appl/GeoCalc/UI/uiGeoCalcEditBar.asm`: GeoCalc-specific integration around
  the spreadsheet library's edit-bar controller.
- `Library/Spreadsheet/Spreadsheet/spreadsheetMethodStyle.asm`:
  `SpreadsheetSetNumFormat`, `SetAttrsCommon`, `SetSpreadsheetAttrs` and
  `AttrUpdateUIRedrawSelection`. Format changes apply across the selection and
  trigger appropriate notifications/redraw. The portable grid currently has
  general, fixed, percent, currency and scientific formats, so later format
  tokens must be mapped rather than copied.
- `Library/Spreadsheet/Spreadsheet/spreadsheetRowColumn.asm`:
  `SpreadsheetSetColumnWidth` and `SpreadsheetChangeColumnWidth`.
  `Library/Spreadsheet/UI/uiWidth.asm::SSWCSetWidth` dispatches the chosen
  width. The 1.x adapter must use its own bounded column-width array and grid
  hit-testing; importing the later object-instance bytes would be invalid.
- `Library/Spreadsheet/Spreadsheet/spreadsheetCutCopy.asm`:
  `SpreadsheetDoCut`, `SpreadsheetDoCopy`, `CutCopySaveCell`, `CutCopySaveStyle`
  and `CutCopySaveFormat`. Preserve formulas and formatting together and count
  sparse occupied cells separately from the rectangular dimensions.
- Undo requires a native-safe snapshot or change log. The initial GeoSheet
  design can allocate its snapshot outside the 50 KiB AppState, avoiding
  another oversized struct assignment and preserving the thread stack.

## Original artwork available for direct reuse

The `.ui` files include bitmap dimensions, masks and pixel bytes. Convert the
bitmap payload into the old 1.x moniker format; copying the later resource
header would not be compatible. Original pixels can be reused in monochrome
and color forms instead of inventing replacements.

- Desktop/application icons: `Appl/GeoCalc/Art/mkrGeoCalc.ui` supplies large
  color/mono 64 by 40, small color/mono 48 by 30 and CGA 48 by 14 forms.
- Application/spreadsheet tool: `Appl/GeoCalc/Art/mkrSmallGeoCalc.ui` and
  `Appl/GeoCalc/Art/mkrSSTool.ui` (normal-color and monochrome 15 by 15 forms).
- Chart toolbar: `Library/Spreadsheet/Art/mkrColumn.ui`, `mkrBar.ui`,
  `mkrLine.ui`, `mkrArea.ui`, `mkrPie.ui`, `mkrScatter.ui`.
- Editing/data tools: `mkrSortAscend.ui`, `mkrSortDescend.ui`, `mkrRecalc.ui`,
  `mkrInsertRow.ui`, `mkrInsertColumn.ui`, `mkrDeleteRow.ui`,
  `mkrDeleteColumn.ui`, `mkrNumeric.ui`, `mkrAlphabetic.ui`, `mkrBackspace.ui`.
- Layout references: `Appl/GeoCalc/UI/uiTool.ui`, `uiEdit.ui` and `uiFormat.ui`.

## Further chart routines

`Library/Chart/Series/seriesColumn.asm` contains both column and horizontal-bar
realization (`ColumnRealize`, `BarRealize`, `ColumnBarGetValuePosition`).
`seriesLine.asm`, `seriesArea.asm`, `seriesScatter.asm` and `seriesPie.asm`
provide the corresponding series algorithms. `seriesPie.asm::NormalizeAngle`
is a particularly small candidate. Their original GrObj realization calls
must be replaced by 1.x drawing callbacks. The extraction includes these
files so any actual translation can retain exact provenance.

## Capacity constraints

Keep `Sheet` layout unchanged initially. The baseline native AppState is
about 50 KiB and the current C code resource is about 43.5 KiB. Clipboard and
undo storage should use separately allocated locked blocks through AppHost,
with explicit limits and allocation-failure handling. The final link must
verify each 16-bit code/data resource remains within 64 KiB, and save/load
must continue to use byte-counted `memcpy` rather than compiler-generated
large struct assignments.


## Chart source translations now implemented

`chart/chart.c` contains Apache-2.0 translations/adapters from the pinned
`Library/Chart/Series` originals:

| Upstream routine | Executed destination | Retained algorithm and adaptation |
| --- | --- | --- |
| `seriesColumn.asm::ColumnGetPosition`, `BarGetPosition` | `group_edges` | Category center, half group width, series times width, reversed vertical bar order; stacked mode omits the series offset. Floating GrObj coordinates become bounded pixel rectangles. |
| `seriesScatter.asm::ScatterGetPointPosition` | Scatter branches in `analyze` and `chart_draw` | Series0 supplies X for other numeric series; both X/Y must exist for a point. A single numeric series uses category indices as the added one-series convenience. |
| `seriesArea.asm::AreaSetPrevPoint` | `area_segment` | Close each category/value segment to the series zero position. Scan-filled spans replace the later GrObj polygon. |
| `seriesPie.asm::PieRealize`/`getAngle` | `pie_angles` | Previous/current cumulative fractions multiplied by360 delimit each slice. Input scaling prevents summation overflow; native arc objects become a one-degree sector polygon. |
| `seriesPie.asm::NormalizeAngle` | `normalize_angle` | Add/subtract full turns until the midpoint is in[0,360). |

The chart engine additionally supports positive/negative stacked columns,
independent scatter axes and a validation-only entry point. These are bounded
adapters around the source translations, rather than a claim that the whole
later Chart library has been linked. Seven-family optimized/sanitizer tests
pass155 checks, and Watcom C16 compiles the renderer without libm. Native
runtime screenshot verification is handled separately.
