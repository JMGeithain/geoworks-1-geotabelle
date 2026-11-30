# Borland BGI EPS viewer core

`eps.c` is a portable, allocation-free C89 decoder for the drawing body of
Borland BGI EPS graph files. It renders actual vector paths, clipped lines,
filled polygons and decoded text through the application's native painter.
It does not execute arbitrary PostScript and does not substitute a screenshot
for the input graph.

The two supplied Quattro examples are supported: BUDGET.EPS produces the
Expenses pie chart; BALANCE.EPS produces the Harbor Bay current-assets pie
chart. Both include colored elliptical pie sectors, side walls, leaders and
labels. Their graph data is external EPS drawing content, distinct from WQ1
internal chart settings. Import is a read-only viewing feature; this module
does not recover editable spreadsheet series from an EPS image.

## Origin and interoperability boundary

The supplied original QEPS.GEO has SHA256
`61c624f429fd035b0eb1a725aaf201227e1eeec70d00048d9f5f9086c7c7f275`.
Its recovered operator registry is at resource3 offsets0106 through0228.
It contains the BGI operators `CL OP MT LT CP NP SD SG TR LW DL TW TB SC SA
DOARC FE DB DF FP CO ST SH DO`, together with a small group of PostScript
stack/control names. The corresponding BGI procedures and operand semantics
are also included as readable PostScript definitions in the supplied EPS
files. This implementation was newly written from that recovered format
behavior; it does not embed original QEPS machine code.

The decoder requires an Adobe EPS signature, a Creator line containing BGI,
a numeric BoundingBox, and `%%EndProlog`. It skips the known BGI prolog rather
than interpreting its dictionaries, font definitions and procedures. It then
parses the BGI drawing language until `showpage restore`. Changing the prolog
to redefine those operators is outside the supported format. Unknown body
operators fail with `EPS_UNSUPPORTED` and their name in `EpsReport`.

## API

`eps_load(read, stream, document, report, work)` reads into caller-owned
temporary storage. The exact-read callback returns zero only when all
requested bytes are read, and nonzero for EOF/error. This decoder requests
one byte at a time because the generic callback supplies no total length or
partial-read count. The stream is bounded to 256KiB. Commit a loaded document
only after `EPS_OK`; a failed load can leave partial temporary content.

`eps_draw(document, left, top, width, height, painter, report, work)` fits the
BoundingBox into the requested viewport while preserving aspect ratio. It
uses the existing `ChartPainter` primitives, with optional styling through
`EpsPainter`. Callers must zero-initialize painter structures.

- `EpsPainter.font`, when supplied, receives original BGI font IDs, scaled size
  and original BGI attributes for a custom adapter.
- If that hook is NULL, `ChartPainter.font` receives mapped native GEOS IDs:
  1000hex Roman,1200hex Sans,1a00hex Mono, with bold1/italic2/underline4 style
  bits. Helvetica maps to Sans, Courier to Mono and Times to Roman. Less
  directly matched faces use a family substitute and report it.
- `EpsPainter.measure` can supply actual screen text widths. Without it,
  horizontal alignment uses an approximate metric and reports the fallback.
  Vertical anchoring uses an approximate ascender of0.75 times the font size.
- The native adapter owns the GState lifetime, screen clipping and font reset.
  Source clip rectangles are applied to geometry. A label crossing its source
  clip rectangle is reported with `EPS_WARN_TEXT_CLIP`; its final clipping is
  the native painter's responsibility.

`EpsDocument` is 23,566 bytes with the tested C layouts. It contains up to256
drawing commands,2048 points and4096 text bytes. `EpsWork` is10,096 bytes on
the host, approximately7024 with16-bit ints. Allocate those blocks separately
from the spreadsheet's existing large state. The core calls only pure string
and memory functions, contains no DOS/stdio/locale services, and uses its own
small cosine approximation rather than importing libm.

## Supported subset and limits

The supported drawing operators are the24 BGI operators listed above. These
specific restrictions apply:

