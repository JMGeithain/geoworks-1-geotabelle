# GeoSheet 0.2: actual native feature acceptance

All screenshots below were captured from the supplied PC/GEOS Pro 1.2 installation running in DOSBox Staging 0.83.0 with a normal mounted host directory. Images are lossless framebuffer captures; `-viewport` and detail images are crops only.

## Build qualification

| Session | Application SHA256 | Accepted scope |
|---|---|---|
| 48 | `0b65633009a8b6d0e72307a9ac130c1042c8249d05c0ea3b7497c2a9b122d282` | Native editing, formulas, GSS Save As and reopen, WQ1 export and reopen, WK1 import/edit/recalculation, original Viewer reads exported WQ1 |
| 49 | `84bbfe624108f129281de28fc9c79b0773f58d3fa47227feb9062ee1e422eb87` | Final candidate reopens actual edited GSS; all seven chart types and complete numeric right-axis labels |

## Native results

- B2 changed from 1200 to 1250; live D2 `=B2-C2` became 450 and E2 `=D2/B2` became 36.0%.
- Native File → Save As wrote EDITED48.GSS; Close and Open loaded it with the edited values, formulas, Sans12 and blue/green/red styling intact. The final candidate independently reopened that disk output.
- Native Transfer → Export wrote EDITED48.WQ1. Native close/reopen recovered 35 cells and12 live formulas. A freshly compiled host inspector independently found zero cached external formulas and recalculated1250/450/0.36.
- The unchanged original Quattro Pro Viewer opened the actual exported WQ1 and displayed Sales$1,250, Profit$450, and Margin36.0%.
- True Lotus KSSUB.WK1 loaded85cells and8live formulas. Native C4 edit683.38→684.38 made imported N3 AND and O3 IF formulas both0; separate screenshots show each formula bar and result.
- The final candidate displayed seven distinct charts in one instance; no fatal popup appeared. The toolbar retains keyboard focus: bare Escape did not exit. Follow-up exact-final session50 proved the reliable flow: click once inside the chart, then press Escape; the styled edited grid returns with Ready status. Final horizontal-bar and scatter photos show the complete rightmost2400 label.

## Final candidate screenshots

- Column: `spreadsheet/runtime/accepted-features49/action-08-final-chart-column-viewport.png`
- Line: `spreadsheet/runtime/accepted-features49/action-13-final-chart-line-viewport.png`
- Horizontal bar: `spreadsheet/runtime/accepted-features49/action-18-final-chart-horizontal-bar-viewport.png`
- Pie: `spreadsheet/runtime/accepted-features49/action-23-final-chart-pie-viewport.png`
- Area: `spreadsheet/runtime/accepted-features49/action-28-final-chart-area-viewport.png`
- Scatter: `spreadsheet/runtime/accepted-features49/action-33-final-chart-scatter-viewport.png`
- Stacked column: `spreadsheet/runtime/accepted-features49/action-38-final-chart-stacked-column-viewport.png`

- `spreadsheet/runtime/accepted-features49/action-02-final-native-reopened-edited-gss-viewport.png`
- `spreadsheet/runtime/accepted-features49/action-05-final-live-d2-formula450-viewport.png`
- `spreadsheet/runtime/accepted-features49/final-horizontal-bar-right-axis-detail.png`
- `spreadsheet/runtime/accepted-features49/final-scatter-right-axis-detail.png`

## Chart return to grid (final build, session50)

After choosing a chart from the native toolbar, click once inside the chart view, then press Escape. The focus click leaves the chart visible; Escape then returns to the styled grid. Exact84bb evidence:

- `spreadsheet/runtime/accepted-features50/action-07-final-chart-view-focused-viewport.png`
- `spreadsheet/runtime/accepted-features50/action-10-final-escape-after-view-focus-viewport.png`

## Exact native output files

- `spreadsheet/runtime/accepted-features48/GWSVGA/DOCUMENT/EDITED48.GSS` — 1655 bytes, SHA256 `d8c6179c2f90c1603f0f7eef548c67e79a8c949beffd923877fe5d9467ee997f`
- `spreadsheet/runtime/accepted-features48/GWSVGA/DOCUMENT/EDITED48.WQ1` — 916 bytes, SHA256 `973b235acb672530c3ee5aad053b92c24b223b6a5bccc9f40f129ddfc2030104`

The GSS is the styled native example; WQ1 demonstrates classic Quattro Pro interoperability. The WQ1 export retains supported number formats, formulas and cached results; GSS font/colors are not represented as WQ1 styling.

## Evidence and qualified probes

Full screenshot provenance, action transcripts, host inspection output, fixture hashes and per-build scope are in FEATURES48-RESULTS.json. Session48 includes historical pre-clamp charts; session49 images are the final visual acceptance. A mistargeted doubleclick edit was undone and excluded. One remembered file-picker selection opened SHOWCASE rather than KSSUB; corrected KSSUB selection and later title/content are the accepted import. Automated colon entry in a range field failed; accepted single-cell selections and recalculation screenshots establish WK1 behavior.

Clipboard transfer, EPS and GeoWrite/GeoDraw pasting are tested separately by runtime99. This report makes no claim for other video modes or GEOS releases.

Session50 uses the same final application SHA256 as49 and tests chart keyboard focus/return. Restarting already-terminated49 left GeoManager busy; that orientation probe is excluded, and fresh isolated50 is the accepted follow-up.
