# Native Ensemble 1.2 object and document controls

This work targets the supplied runtime at `pm-backport/target-original/GWSVGA`:
kernel protocol 622.3, UI protocol 693.0, Motif protocol 693.1. It does not use
the current PC/GEOS 2.x UIC object layout. Source originals are not modified.
All offsets below are hexadecimal and refer to object payloads, excluding the
two-byte chunk-length word, unless explicitly stated otherwise.

## Resource assembly

`build_object_scaffold.py` takes the original BOUNCE interface/application
resources and copies native menu/trigger instances from NOTEPAD. Its resources
are consumed by the native geode packer. A generated object resource is not
itself a complete application.

| Item | Native layout / evidence |
|---|---|
| Interface resource | Resource 3, flags 145A, Primary chunk 24, View chunk 38 |
| Application resource | Resource 4, flags 145A, App chunk 22 |
| Explicit resource relocation | `23 00 00 00`: resource-handle relocation at offset zero |
| UI class encoding inside object block | word 3000 followed by UI export ordinal |
| Same-block object handle | 4000 |
| Cross-resource handle | 1000 OR resource index |
| Native process output pseudo-optr | chunk 0000, handle 1000 |
| Final sibling | parent chunk OR 1, then parent block handle |
| Chunk allocation | Four-byte alignment, length includes the two-byte length word |
| Empty allocated handle | FFFF; zero denotes an unused handle |
| Chunk flags array | Chunk 20, one byte per handle-table entry |
| Object/static chunk flags | 03 / 02; native BOUNCE View uses 07 |

An unmodified round trip through `Block.pack()` reproduces BOUNCE resources 3
and 4 byte for byte. Copies are in `ab/`. Initial two-byte alignment and treating
FFFF as an unused handle prevented application startup; both errors were fixed.
The parent/runtime agents confirmed the corrected menu resource boots.

Native class references copied from the originals:

| UI export | Object used |
|---:|---|
| 58 | GenPrimary |
| 4B | GenView |
| 47 | GenApplication |
| 50 | GenInteraction |
| 44 | GenTrigger |
| 2C | Native document FileBox, named here by role |
| 61 | Native model document controller, named here by role |
| 62 | Document factory class stored in the model controller |

The menu's Interaction word at +18 must reference the native hint payload
`05 40 04 00` (hint 4005). Copying the native Interaction while clearing this
pointer produced vertically arranged inline buttons. The generator now copies
the hint. The final Interaction byte 02 alone does not produce a popup.

Custom menu actions use 0C00 through 0C07. These are separate from the native
document-control command protocol. The latest generated chunk numbers and
relocation lists are in each `object-scaffold.json`; callers should use that
metadata instead of assuming chunk addresses.

## Native document resources

NOTEPAD contains a native FileBox at resource 7/chunk 28, 225-byte payload,
and a native model controller at resource 6/chunk 22, 52-byte payload. The latter
embeds the UI-export-62 document class. The FileBox owns the native File menu,
New/Open dialogs, and Save As filename dialog; the process supplies content I/O.

`build_document_scaffold.py` offers two variants:

* `document-scaffold/`: model controller merged into UI resource 3/chunk 80.
  This is an isolated execution probe and changes controller thread ownership.
* `document-process-scaffold/`: `--controller-resource 13` preserves a separate
  process-owned OBJECT resource with flags 041A. FileBox is resource 3/chunk 2A;
  model controller is resource 13/chunk 22. This is the preferred final layout.
  The geode packer must append `DOCUMENT.bin` with the supplied manifest flags
  and relocation record, after C code/data resources 11 and 12.

The proposed native filename is `Sheet.GSS`. A separate Transfer popup exposes
Import WQ1 (custom process message 0C03) and Export WQ1 (0C04), followed by the
Graph popup. The custom native FileBox menu handles document operations itself.

| Native instance | Fields retargeted |
|---|---|
| FileBox UI export 2C | +D9 no-file name chunk; +DB default filename chunk; +DD/+DF model controller optr |
| Model controller UI export 61 | +22 document base-name chunk; +24/+26 document class; +28/+2A process output; +2C/+2E FileBox optr |

