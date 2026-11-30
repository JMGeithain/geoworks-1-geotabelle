# GeoSheet v0.2 native runtime investigation

These are intermediate candidates, not release acceptance. Tests use isolated copies of the supplied GWSVGA installation, normal DOSBox host-folder mounting, original native kernel/UI/Motif, Generic Mouse, 1024x768 true color. Screen evidence is an unaltered lossless crop of the X11 framebuffer, viewport (128,66)-(1152,834). The original installation is untouched.

| Run | Exact candidate / delta | Actual result |
|---|---|---|
| enhanced-v1-load26 | 77e18968aa18c2c99d009223ce897e48f7e7ac43f4da3db1caa12bb2ce7d8662, 16KiB stack | Native first Open of v1 DEMO.GSS succeeded; currency/formulas grid visible. action-06-v1-loaded-viewport.png |
| enhanced-clip25 | same77e, 16KiB | First toolbar Open, SHOWCASE.GSS selected explicitly: fatal kernel bad handle. action-04-showcase-loaded-viewport.png |
| enhanced-stack27 | cf3c014f3485289e94acd035d9aec29e37013073ca403e43b0773eefbecd73e2, header-only32KiB stack | SHOWCASE v2 rendered full Sans12, blue/white bold headers, green profits and red percentages. action-02-showcase-actual-loaded-viewport.png. Subsequent out-of-view drag froze guest; helper homed through negative coordinates while button held, so not a valid in-view drag test. No clipboard result. |
| enhanced-copy28 | samecf3c,32KiB | SHOWCASE copied asDEMO.GSS opened; toolbarCopy A1 updated internal-copy status. GlobalF2 switched Welcome. Clicking WelcomeAdvanced relaunched startupGeoSheet and fatal kernel Breakpoint hit. No editor paste result. |
| enhanced-manager29 | 71e3326b42f2931955964a8fb3ea8f41faf758eaa42496f72e9e442198451b88; toolbar group enable/disable queued | Original GeoManager startup and native GeoSheet icon launch succeeded. SHOWCASE v2 copied asDEMO.GSS loaded. Immediate toolbarCopy A1 caused fatal kernel Array index out of bounds, before any drag or menu. action-13-copy71-singlecell-viewport.png. |

The exact SHOWCASE source used above is1655bytes, SHA256134c760fb6476dd56547f009e378abf1c419ff6f27bf3769a26c0acc032ee37d. Names are changed only in test copies to control old native file-picker sorting; content is identical.

The initial automaticNew can create a temporary SHEET entry in the native document picker. Selecting that missing file shows an ordinary Could not find SHEET dialog; this is not the kernel failure. Recovery and explicit SHOWCASE selection were captured in stack27.

No native external clipboard paste, seven-chart acceptance, finalGSSv2 save/reopen, or EPS acceptance has yet been claimed in this investigation.

## Repeated chart/edit run

`enhanced-features30` uses exact71e, direct GeoSheet startup. Native doubleclick B2 editing appends to the existing value until the user deletes/replaces it, as expected. The test typed1250 after1200 and therefore produced12001250; dependent profit/margin and all seven charts recalculated to that actual value. All seven chart buttons rendered real native graphs: column(action13), horizontal(action16), line(action19), pie(action22), area(action25), scatter(action28), stacked(action31). These show mode execution but are not final presentation screenshots because of the deliberately retained edit text.

After those seven modes, Escape and a further doubleclick/edit sequence caused **Fatal error in kernel: handle table is full**, then exited to DOS. Evidence `enhanced-features30/action-14-edited1250-recalculated-viewport.png`. Subsequent captures from that run are DOS/error screens and must not be used as chart proof. No clipboard, out-of-view drag, menu popup, or app switching occurred before this exhaustion. Native paint/graphics lifecycle remains under investigation.

## Original Viewer clipboard control

`viewer-clipboard-control31` retains the unmodified supplied VIEWER.GEO (SHA256 3d433a39c455a9cea242763dad0e3f681b4196fb7b1a75a08ca47e1aa8aa4a30), GeoWrite, GeoDraw, kernel/UI/Motif. Original GeoManager launched Viewer from its native icon. Viewer opened DEMO.WQ1, selected all and copied via Ctrl+Insert. The titlebar Express application list switched to GeoManager, which launched each original editor. New documents received the clipboard via Shift+Insert. Both original editors pasted worksheet data successfully: `action-09-viewer-pasted-into-write-viewport.png` and `action-08-viewer-pasted-into-draw-viewport.png`. This confirms the worksheet text clipboard and editor switching route; it does not validate GeoSheet's new VM/GString adapter.

The original EPS control was not executed: BUDGET.EPS was added on the host after DOSBox had cached the mounted directory, so the native EPS picker listed no files. The next run includes both EPS fixtures before emulator startup. No original EPS-copy result is claimed.

## Original EPS graph clipboard control

`viewer-eps-control33` supplies BUDGET.EPS before emulator startup. The original Viewer loaded and rendered the colored hatch-filled Expenses pie graph. Ctrl+Insert returned and the Express application menu remained responsive. Original GeoWrite and GeoDraw both pasted the graph via Shift+Insert. Evidence: `action-07-original-budget-eps-viewport.png`, `action-08-original-eps-pasted-write-viewport.png`, `action-09-original-eps-pasted-draw-viewport.png`. This validates the original VM/GString graph clipboard route under this exact runtime.

## CLD and Copy phase diagnostics

