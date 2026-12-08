# Quattro Pro DOS WQ1 codec for the GEOS 1.x spreadsheet

This is a real binary Quattro Pro DOS WQ1 reader and writer, with an additional
Lotus 1-2-3 2.x WK1 import path. The WQ1 writer uses BOF version
`0x5120`, WQ1 cell records, IEEE numeric values, and compiled WQ1 formula tokens.
It does not rename CSV or Lotus WK1 files to WQ1.

## Scope and limits

| Feature | Behavior |
| --- | --- |
| Workbook size | One sheet, columns A through IV, rows 1 through 8192; at most 256 nonempty cells in this application. Larger files fail rather than silently importing a partial workbook. |
| Text | Literal cell labels up to 127 bytes, with natural/left/center/right label alignment. Numeric-looking labels and labels beginning with `=` remain text. Quattro Pro labels are converted from DOS code page 437 to the GEOS character set on import and back on export (German umlauts, ß); Lotus WK1 labels are read as LICS/Latin-1. Characters without a match are replaced by the nearest equivalent. |
| Numbers | Eight-byte IEEE doubles; integer records also import. Nonfinite values fail. General, fixed, scientific, currency, and percentage formats are supported, with up to ten decimal places. |
| Formulas | Numeric formulas, A1 references and rectangular ranges, absolute/relative `$` flags, arithmetic, comparisons, unary signs, and the functions listed below. Supported imported formulas become editable expressions and recalculate in this application's engine. |
| Other formulas | An imported unsupported numeric formula becomes an explicitly marked, unevaluated external formula with its original cached numeric result. Its complete original formula token section is retained for re-export. It is not represented as a newly evaluated result. |
| Raw formula capacity | At most 32 unsupported imported formulas, using at most 4096 bytes of retained token sections in total. Capacity overflow fails the import. |
| Formula size | Imported cell records have a 544-byte limit. Formula translation uses a 24-entry expression stack and a 127-byte editable expression limit. Encoding uses up to 512 bytes of RPN tokens, 64 individual references, and 32 ranges, subject to the cell-record limit. |
| Unsupported new expressions | Export fails for functions outside the supported subset, string-valued expressions, spreadsheet errors, and formulas without a finite numeric value. It does not silently replace them with cached numbers. |
| Dates and special formats | Unsupported number/date formats fall back to general display and increment the lost-format count. Numeric serial values remain numbers. |
| Column layout | Extended APIs retain column widths, hidden-column bits, the WINDOW payload, margins payload and default label-format byte. Widths are character counts, not pixels. Row heights are unsupported. Legacy APIs omit this optional layout state. |
| Styles and workbook settings | Fonts, borders, fills, named ranges, macros and other unsupported metadata are not preserved in WQ1 exports. Label alignment and the documented layout subset are preserved. |
| Charts | Imported WQ1 charts are not imported into the application's graph settings, retained, or re-exported. Application-created graphs belong to the application's native file format and are not embedded into WQ1 exports. |
| Other file variants | Lotus 2.x WK1 BOF `0x0406` imports; export remains WQ1. Older Lotus `0x0404`/`0x0405`, WQ2, later Quattro formats, multi-sheet cells, and encrypted files are unsupported. String-result formula records are rejected explicitly. |

The functions translated in both directions are `ABS`, `INT`, `SQRT`, `PI`,
`MOD`, `FALSE`, `TRUE`, `IF`, `ROUND`, `SUM`, `AVERAGE`, `COUNT`, `MIN`, `MAX`,
`AND`, `OR`, and `NOT`. Comparisons are `=`, `<>`, `<`, `>`, `<=`, and `>=`.
The arithmetic operators are `+`, `-`, `*`, `/`, and `^`. Function arguments can
be separated by commas or semicolons when exporting. Function names are
case-insensitive, and the legacy `@FUNCTION` spelling is accepted.