The model controller's original resource has no UI flag. Its process-thread
ownership should be preserved for the final application, even if the merged
dialog probe happens to work.

The UI command meanings were verified from actual labels and trigger methods
in MOTIF resource 49, and from their specific-UI class method tables:

| Native FileBox command | Message |
|---|---:|
| New | 4200 |
| Open | 4201 |
| Save | 4202 |
| Save As | 4203 |
| Close | 4204 |
| Revert | 4205 |

Do not send FileBox commands to the model controller merely because method
numbers overlap. In particular, the model controller's 4203 handler forwards
4202 into its document close path. The actual FileBox 4203 handler is MOTIF
resource 26:0358 and opens the native Save As UI.

Process callbacks recovered from NOTEPAD's actual native process class:

| Callback | Native Notepad behavior / contract |
|---:|---|
| 0123 | New: records CX:DX document optr, clears content, returns CF clear |
| 0124 | Read: BP is already-open GEOS file handle; records CX:DX optr; returns CF clear on success |
| 0125 | Ordinary Save: common write routine with BP current handle, returns AX=FFFF while preserving write carry |
| 0128 | Save As preflight: returns AX=FFFF, CF clear; may be called again with new opened handle in BP |
| 0129 | Save As/new handle: BP is already-open new file handle; truncates and writes content, then calls kernel ordinal 54 |
| 012A | Returns CF clear |
| 012B | Calls read with errors suppressed |
| 012C/012D | Close/revert transitions; 012D may write dirty contents; exact symbolic names not asserted |

The application should let the controller open and close these handles.
Native NOTEPAD marks its document dirty by sending 4208 to its model-controller
object with CX=DX=0. It is not the FileBox Save As command.

Read failure is indicated by carry, not by returning a file handle in AX.
Notepad does not normalize AX on its failure paths; some failures leave the
last UI/status result. The native model's common callback wrapper at MOTIF
resource 26:E4F..ECC replaces callback AX with saved BP at EC7, then the Open
caller at 10FC tests carry only. A callback returning AX=0124 with CF set is
therefore not itself a bad-file-handle condition. The callback optr is also
explicitly established by wrapper EDB: CX is the document object's actual block
handle and DX its chunk. Detach callback 012D uses this same wrapper while the
document is still live, just as native Notepad expects for its 420D dirty query.

Native Save As forwarding is FileBox 4203 (opens dialog), dialog Save 2205,
model controller 4205, translated document-instance 4206. The final document
handler at MOTIF resource 26:11C8 performs preflight 0128, creates/opens a new
file, closes the previous handle, installs the new filename/handle, then calls
0129 at 12C8. Ordinary FileBox Save 4202 forwards controller 4204, translated
document-instance 4205, which calls 0125 at 1564. This distinction matters when
choosing a serialization format.

The native DOS ordinary-Save path calls 0125 on the existing handle without
creating a temporary file or backup. A failed/short application write returns
carry to the controller, which ends busy state but performs no rollback.
Matching Notepad's truncate-and-write behavior therefore does not establish
atomic or disk-full-safe saves. Preparing serialization before truncation avoids
unsupported-format destruction, but is a different guarantee from I/O rollback.

Save As cancellation sends FileBox 420B from dialog trigger chunk 9E. The FileBox
forwards model-controller 4216; no application-process cancellation callback was
found. Therefore a persistent pending-export flag alone can survive cancellation.
The integrated bridge can choose its serialization from the document's current
filename instead: send 420E to the actual document optr received in CX:DX during
callbacks, with a destination buffer in CX:DX. The native implementation copies
36 bytes of basename (following the final backslash), preserves buffer segment
CX, and does not rename the model. WQ1 extension can select WQ1; GSS can select
the native format.

The built Save As dialog template's filename GenText is chunk A4 (UI export
56). Native helper R26:0831 obtains a FileBox dialog optr from the specific
master-part. However, an attempted application-side direct SPEC read and text
prefill triggered native SingleStepFatal in runtime testing and was removed.
These internal implementation offsets are therefore not an approved application
interface. The integrated Export path uses the stock native Save As dialog;
the user enters a `.WQ1` filename. Filename-based serialization avoids a stale
export flag after cancellation.

