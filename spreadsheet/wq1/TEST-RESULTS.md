# WQ1 interoperability and regression results

The initial-release tests below are tied to their recorded fixture hashes.
The 21 October extensions additionally pass the original 2,774 checks,
689 layout/alignment checks, and 48 Lotus structural/archival-subset checks.
The latter two suites also pass AddressSanitizer/UndefinedBehaviorSanitizer.
The expanded application edit/clipboard/undo suite passes 10,129 checks with
1,303 balanced allocations/releases. New-format evidence is recorded in
`tests/lotus-validation.json`; original-record subset provenance is in
`tests/wk1-fixtures/fixture-provenance.json`. Native tests of the new feature
set must be reported separately from the initial-release screenshots below.

Verification date: 20 October 2026. These results apply to the source and fixture
hashes below. They establish the documented WQ1 subset, not complete Quattro Pro
feature compatibility. The application has a 256-nonempty-cell limit.

## Portable codec regression tests

An optimized C89 build with `-O2 -std=c89 -pedantic -Wall -Wextra -Werror`
compiled cleanly and passed **2,774 checks**. An independent rebuild with
AddressSanitizer and UndefinedBehaviorSanitizer passed the same checks with no
reported memory or undefined-behavior findings. Leak scanning was disabled
because the execution sandbox does not expose the required process metadata;
the codec itself performs no allocations. The sanitizer build used the native
compatible `SHEET_NO_LIBM` calculation path.

The checks include expression encoding/decoding and values, supplied-file
round trips, literal text, preserved external formula bytecode, a deleted-slot
export regression, rejection of newly entered unsupported formulas, an empty
workbook, all truncations of its minimal input fixture, malformed labels,
oversized records, and 1,500 deterministic malformed byte streams exercised
under the sanitizers.

| Supplied input | Active cells | Formula records | Unsupported formulas retained as cached/raw | Formats simplified | Skipped records |
| --- | ---: | ---: | ---: | ---: | ---: |
| LOAN.WQ1 | 71 | 16 | 6 | 4 | 152 |
| BUDGET.WQ1 | 85 | 7 | 0 | 0 | 46 |
| INCOME.WQ1 | 69 | 10 | 0 | 0 | 49 |
| BALANCE.WQ1 | 103 | 16 | 0 | 0 | 50 |

All four inputs exported and reimported successfully. Cell coordinates, cell
kinds, literal text, numeric values, external-formula counts, and external
formula token bytes matched. Numeric comparisons use a relative tolerance;
translated formulas are not claimed to have byte-identical expression text.
The four simplified LOAN formats and the skipped workbook records were not
retained. In particular, this result does not establish WQ1 chart preservation.

## Independent reader

LibreOffice successfully opened the final DEMO and all four rewritten WQ1
fixtures, then exported them to XLSX. `tests/verify_external.py` inspected that
independent reader's XLSX output and verified the following counts:

| Writer output | Cells exposed by LibreOffice | Editable formulas exposed by LibreOffice |
| --- | ---: | ---: |
| DEMO.WQ1 | 17 | 8 |
| ROUND1.WQ1, from LOAN | 71 | 15 |
| ROUND2.WQ1, from BUDGET | 85 | 7 |
| ROUND3.WQ1, from INCOME | 69 | 10 |
| ROUND4.WQ1, from BALANCE | 103 | 16 |

LOAN has 16 original formula records. LibreOffice exposes 15 as editable
formulas; its handling of the older `CELL` string formula produces a constant.
The codec's own raw-byte round trip retained all six unsupported formula token
sections. The independent check specifically confirmed that LOAN's retained
`PMT` and date formulas remained formulas rather than flattened values.

In DEMO, LibreOffice retained the following expressions and cached results:

| Cell | Expression | Value |
| --- | --- | ---: |
| B4 | `=SUM(B2:B3)` | 300.75 |
| B5 | `=AVERAGE(B2:B3)` | 150.375 |
| B6 | `=IF(B4>250,B4*1.1,0)` | 330.825 |
| B7 | `=AND(TRUE,NOT(FALSE))` | 1 |
| B8 | `=-2^2` | -4 |
| B9 | `=2^-2` | 0.25 |
| B10 | `=INT(-2.25)` | -3 |
| B11 | `=MOD(-7,3)` | 2 |