Translated formulas use the application's calculation semantics. For example,
`-2^2` is -4, `2^-2` is 0.25, `INT(-2.25)` is -3, and `MOD(-7,3)` is 2.
Supported formula token streams are regenerated from expression text, so they
are not claimed to be byte-identical or to reproduce every historical Quattro
calculation edge case. Formula double literals are exposed through a small
17-significant-digit decimal conversion without a DOS C runtime; that conversion
is not a correctly-rounded IEEE decimal library. Very precise constants can
therefore change in their last significant bits after formula translation.
Numeric cell values remain binary doubles. Unsupported raw formulas retain
their original token bytes, including their numeric literals.

The WK1 importer reads real NUL-terminated labels and inline cell/range RPN
references. It normalizes supported references into the existing expression
decoder and preserves absolute/relative markers. Unsupported numeric Lotus
formulas retain an explicitly marked cached value; their different source
bytecode is not mislabeled as raw WQ1 tokens. Such cells can be retained in a
native document, but WQ1 export fails until those unsupported formulas are
replaced. Repeating-label and printer-command alignment modes become ordinary
literal display text with a format warning. Native code never executes macros
or printer commands from these records.

## API and native integration

`wq1.h`, `wq1.c`, and `wq1_formula.c` form the portable C89 codec. The only
dependencies outside the sheet engine are pure memory/string operations and
floating-point arithmetic. The core allocates no memory and calls no DOS,
stdio, locale, or file APIs. It is suitable for the GEOS native application's
large-memory-model build.

The host supplies exact-read and exact-write callbacks. A callback returns zero
when all requested bytes were transferred and nonzero for short I/O or failure.
The caller also supplies a `Wq1Work` scratch block and an optional `Wq1Extras`
block. The extras block is necessary when importing unsupported formulas.

`wq1_load_ex` and `wq1_save_ex` accept an optional `Wq1Layout` after the extras
argument. Initialize fresh layout state with `wq1_layout_init`. It stores
256 explicit widths, 32 bytes of hidden-column bits, WINDOW and margins bytes,
and a default width/alignment. Zero explicit width means the default width;
imported zero-width records become hidden columns. The default width is
mirrored into WINDOW bytes6/7 when saving. The default-alignment field is the
legacy record byte, whereas `SheetCell.appearance.alignment` is the engine's
0..3 enumeration. Legacy `wq1_load`/`wq1_save` remain wrappers with NULL layout.

Import into a temporary `Sheet` and `Wq1Extras`, and replace the active document
only after `wq1_load` succeeds. Save to a temporary file and commit it only after
the codec and file close succeed. Export preflights supported formulas before
writing the BOF, but storage errors can still occur after output has begun.

The application must retain the extras with its native document if it wants to
retain unsupported WQ1 formula bytecode across a native save/reopen. Merely
retaining the displayed cached number is insufficient. Moving or copying an
external formula is outside this codec's API: the retained bytes are tied to
the original cell coordinates. Editing that cell into a normal formula or
number makes its old raw token entry unused.

`Wq1Report` supplies the error position and last record/cell, imported formula
counts, cached external formula counts, skipped record counts, lost-format
counts, and detected chart-record counts. Those counts describe the import;
they do not imply unsupported metadata was retained. `sheet_cell_at` uses
physical slots, so the writer scans all `SHEET_MAX_CELLS` slots, including slots
after deleted-cell holes.

## Record details and the Ensemble 1.2 Viewer

Every record has a little-endian 16-bit type and payload size. BOF is record 0
with two-byte value `0x5120`; EOF is record 1 with no payload. Cell headers are
five bytes: format, column, sheet, and 16-bit row. Supported cells are blank
`0x0c`, integer `0x0d`, double `0x0e`, Pascal-length label `0x0f`, and formula
`0x10`.

Formula records contain a cached eight-byte numeric value and a three-word
formula-section header, followed by RPN bytecode, a pool of four-byte single
references, and a pool of eight-byte range references. Relative columns wrap
modulo 256; relative rows wrap modulo 8192. The writer emits those reference
pools rather than incorrectly placing WK1 inline references into a WQ1 file.

Modern readers accepted the initial minimal-header fixture, but Ensemble 1.2's
native Quattro Pro Viewer rejected it. Inspection of the supplied Viewer's
importer, followed by emulator tests, established that the Viewer searches for
RANGE `0x06`, WINDOW `0x07`, MARGINS `0x28`, and LABELFORMAT `0x29` records before
loading cells. The writer now emits those normal WQ1 default records. This
preserves native Viewer compatibility without copying an original workbook's
graph or other unsupported metadata.

