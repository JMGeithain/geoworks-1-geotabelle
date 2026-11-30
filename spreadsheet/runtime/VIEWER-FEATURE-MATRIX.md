# Original Quattro Pro Viewer: observed native feature matrix

Inventory of the unchanged native `VIEWER.GEO`, SHA-256
`3d433a39c455a9cea242763dad0e3f681b4196fb7b1a75a08ca47e1aa8aa4a30`.
The runtime copy is `viewer-inventory21`, using the original BUDGET.WQ1.
Screenshots are external framebuffer captures, losslessly cropped to the
1024x768 native viewport. The original installation is unchanged.

| Area | Actual Viewer feature | Evidence and implication |
| --- | --- | --- |
| Native viewing | WQ1 spreadsheet, EPS chart, and Lotus WK1 formats | File chooser strings and native embedded Help; these are viewing formats. |
| File menu | New, View, Open, Close, Exit | `action-04-file-menu-viewport.png`. Native Help says New/Open invoke external Quattro Pro; View reads inside Viewer. |
| Editing/calculation | No native cell or formula editing | Native Help explicitly requires external Quattro Pro. GeoSheet's editable cells and recalculation are enhancements. |
| Save/Save As | No Viewer Save command | Absent from actual File menu; external DOS editor owns saving. GeoSheet needs its own native document controller. |
| Charts | Displays separate EPS chart files | Native Help says WQ1 graph settings are not directly read as charts. Matching basename.WQ1/EPS commands switch between documents. Chart generation is an enhancement. |
| Printing | No direct Print command observed | Actual menus have no Print item. Help's Graph Print/Write Graph instructions refer to Quattro Pro creating EPS, not native Viewer printing. |
| Clipboard | Copy, Ctrl+Ins; Select All | `action-07-edit-menu-viewport.png`. Help describes selecting spreadsheet text or copying the active graph into GeoWrite/GeoDraw. Rich text/vector transfer needs separate runtime verification. |
| Spreadsheet range | As much as possible within page size, or explicit block | `action-03-spreadsheet-range-dialog-viewport.png`: starting cell field, block endpoints, with maximum IV8191 shown. |
| Page size | Standard/custom width and height, portrait/landscape, four margins | `action-04-page-size-dialog-viewport.png`. Its explanatory text ties width to GeoWrite pasted cell borders. |
| Column widths | Proportional to file widths, or fixed tab spacing | `action-04-column-widths-dialog-viewport.png`: fixed choices1inch,0.5inch,1cm. Embedded Help says proportional uses up to25custom tabs; fixed supports wider sheets. |
| Cell borders | As In File or None | `action-03-cell-borders-cascade-viewport.png` confirms both choices. |
| Fonts | Installed font list and More Fonts dialog | `action-13-fonts-menu-viewport.png`: nine installed faces in this runtime. |
| Font size / sheet zoom |10,12,14,18,24,36,54,72points and Custom Size | `action-16-sizes-menu-viewport.png`. Help says changing size scales spreadsheet rows and columns. |
| Graph zoom | Fit in Window | Embedded Help; changes viewing scale, not exported graph dimensions. EPS rendering and its Fit command were not exercised in this inventory. |
| Preferences | Advanced Options; Save Advanced Options | Actual Options menu. Strings include confirmations, overflow/clipboard warnings, and external Q.EXE path/arguments/extension configuration. |
| Tool box | Floating six-button tool box; Show Tool Box command | Visible in screenshots. Buttons5and6 are confirmed More Fonts and Custom Size; first four are not runtime verified in this inventory. |
| Windows | Overlapping and Tiled; active document list | `action-22-window-menu-viewport.png`. Also Edit Spreadsheet, matching spreadsheet, matching chart. |
| Help | Built-in Viewer Help | `action-19-help-menu-viewport.png`; the embedded text was inspected directly from the supplied geode. |

A Viewer-parity claim must distinguish native Viewer display and transfer
controls from Quattro Pro editing, printing, and chart generation. Copying its
menu labels alone would not supply those external-editor features.


## Completed runtime evidence and scope

- All seven top-level menus were captured.
- Spreadsheet Range, Page Size, Column Widths, Cell Borders, and Advanced
  Options controls were opened and inspected.
- Toolbar button5 opens More Fonts; button6 opens Custom Size. Their native
  dialogs were captured, including font sample and point-size spinner.
- Choosing18point and URWSans actually changes the complete spreadsheet and
  ruler/row/column geometry. This is a global display setting.
- A range-application attempt encountered the original Viewer's page-size
  warning; a successful range change is not claimed.
- Clipboard paste into another application, actual EPS rendering, first-four
  toolbar execution, and printing were not exercised. Native Help and menu
  inspection establish their stated scope, but do not prove implementation
  parity in the enhanced application.

The inventory is complete. No enhanced-candidate behavior has been tested in
this run. Display99 is reserved for later implementation validation.