`enhanced-cld32` uses bb9a556c6bfe6478b87517ef1b1f084c3c94fb46fd4aec4547c9b7c8fa5abecb with native/C direction-flag guards and reduced pointer repainting. SHOWCASE loaded. First toolbar Copy did not complete or update its status; later Express and globalF2 could not change the screen. This is a hang, not a successful copy or a fatal-popup result.

`enhanced-phases34` uses diagnostic e17b3bb949315e4b8180c23ebb21523d80edd6e6eb28ab342d60fb6ac21583ad. Its own-window8x8phase marker remained **blue phase1**, before the C app_command(COPY) call; phase2 after C was not reached. The saved framebuffer has64pixels RGB(0,0,170) in the marker. Evidence `action-10-copy-phase-marker-viewport.png`. Consequently no native VM/GString creation or registration had been attempted at the observed hang; the internal C cell-copy/allocation path is the immediate diagnostic target.

## Additional no-copy import probe

`enhanced-import35` reuses immutable bb9a. First native BALANCE.EPS Open/render succeeded (`action-06-native-balance-eps-viewport.png`): Harbor Bay assets pie, title/subtitle, labels, percentages and solid colored sectors. Clicking toolbar Open again produced a fatal kernel bad handle before a second file was loaded. Later BUDGET/WK1-named screenshots still show BALANCE and the fatal popup; they are failed probes, not evidence of those formats. No Copy, drag, cell edit or popup menu occurred before this second-Open failure.

## Original Viewer document flow

`viewer-flow-control36` successfully opened BALANCE.EPS, File→View BUDGET.EPS, then File→View DEMO.WQ1 in one unmodified native Viewer session. Each title/content was verified. Evidence: `action-04-original-balance-eps-viewport.png`, `action-12-original-budget-eps-viewport.png`, `action-20-original-wq1-after-two-eps-viewport.png`. There was no fatal error or hang. This is a native Viewer multiple-document View control; GeoSheet uses its own single-document FileBox flow.

## Application activation and automation qualifications

`enhanced-compact37` (ff2ce7) fixed the internal-copy hang: Copy returned and the Express menu opened. Its later clean-DOS capture was initially labeled a paste attempt, but no intermediate editor frame was captured, so it does not establish a replay failure. `enhanced-isolate38` showed that DOS exit happened while selecting GeoManager before any editor launch. The menu pointer helper may be affected by popup confinement; this probe is qualified.

`enhanced-keymenu39` selected GeoManager visibly with keyboard Down, then Enter led to a Rebooting in2seconds screen before editor launch. This eliminates that particular mouse-targeting ambiguity but still does not test clipboard replay. The exact VM files and runtime are retained.

`enhanced-nocopy40` never completed the styled document Open; its later switch actions are invalid controls. It remained blank/disabled after an additional10seconds.

On da7b4687276a500fac8b8f2813bf51b7b30368f74b1a55f5001e0584a7bf6721, `enhanced-blank41` successfully switched a ready blank New document to GeoManager. Double-clicking the World icon afterward launched a second instance at(40,30), rather than activating the existing app. Any later fixed-coordinate toolbar actions in that second instance were invalid and are excluded.

`enhanced-stage42` uses the Express application list for both directions: ready blank GeoSheet→Manager→existingGeoSheet all succeeded, retaining the first window at(10,10). The native first Open picker starts in GWSVGA with DOCUMENT selected; Enter enters that folder. The next picker explicitly selected original v1DEMO.GSS. That Open did not finish: titleDEMO, blank Newworkbook grid, disabled toolbar, and a partial former-dialog white rectangle. Therefore no v1switch result is claimed. A dedicated DocRead phase diagnostic is required next.

## DocRead phase isolation

Diagnostic16dc292de6fc79b163ac16009e004e7a1b0eb62cd0a2915d443d2124071fc348 adds private markers around NativeDocRead. Fresh firstOpen `enhanced-read43` loaded v1DEMO and reached **brown phase6 after ViewEnabled**, with full table/currency/formulas. After a separately verified ready blankGeoSheet→Manager→existingGeoSheet roundtrip, `enhanced-read44` explicitly selected the same v1file and stopped at **green phase2 before C app_load_stream**, never reaching phase3 after C. This excludes the later Repaint/ViewEnabled calls as the observed hang location. Root identified inherited movable bridge resource2 with rawCS callback addresses retained in AppHost/Painter; fixing that resource residence is the next concrete candidate, not yet validated here.

## Fixed callback resource and graphics text state

Candidate0c84a0ea794f4881b8764115f6e5b91d19974232b905164de82ecc1f6b2f674a makes the native bridge resource2 fixed. `enhanced-fixed45` passed blankGeoSheet→Manager→existingGeoSheet→v1Open, v1→Manager→existingGeoSheet→styledSHOWCASE Open, then A1Copy→keyboardManager activation. All earlier measured stale-callback symptoms disappeared in this staged session. Original GeoWrite and GeoDraw launched while GeoSheet remained resident. Both pasted the A1graphics payload without failure. GeoDraw displayed the full whiteMonth label in its blue cell; GeoWrite clipped the label at the upperedge. The differing replay results motivate explicitly recording text-reference mode in the GString rather than shifting C coordinates.

Candidate3a64d98ae69b3ca58b7110a9bee1e3a476ec096bfa57d3f1e94ecfba4d261515 was stopped at native-owner request after toolchain validation found a falsepositive relocation from magic-byte scanning. `enhanced-final46` made no paste attempt and is excluded from visual/release acceptance. Exact assembler-labeled fixup offsets are being implemented; no release-ready result is claimed yet.