The labels `00123` and `=literal` remained text, the 127-byte label survived,
and U21 retained 99 despite an earlier deleted internal slot. Machine-readable
results are in `tests/external-results.json`.

## Ensemble 1.2 native Quattro Pro Viewer

An earlier minimal-header file opened in LibreOffice but failed in the native
Viewer. The supplied original LOAN file passed as a control in the same Viewer.
The writer was corrected to emit the WINDOW, MARGINS and LABELFORMAT records
required by the native importer. The corrected 696-byte production fixture
with SHA256
`7fab965a6cb22d84c50feac6c7bd7b09285771ae2f8622d9305190f3bb907f52`
opened successfully in the actual Ensemble 1.2 Viewer under DOSBox. It showed
the DEMO labels, currency numbers, and all eight expected cached results.
The screenshot is `runtime/wq1-canonical-demo/action-03-opened.png` relative to
the spreadsheet project directory.

The final **648-byte DEMO** uses compact integer formula tokens and the same
required headers. An exact-hash native Viewer retest also **passed**. The file
copied into that test's isolated DOCUMENT directory was verified as SHA256
`fd693224b740ca33c794873a4b6f2b34c844cfdc00d0f24fd89a0d443d68e60a`.
The screenshot `runtime/wq1-frozen-demo99/action-03-opened.png` visibly shows the
Viewer displaying DEMO and all eight expected cached results. The original
supplied Viewer was used. This is evidence of native import/display
interoperability; the Viewer itself is not an evaluator for these formulas.
The independent LibreOffice check above separately verified editable formula
expressions, and the application's engine regression test verified values.

## Actual native application export

The running GEOS application exported its native DEMO.GSS document through its
Export UI to a 742-byte WQ1 file. That output is distinct from the host-generated
DEMO.WQ1 fixture above. Its SHA256 is
`3c5146dfdcc166d86f14407578d00859a7664b3391464aec12d9e01a0ecd4d83`.

The host validation utility loaded that exact file using the frozen production
codec: 25 cells, ten translated formulas, no cached external formulas and no
simplified formats. Engine evaluation produced sales of 4700, costs of 2900,
profit of 1800, and margin of 0.3829787234042553. LibreOffice independently
opened the same file and exposed all ten expected editable expressions, the
correct totals, and all nine text labels. Its imported margin cache agrees to
within 1e-8. The original Ensemble 1.2 Viewer also displayed this actual native
export successfully; the screenshot is
`runtime/wq1-native-export09/action-03-opened-viewport.png`.

The small release evidence file is `tests/native-export-validation.json`.
This test establishes that the running native application's file callbacks
produce interoperable WQ1 data, in addition to the host writer tests.

## Final fixture hashes

| File | Bytes | SHA256 |
| --- | ---: | --- |
| DEMO.WQ1 | 648 | `fd693224b740ca33c794873a4b6f2b34c844cfdc00d0f24fd89a0d443d68e60a` |
| ROUND1.WQ1 | 2525 | `f2d32c57af72d876fa58f8c41cfdd153568e0938355e20819825b13b4d7837aa` |
| ROUND2.WQ1 | 1880 | `c604be0471d3c6f8c7ec60940c8127762442937671f3601f60886c282fb32188` |
| ROUND3.WQ1 | 1547 | `622f2b21237d2dd2566fbf2a5c9b06cea976b36f75851bc1440456411454f0dc` |
| ROUND4.WQ1 | 2293 | `75b2727d4a883a39ed640c55a6a525272ca6af8a56b2c47e212f059f216956ef` |

Only `examples/DEMO.WQ1` is a new user example. ROUND1 through ROUND4 are test
rewrites of the supplied original workbooks. Historical FULLHDR, WINDOW and
BASIC probes, the intentionally rejected empty output, raw extracted native
resources, imported reference-source copies, and verification XLSX files are
not required for the delivered application.