`document-proof/DOCPROBE.GEO` is a native dialog execution probe. Its callbacks
return success but do not perform content I/O. It must not be presented as a
working spreadsheet or used to save meaningful data. Runtime execution of the
native Save As resources remains a separate verification step.

## Enhanced native toolbar, menus, and range dialog

`build_document_scaffold.py --controller-resource 13 --toolbar` now emits the
enhanced R3 interface. The toolbar clones the supplied Viewer's R13:26 native
horizontal interaction and ordinary UI44 triggers from R13:3A. Its root is
R3:008C, always-available New/Open group is 008E, and document-dependent group
is 0090. Save belongs to 0090. The process must enable/disable 0090 alongside
the document view. The four document menus are Edit 0102, Format 0124, Font
016A, and Graph 003A. Page presets cascade from Format through interaction
01B4. No Viewer application-specific class or display-command routing is
copied.

The toolbar's Edit and six chart glyphs use original pinned GeoCalc artwork,
re-encoded with native 1.x bitmap/GString headers. Other controls, including
the stacked-column command, use text monikers. Each graphic moniker list
contains native color, monochrome, and CGA alternatives. The six desktop icon
resources in `icon-proposal` likewise contain spreadsheet artwork instead of
Bounce artwork. These conversions preserve the source bitmap pixels/masks;
the CGA large desktop icon derives its rows from the original mono large icon.

Font command labels and IDs are checked against the supplied target font
files during generation, rather than inferred from current PC/GEOS headers.
Each file begins `BSWF`; word offset 8 is the ID and the name begins at offset
13: ROMAN.FNT is URW Roman/1000h, SANS.FNT is URW Sans/1200h, and MONO.FNT is
URW Mono/1A00h. Commands 0C30..0C38 select these families at 10, 12, and 14 pt.

The range dialog at R3:01D0 clones the supplied Viewer's manual New-file
dialog R26:22, including its explicit button-row pattern. The input at
R3:01D2 is a 57-byte native editable-text object (UI export 86), cloned from
Viewer R26:2E. Its initial text is `A1:D20` and its maximum is 31 characters.
UI export 85 is the 50-byte display-text base used for samples/instructions;
it is not the chosen editable input. Viewer's custom range-text class 6
derives from UI86 and is not copied.

Edit's Select Range trigger 01EC sends native 4197 directly to dialog 01D0.
Apply trigger 01D6 sends process message 0C3E; Cancel trigger 01D8 sends 419B
directly to the dialog. The Apply process handler obtains text with 2204,
CX:DX pointing to its buffer, and must terminate/clamp using the returned CX
length before parsing. It dismisses the dialog after a successful range
change. No automatic buffered-dialog callbacks are reused. In the original
Viewer range control, callback 019E applies and 019F cancels; interpreting
their object-field order as initialization/apply would be incorrect.

The generated enhanced resource has 79 reachable native UI objects. Static
validation follows every child/sibling chain, checks the terminal parent bit,
validates native same-block optrs/class exports, and verifies the stable 0090
document group. This establishes resource consistency; visible layout,
activation, and input handling require execution in the target runtime.

## Native file I/O

These kernel ordinals were established from the target routine table and native
code, including DOS function selection, not from modern export numbering.

| Routine | Ordinal | Native code offset / confirming instruction |
|---|---:|---|
| FileOpen | 34 | 12EC; AH=3D |
| FileCreate | 35 | 1344; create/open wrapper |
| FileClose | 36 | 1400; AH=3E at 140E |
| FileRead | 3A | 1079; AH=3F at 1084 |
| FileWrite | 3B | 1095; AH=40 at 10A0 |
| FilePos | 3C | 10BC; AH=42 at 10C3 |
| FileTruncate | 4D | 10C9; absolute seek, then zero-length write |

