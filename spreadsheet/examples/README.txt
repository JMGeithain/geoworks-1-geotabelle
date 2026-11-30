GeoSheet 0.2 examples
====================

SHOWCASE.GSS is the main version 2 example: 1,655 bytes and 35 occupied
cells. It contains six months of Sales, Costs, Profit and Margin, with live
formulas, currency/percentage formats and Sans 12 text. The heading is white
and bold on blue; Profit is green and Margin is red. Its saved A1:D7 range
contains the month labels and three numeric series. Open it, choose any of
the seven Graph menu types, and press Escape to return to the cells. Pie
uses the Sales series; scatter uses Sales as X and the other series as Y.

DEMO.GSS is the preserved version 1 compatibility example: 609 bytes and
25 occupied cells. It contains January through March plus a totals row.
Profit is Sales minus Costs; totals use SUM; Margin uses IF to avoid division
by zero. Its saved A1:D4 graph range excludes the totals and percentages.
Both native examples remain editable. A GSS file is a GeoSheet workbook,
not a renamed WQ1 file, and the original Quattro Viewer cannot read it.

DEMO.WQ1 is the codec's separate Quattro Pro formula example. BUDGET.WQ1
and LOAN.WQ1 are supplied original runtime examples. The original Quattro
Pro Viewer and GeoSheet can open these WQ1 files. WQ1 export does not retain
GeoSheet's fonts or generated-chart settings; keep a GSS copy for those.

BUDGET.EPS and BALANCE.EPS are supplied Quattro/Borland BGI chart examples.
GeoSheet opens them as read-only vector views. They are separate files,
not generated automatically from the WQ1 sheet. Use Copy to transfer a viewed
chart; use File / Open to switch back to a workbook.

KSSUB.WK1 is the 2,442-byte Lotus regression example, also preinstalled in
the ready-to-run DOCUMENT folder. The identical source fixture is at
source/spreadsheet/wq1/tests/wk1-fixtures/KSSUB.WK1. It contains 85 cells and
eight supported live formulas, including AND/IF and arithmetic. The adjacent
README.md, fixture-provenance.json and OPF-source-readme.md explain its
archival source, CC0 dedication and subset construction. For your own GEOS
installation, copy the example into DOCUMENT before starting DOSBox.
It uses Lotus WK1 BOF 0x0406;
older 0x0404/0x0405 formats are unsupported.

Reproducing the native examples
------------------------------

Run these commands from source/spreadsheet in the extracted release, using
a little-endian host and a C compiler with an IEEE 8-byte double. In the
development workspace, run from spreadsheet instead. Write regenerated
files to a separate folder to retain the shipped examples.

mkdir -p regenerated
cc -std=c89 -pedantic -Wall -Wextra -Werror -O2 -DSHEET_NO_LIBM \
  -DSHEET_MAX_EVAL_DEPTH=12 -DSHEET_MAX_PARSE_DEPTH=16 \
  engine/sheet.c engine/sheet_edit.c wq1/wq1.c wq1/wq1_formula.c \
  chart/chart.c chart/chart_sheet.c app/native_file.c \
  examples/make_examples.c -o regenerated/make_examples
./regenerated/make_examples regenerated/DEMO.GSS

cc -std=c89 -pedantic -Wall -Wextra -Werror -O2 -DSHEET_NO_LIBM \
  -DSHEET_MAX_EVAL_DEPTH=12 -DSHEET_MAX_PARSE_DEPTH=16 \
  engine/sheet.c engine/sheet_edit.c wq1/wq1.c wq1/wq1_formula.c \
  chart/chart.c chart/chart_sheet.c viewer/eps.c app/native_file.c \
  app/app_edit.c app/app.c examples/make_showcase.c \
  -o regenerated/make_showcase
./regenerated/make_showcase regenerated/SHOWCASE.GSS

The DEMO generator reopens its output and verifies formulas, formats, chart
data and recalculation in 78 checks. SHOWCASE is written through the same
application save path as the native program. Both commands were tested;
their regenerated files exactly matched the supplied bytes:

DEMO.GSS SHA-256:
72dc674de37f52fa54202dfc6c5325d603eb5e832ea8becd63fe0bb5c2a9c463
SHOWCASE.GSS SHA-256:
134c760fb6476dd56547f009e378abf1c419ff6f27bf3769a26c0acc032ee37d

These generators are host utilities. The GEOS application is the separately
compiled application/GEOSHEET.GEO in the release.
