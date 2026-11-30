# Native FileBox Open criteria

Target: supplied `GWSVGA` runtime, kernel 622.3, UI 693.0, Motif 693.1.
The current document scaffold copies the native NOTEPAD FileBox rather than
replacing its file selector with a modern API object.

The current FileBox already accepts ordinary DOS files. No filter patch is
recommended without an actual failing enumeration case.

| Native evidence | Result |
|---|---|
| Original NOTEPAD FileBox payload word `+B6` | `D018` |
| UI R7:0BEB generic criteria getter | Reads word `Gen-part+AE`; the initial Gen part is payload+8 |
| MOTIF R26:021A..0259 Open-dialog setup | Copies FileBox generic data `+14`, length AD, into the native selector |
| MOTIF R31:0693..06CB | Maps criteria high bits 80,40,20,10,08,04 directly into FileEnum search flags |
| FileEnum search flag 40 | Ordinary non-GEOS/DOS files; D0 includes this bit |
| Token words at initial payload+B8 through C3 | All zero in native Notepad FileBox |
| Filename mask at Gen-part+C7 / payload+CF | Empty in native Notepad FileBox |

`D0` includes directories (80), ordinary DOS files (40), and GEOS data files
(10). It excludes GEOS executables (20), which is suitable for document Open.
The low bits 18 should be preserved; their complete role was not needed for this
assessment and has not been assigned a speculative name.

The supplied source `Include/fileEnum.def` independently names the high-bit
search-flag sequence DIRS, NON_GEOS, GEOS_EXECS, GEOS_NON_EXECS. Modern object
field offsets were not used to locate the native field: native UI and Motif
instructions establish the offset and bit propagation directly.

Runtime Open of `DEMO.GSS` has been reported successful by the parent agent.
Actual WQ1 visibility/opening remains the runtime test. If a DOS `.WQ1` file is
missing from the list, first check the selected native directory and the actual
file placement; no extension restriction was found in this template.
