# GeoSheet0.2 native runtime acceptance

Final application SHA256: `84bbfe624108f129281de28fc9c79b0773f58d3fa47227feb9062ee1e422eb87`.

**PASS for the supplied runtime as a development release.** The application runs as a native GEOS1.x geode from an ordinary DOSBox mounted host folder. All evidence is from actual DOSBox/X framebuffer captures, cropped without changing the UI or results.

## Environment and scope

Original supplied Pro1.2 runtime in isolated test copies, native kernel622.3/UI693.0, configured S24_1024 1024x768 TrueColor driver, DOSBox Staging0.83 normal core/20,000cycles/16MB. Startup is GeoManager, with GENMOUSE calibration in the test copy. Original runtime directories were not edited. Display99 profiles enhanced-defaults49 and enhanced-eps50 own clipboard/EPS checks. Display100 profiles accepted-features48/49/50 own disk/formula/WK1/seven-chart checks.

## Actual accepted behavior

| Check | Result and build |
|---|---|
| Native application identity | Final84bb desktop icon appears beside original apps; native menus/toolbar and styled worksheet render. |
| Cells and native input | Real pointer drag selects A1:D7 on final84bb. Historical0b656 native editing changes B2 from1200 to1250, D2 recalculates450, E2 becomes36.0%. |
| Native files | Historical0b656 SaveAs/Close/Open creates EDITED48.GSS with formatting and formulas. Final84bb independently opens that actual file and displays live D2 formula. |
| WQ1 interoperability | Native0b656 exports EDITED48.WQ1, reopens it with12live formulas, and the unchanged original Quattro Pro Viewer opens it. Output files and hashes are in FEATURES48-RESULTS.json. |
| True WK1 | Native0b656 imports actual0406 KSSUB.WK1:85cells/eight live formulas. Editing C4 makes dependent N3/O3 recalculate zero. |
| Seven charts | Final84bb renders Column, Horizontal Bar, Line, Pie, Area, Scatter and Stacked Column from the six-category/three-series range. Pie uses the first numeric series; scatter uses the first as X and the other two as Y. Numeric X-axis2400 labels are complete. |
| Chart return | Final84bb returns to styled grid after click inside chart followed by Escape. Toolbar retains keyboard focus until View is clicked. |
| Internal cells | Native0b656 CopyA1:D7/PasteA10:D16 adjusts relative formulas; Undo restores blank destination. |
| Worksheet graphics | Final84bb single A1 and fullA1:D7 copy into original GeoWrite and GeoDraw. Full table has complete glyphs, blue/white headings, white fills, borders and green profits. |
| GeoDraw replay regression | Final84bb full table pasted over a pre-existing selected A1 object. Opaque fills, borders and text all survive. The exact case that failed before explicit masks/mix now passes. |
| Chart graphics | Final84bb Column chart copies into both original editors. Draw shows complete six-category chart and legend. Write retains source dimensions and clips the oversized graphic at portrait text margin. |
| EPS charts | Final84bb opens BALANCE.EPS then BUDGET.EPS in the same live session and copies each into both original editors. Draw shows every title/label, colored slice and shadow. Write uses its existing portrait margins. |
| Application lifetime | Repeated Express activation of existing applications, stored styled document loads and external Copy/Paste all succeed with resident native callbacks. |

## Fixes established by real integration tests

The inherited Bouncer bridge resource was movable while the C host/painter stored physical CS callback pointers. After application switching/heap movement, these addresses could become stale. Making resource2 fixed (0A80) resolved measured after-switch Open/Copy failures. Large full-sheet clipboard allocation was replaced with a compact selected-cell snapshot and fallible optional allocation. Native graphics recording explicitly sets top-reference text, solid line/area/text masks, unit stroke and COPY mix so replay does not inherit destination editor state. Exact assembler labels now define relocation offsets. The final C chart change clamps numeric X-label anchors so the last digit stays visible.

The final full-table GeoDraw regression screenshot is `enhanced-defaults49/action-11-full-table-draw-defaults-viewport.png`. It was captured with the prior A1 object selected, rather than only on an empty drawing. Original Viewer sheet/EPS transfers were independently exercised as native controls during investigation; see V02-INVESTIGATION.md and VIEWER-FEATURE-MATRIX.md.

## Provenance and practical limits

The final screenshot index is `spreadsheet/release-screenshots-v02.json`; each entry records its originating application hash and screenshot hash. FEATURES48-RESULTS.json/.md retain exact edit/save/export/WK1 outputs and per-build evidence. Historical0b656 disk/input/internal-clipboard checks are not relabeled as final84bb tests. Final84bb independently repeats edited-GSS reopen, all seven charts and complete external clipboard/EPS coverage.

- Development release for the supplied Pro1.2/GEOS1.x runtime; this is a new native spreadsheet, not the complete GeoCalc2.x application.
- Actual emulator acceptance used one configured 1024x768 TrueColor SVGA desktop; CGA, Hercules, other video modes and other GEOS builds were not retested here.
- External Copy transfers native GEOS graphics, including worksheet pictures; it does not create editable rich-text tables or an editable spreadsheet inside GeoWrite/GeoDraw. Internal cell clipboard separately retains formulas.
- Large chart/EPS graphics retain source dimensions. Original GeoWrite portrait text width clips their right side at its text margin; no automatic destination fit is implemented. Complete labels are visible in original GeoDraw.
- Chart geometry matches six selected categories/three series in supplied fixtures; chart toolbar choices keep toolbar keyboard focus. Click inside the chart before Escape to return to grid.
- EPS support is a bounded reader for the supplied Quattro chart dialect and is read-only; no general PostScript interpreter or EPS writer is claimed.
- Classic WQ1 output preserves supported values/formulas/numeric formats; GSSv2 carries native appearance such as font/style/colors/page settings. Older WK1 dialects0404/0405 and unsupported formulas are rejected rather than claimed compatible.
- The report does not claim exhaustive interactive coverage of every native font/width/page/range control or printer hardware. Styled font/color persistence and real drag selection are visibly verified.
- Native editing/SaveAs/WQ1/WK1/internalPaste/Undo were exercised on0b656. Final84bb changes only chart label bounds and explicit recorded graphic state; it independently reopens the exact edited GSS, draws all seven chart types, and passes worksheet/chart/both-EPS transfers in both editors.

## Reproduction

Use prepare_runtime.py to create a fresh isolated profile with startupGeoManager, seed fixtures before boot, then run run_headless.py with --x11-capture-only. Saved action/defaults49 and EPS50 JSON/JSONL transcripts reproduce actual pointer/keyboard actions. Native popup menus are selected by keyboard; the mouse homing helper must not be used while a popup confines its pointer. GeoSheet is reactivated through Express rather than launching a second instance from World. A final harness-only unsupported key name stopped defaults49 after its successful transfers; EPS50 was an independent clean run and stopped normally. No application error is inferred from that harness exception.
