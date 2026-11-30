# Native Viewer toolbar inventory

Read-only inventory of the supplied Ensemble1.2 `WORLD/VIEWER.GEO`, kernel622.3,
UI693.0. Exact chunk payloads and references are recorded in
`VIEWER-object-inventory.json` and `VIEWER-structure.json`.

The actual Viewer toolbar is the floating toolbox in resource13. It has six
buttons. It does not provide New/Open/Save toolbar glyphs or chart-type creation
buttons. Its matching-chart command views a separate EPS file; chart creation
belongs to the external Quattro Pro application. A GeoSheet chart toolbar must
therefore connect original artwork to GeoSheet's own process commands.

| Native object | Role |
|---|---|
| R13/chunk22, UI export50 | Floating toolbox root Interaction,29-byte payload, final byte4A |
| R13/chunk24 | Root hints:403C,403E,403D,403F,4037,4041 |
| R13/chunk26, UI export50 | Horizontal child Interaction, final byte02 |
| R13/chunk28 | Row hints:402B,403C,403E,403D,403F,4037 |
| R13/chunk2A, moniker2C | Edit Spreadsheet |
| R13/chunk2E, moniker30 | View Matching Spreadsheet |
| R13/chunk32, moniker34 | View Matching Chart |
| R13/chunk36, moniker38 | Spreadsheet Range |
| R13/chunk3A, moniker3C | Fonts |
| R13/chunk3E, moniker40 | Sizes |

The first four controls are UI export45 (69decimal), a native subclass of the
UI-export44 GenTrigger. Their40-byte payloads extend the34-byte trigger layout
and participate in Viewer's display-group command routing. The last two are
ordinary34-byte UI-export44 GenTriggers opening native font/size interactions
with message4197. Copying the40-byte controls unchanged would retain Viewer
object references and command semantics; GeoSheet should use ordinary native
triggers with explicit GeoSheet process output instead.

The six monikers are18-byte native moniker lists with three display variants.
They refer to native graphic chunks in resources32,35,36. These are safe sources
for the corresponding Viewer symbols, but their action does not imply editing
or graph generation. GeoSheet's pinned original GeoCalc and Spreadsheet15px
bitmap artwork can instead be wrapped in the same native1.x graphic format.

A minimal reusable toolbar row can clone R13/chunk26 and its hint payload,
then contain native UI-export44 triggers. Keep the native child/sibling links
and use real bitmap moniker lists. A docked row can be inserted before the
GenView; a floating toolbox additionally needs the root Interaction and native
window-list registration. The row's horizontal layout is observed in the
supplied application; the exact names of all hint constants are not assumed.

Desktop app moniker family in BOUNCE resources5..10 is:

| Resource | Native type | Size |
|---:|---:|---|
|5|61|48×14, small CGA monochrome|
|6|61|64×18, large CGA monochrome|
|7|41|48×30, small monochrome|
|8|46|48×30, small color4|
|9|41|64×40, large monochrome|
|10|46|64×40, large color4|

These are not tiny mono/color pairs. Some corresponding Viewer large/CGA
app-icon variants are blank. The separate icon proposal uses the complete
pinned GeoCalc desktop artwork family while preserving the proved native
BOUNCE moniker-list selectors and resource flags.