| Feature | Behavior |
| --- | --- |
| Geometry | Source coordinates are quantized to1/20 PostScript point, in signed-short storage, approximately-1638 through+1638points. Each BoundingBox span is at most1638points. Paths have at most512 points. |
| Arcs | SA uses start/delta in sixtieths of a degree; DOARC uses degrees. Elliptical arcs are tessellated into straight segments of at most6degrees and report `EPS_WARN_ARC_TESSELLATION`. Sweeps over360degrees reject. |
| Polygon fills | Real scanline fills using the even-odd rule; the intended simple pie-sector and side-wall polygons are supported. Arbitrary self-intersecting/compound PostScript paths can differ from PostScript's nonzero-winding fill rule. |
| Line styles | Solid `[] 0 SD` is supported. Nonempty dash arrays or other dash phases reject. Widths are approximated with parallel clipped strokes, capped at16screen pixels; wider strokes report the approximation. |
| Fill styles | In the samples' `bgiRes=0` color mode, the BGI prolog itself makes nonzero FP styles solid in the selected fill color. Hollow0 is honored. Monochrome patterned fills (`bgiRes=1`, FP>1) reject. Solid gray rendering maps to the available16-color palette and reports quantization. |
| Colors | BGI palette indices map to the native16-color drawing palette, including BGI0white and15black. RGB-exact PostScript color reproduction is not provided. |
| Text | Balanced PostScript strings with escaped parentheses/backslashes and octal byte escapes; up to255bytes per label. The supplied ASCII labels are verified. No full pcVector glyph-reencoding implementation is provided. |
| Text positioning | Left/center/right and baseline/middle/top anchors are represented. Nonzero SH rotation rejects explicitly. Nonzero bgiOrient rejects. Font size is scaled with the view and capped at200screen units, with a warning when clamped. |
| Control names | `/bgiRes`, `/bgiMono`, `/bgiOrient` definitions; true/false; showpage/restore. Other names, stack programs, procedure definitions, cubic curves and arbitrary PostScript commands reject. |

`EpsReport` includes input position, line, last unsupported operator, path/text/
arc counts and warning flags. A successful load is not a claim of complete
PostScript or original Viewer parity. The original Viewer's Lotus importer,
clipboard formats, DOS handoff and native window behavior are separate work.

## Verification

The optimized strict C89 test and AddressSanitizer/UndefinedBehaviorSanitizer
build each passed3,262 checks, including both complete supplied files, all
supported geometry/style branches, escaped text, native font-family/style
mapping, clipped geometry, invalid stacks, malformed/truncated input,
unsupported operators/dashes/rotations/patterns, and command/path/string
capacity rejection. Leak scanning was disabled for the sandbox's process
metadata restriction; the production decoder allocates no memory.

| Supplied graph | Commands | Points | Labels | Arcs | Rendered line calls | Scanline fill calls |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| BUDGET.EPS | 46 | 244 | 9 | 20 | 183 | 1173 |
| BALANCE.EPS | 29 | 190 | 8 | 12 | 161 | 637 |

The test emits real vector SVG through the same painter callbacks. Visual
inspection of the rendered SVGs confirmed both pie charts, all labels and
the framed/shadowed Expenses title. The host adapter's intentionally simple
text-width estimate flags one BUDGET label as potentially crossing the clip;
that is retained as an explicit warning rather than hidden. Native integrated
runtime rendering must be tested separately before claiming native execution.

```sh
cc -O2 -std=c89 -pedantic -Wall -Wextra -Werror \
  spreadsheet/viewer/test_eps.c spreadsheet/viewer/eps.c \
  -o spreadsheet/viewer/tests/test_eps
spreadsheet/viewer/tests/test_eps \
  pm-backport/target-original/GWSVGA/DOCUMENT/QUATTRO/BUDGET.EPS \
  pm-backport/target-original/GWSVGA/DOCUMENT/QUATTRO/BALANCE.EPS
```

The generated SVG/PNG files are engineering verification artifacts. The native
application renders parsed geometry directly and does not require them.