Read/write input: BX handle, CX requested byte count, DS:DX buffer, AL=00
for the native Notepad flags. Full transfer returns CF clear and AX=CX=requested
count. Helper 10B1 compares AX to requested CX. On a short transfer it exchanges
AX and CX, sets AX=0080, and retains carry from the comparison: CF set,
CX actual count. A driver/DOS error returns CF set and AX error; CX should not
be assumed to contain a useful actual count in that case. Reading exactly a
known size avoids mistaking an expected end-of-file short read for full success.

FilePos takes AL origin, CX:DX signed offset and returns DX:AX position. Native
Notepad uses origin 2 with zero offset, tests DX high word and AX low word for
size, then seeks to the beginning. FileTruncate uses CX:DX new length.

Kernel ordinal 54 is called after successful Notepad writes. Its exact symbolic
name was not proved here; it must not be confused with FileClose ordinal 36.

## Native mouse input

| Event | Message | Evidence |
|---|---:|---|
| Raw button | 0079 | UI resource 4:0355 comparison |
| Pointer movement | 007A | UI resource 4:000B forwarding |
| Keyboard character | 007B | Native Pane forwarding and Tetris process class |
| Start select | 00C3 | UI resource 3 mouse maps: raw button 0000 maps to C3 |
| End select | 00C4 | UI resource 4:03D6 increments mapped press on release |
| Adjust pair | 00C5/00C6 | Native two/three-button mapping tables |
| Menu pair | 00C7/00C8 | Native two/three-button mapping tables |
| Unmapped/other pair | 00C9/00CA | UI resource 4:0370 / 039F fallback |

Coordinates remain in CX/DX through native window transformation/forwarding.
The button press path tests BP bit 80. A handler that consumes an event returns
AX=8000: this is independently confirmed by native GROBJ Ptr handlers,
including export 3/resource 8:0353 and export 4/resource 13:0247, each immediately
returning far. This is the native processed flag, not a modern API guess.

The initial C9/CA assignment was corrected after tracing the complete mapping
table: C9 is only an unmapped fallback. The normal left-button mapping is C3 in
all three native default tables at UI resource 3:098B (one button), 09CA (two),
0A18 (three). Each begins with an eight-byte header and five-byte entries; the
first entry is raw button word 0000, action word 00C3, flags byte 00. Specific
Port class at MOTIF dgroup offset 13FF handles C3 at resource 18:0361, grabs
focus/target, then forwards through 019D. That Port's C4 handler is 019D.

BOUNCE's animation View is initially not focusable. Its payload word +2E is
8000; native TETRIS's main keyboard View has 8818 and its preview View 8808.
MOTIF Pane handler 418E at resource 18:0826 specifically tests Gen-part+26
bit 0010 before requesting focus (upstream message 206C). The Gen part initially
starts at payload+8, so generators set payload+2E bit 0010 while retaining the
other BOUNCE flags. An explicit native message 418E to the View requests focus.
Native TETRIS filters keyboard releases with DL bit 01; printable input has
CH=00 and special keys CH=FF (resource 3:04AB..04D1).

No runtime claim about working cells, dialogs, file round trips, or charts is
made by these resource and ABI notes. Those require the integrated application
and the runtime agent's execution evidence.

## Integrated save/lifecycle correction

Bind the active document optr from CX:DX only in process New123 and Read124.
Native Notepad binds it at R2:00F6 and 020C; its Write125/Save129 wrappers do
not update that binding. The integrated bridge queries the existing bound
model with AppDoc420E to choose GSS or WQ1 from its current filename.
Do not overwrite the binding from save-callback arguments. Save As updates
the bound model's name; it does not require replacing the saved optr.

Before constructing the C far state argument, restore ES to the native
DGroup after FilePos. An earlier segment value must not be relied on across
the kernel call. The targeted correction was actual-runtime tested with
Open GSS, edit B2, ordinary Save, Close, and Open the same file in one process;
the reopened values and dependent formulas were correct. See the top-level
validation record for the final hash and screenshot evidence.

Pending cell edits must also mark the native document modified. The process
notifies the existing UI97 manager with 4208 after printable input and
Backspace, before Enter commits the cell. This keeps stock File/Save enabled
so its callback can run app_prepare_save and accept the pending edit.