## Tests and example

`examples/DEMO.WQ1` is generated by this writer. It contains labels, numbers,
currency formats, eight editable formulas, numeric-looking literal text, and a
cell after a deleted slot. Expected values are recorded in `TEST-RESULTS.md`.

The host test `test_wq1.c` imports the four supplied Quattro workbooks, exports
and reimports each, and compares cell kinds, literal text, computed numeric
values, and preserved unsupported formula bytes. It also covers formula
translation, malformed/truncated streams, a sparse-slot regression, and export
rejection. `tests/verify_external.py` checks formula expressions, values, and
literal text in XLSX files produced by an independent LibreOffice import of
the generated WQ1 fixtures. These XLSX files are verification intermediates,
not the WQ1 implementation.

Run the C89 test from the project root:

```sh
cc -O2 -std=c89 -pedantic -Wall -Wextra -Werror \
  spreadsheet/wq1/test_wq1.c spreadsheet/wq1/wq1.c \
  spreadsheet/wq1/wq1_formula.c spreadsheet/engine/sheet.c -lm \
  -o spreadsheet/wq1/test_wq1
mkdir -p spreadsheet/wq1/tests/output
spreadsheet/wq1/test_wq1 \
  pm-backport/target-original/GWSVGA/DOCUMENT/QUATTRO/LOAN.WQ1 \
  pm-backport/target-original/GWSVGA/DOCUMENT/QUATTRO/BUDGET.WQ1 \
  pm-backport/target-original/GWSVGA/DOCUMENT/QUATTRO/INCOME.WQ1 \
  pm-backport/target-original/GWSVGA/DOCUMENT/QUATTRO/BALANCE.WQ1
```

The native application, not this test executable, supplies GEOS file callbacks.

For inspecting a file produced by the native application, build the small
read-only host utility:

```sh
cc -O2 -std=c89 -pedantic -Wall -Wextra -Werror \
  spreadsheet/wq1/tests/validate_file.c spreadsheet/wq1/wq1.c \
  spreadsheet/wq1/wq1_formula.c spreadsheet/engine/sheet.c -lm \
  -o spreadsheet/wq1/tests/validate_file
spreadsheet/wq1/tests/validate_file path/to/export.WQ1
```

It prints one JSON object per file, including active-cell/formula counts,
translated inputs, evaluated values, explicit cached-external flags, and import
warnings. Exit status is zero when all files load, one for a failed load/open,
and two for missing arguments. Loading through this utility checks the
production codec; an independent reader is still needed for interoperability
proof.

## Format research provenance

The codec was newly written against the supplied WQ1 examples and verified
against the primary libwps Quattro DOS reader implementation:

- [QuattroDosSpreadsheet.cpp, immutable source revision](https://github.com/deepin-community/libwps/blob/a5ad3a399e52ff174e188edfca170a7689232d0b/src/lib/QuattroDosSpreadsheet.cpp)
- [QuattroDos.cpp, immutable source revision](https://github.com/deepin-community/libwps/blob/a5ad3a399e52ff174e188edfca170a7689232d0b/src/lib/QuattroDos.cpp)

The source revision is `a5ad3a399e52ff174e188edfca170a7689232d0b`.
The older supplied LOAN workbook contains formula string-token variants that
were not sufficiently established by later readers. Those formulas use the
explicit cached/raw fallback rather than speculative token decoding.

The WK1 adapter additionally follows the user-provided PC/GEOS source at
revision `caa9b436a7e870ca405c68c0a1ac1091f929f2a1`, under
`Library/Trans/SSheet/Lotus123`: `lotus123Constant.def`,
`Import/importCell.asm`, `Import/importTraverseTree.asm` and
`Export/exportHeader.asm`. The latter explicitly documents the 31-byte versus
32-byte Lotus WINDOW variation; both import. Original Viewer BOF validation
and the primary translator identify `0x0406` as the supported 2.0–2.2 generation.
See `tests/wk1-fixtures/fixture-provenance.json` and `tests/lotus-validation.json`
for the genuine archived-record subset and independent-reader validation.
