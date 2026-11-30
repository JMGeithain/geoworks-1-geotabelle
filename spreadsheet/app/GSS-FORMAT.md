# Native GeoSheet file format

All integer fields are unsigned little-endian unless stated. Doubles are
8-byte IEEE754 binary64. Text is a byte string, without an on-disk terminator.
Native C structure padding and pointer values are never serialized.

Both versions begin with the same 26-byte header:

| Offset | Bytes | Field |
| --- | --- | --- |
|0|8|ASCII `GSSHEET1` |
|8|2|Version: 1 or 2 |
|10|2|Occupied cell count, at most 256 |
|12|1|Saved generated chart enabled, 0 or 1 |
|13|1|Chart kind: 0 column, 1 line; v2 adds 2 bar, 3 pie, 4 area, 5 scatter, 6 stacked |
|14,16,18,20|2 each|Chart row0,col0,row1,col1, all zero-based |
|22|2|Retained external WQ1 formula count, at most 32 |
|24|2|Retained formula pool bytes, at most 4096 |

Version 1 continues directly with cells. Version 2 adds 612 bytes before the first
cell, making its first cell offset 638:

| Bytes | Field |
| --- | --- |
|512|256 column widths, one word each; 0 uses default |
|32|Hidden-column bitmap, low-bit-first |
|38|Retained WQ1 WINDOW payload |
|10|Retained WQ1 margin payload |
|2|Default character width |
|1|Default label alignment byte |
|2+2+1|Workbook font ID, point size, grid borders on/off |
|12|Page width,height,left,top,right,bottom margins; six words |

A cell has a 16-byte base header: row(word),column(word),kind(byte),number
format(byte),decimal places(byte),text length(byte),numeric value(double).
Version 2 then adds 8 appearance bytes: font ID(word),point size(byte),style
flags(byte),alignment(byte),foreground(byte),background(byte),border(byte).
The cell's text bytes immediately follow its header. Cells are sparse; their
physical slot order has no semantic meaning. Formulas are saved as input text
and recalculated after load; unsupported external cells retain cached values.

Appearance font/size 0 means the workbook default. Styles are bold 1, italic 2,
underline 4, strike 8. Alignment is natural 0, left 1, center 2, right 3. Colors are GEOS
indices 0..15; borders are left 1, top 2, right 4, bottom 8. Nonzero point sizes are
4..72. The renderer uses the installed native font families.

After all cells come the external-formula descriptors: row,column,pool
offset,token length, four words each. The final block is the exact formula
pool. These bytes are retained WQ1 tokens, not an executable macro stream.
The load path validates lengths/ranges and commits only a complete temporary
workbook. AppState's internal clipboard, Undo and read-only EPS document are
never serialized into GSS.
