# Independent Lotus-format fixtures

`fixture-provenance.json` records source revisions, hashes, dimensions and
independently imported expectations. No WQ1 file was renamed or given a changed
BOF to make these fixtures.

- `KSBASE.WK1` and `PF.WK1` are untouched archived0406 files from the Open
  Preservation Foundation corpus at commit
  `366f068cec399d0cdfd61fa473de3ab6dc858098`. Their sizes exceed the application's
  256-cell capacity. KSBASE also contains a special nonfinite numeric record
  rejected by the production codec. The corpus folder explicitly dedicates
  these files to CC0; `OPF-source-readme.md` preserves that declaration.
- `KSSUB.WK1` is an **explicitly derived subset of KSBASE**, not an untouched
  externally authored document. It retains every non-cell record and the85
  original cell records in rows1..6 plusC7/D7/J7. Its eight original formulas
  and all their cell dependencies remain intact. The1165 other cell records
  were removed; no retained bytes, coordinates, cached values, formulas,
  labels, format words or0406header were rewritten. `subset_ksbase.py`
  reproduces the file exactly.
- `testLotus123.wks` is an untouched OPF0404 fixture, and
  `gnome647171-1.wks` is an untouched LibreOffice regression fixture from commit
  `50df87ceddc5f4dbebe9552c07e6c899dc17717c`. They are explicitly0404 version
  cases, not positive native0406Viewer fixtures.

LibreOffice independently imported all five files. KSSUB exposed85cells and
eight editable formulas. Every selected cell's type, value and expression
matched the independent import of the full original KSBASE. Exact expectations
are in `KSSUB-expected-cells.json`; examples includeO3=0.25153769,
O5=0.45506041, and four AND comparisons inN3:N6.

The corpus maintainer believes most original0406files were created in Quattro
Pro, while PF was probably created in Lotus1-2-3; the note is uncertain and is
not elevated to a verified creator claim here. The files themselves are
genuine0406Lotus-format record streams.

The `converted/` XLSX files and `lo-*-profile/` directories are independent
reader verification intermediates. They are not needed by the application or
the native runtime test.
