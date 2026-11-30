#ifndef GEOS1_SHEET_H
#define GEOS1_SHEET_H

/* C89 spreadsheet core. Coordinates are zero based; no allocation or DOS I/O.
 * A Sheet fits in one 64 KiB data segment with these defaults. Returned text
 * pointers remain valid until the next mutation of that Sheet.
 */
#ifndef SHEET_MAX_ROWS
#define SHEET_MAX_ROWS 8192
#endif
#ifndef SHEET_MAX_COLS
#define SHEET_MAX_COLS 256
#endif
#ifndef SHEET_MAX_CELLS
#define SHEET_MAX_CELLS 256
#endif
#ifndef SHEET_TEXT_MAX
#define SHEET_TEXT_MAX 127
#endif
#ifndef SHEET_MAX_EVAL_DEPTH
#define SHEET_MAX_EVAL_DEPTH 48
#endif
#ifndef SHEET_MAX_PARSE_DEPTH
#define SHEET_MAX_PARSE_DEPTH 32
#endif

#define SHEET_CELL_EMPTY 0
#define SHEET_CELL_TEXT 1
#define SHEET_CELL_NUMBER 2
#define SHEET_CELL_FORMULA 3
#define SHEET_CELL_EXTERNAL 4

#define SHEET_VALUE_BLANK 0
#define SHEET_VALUE_NUMBER 1
#define SHEET_VALUE_TEXT 2
#define SHEET_VALUE_ERROR 3
#define SHEET_VALUE_RANGE 4

#define SHEET_ERR_NONE 0
#define SHEET_ERR_VALUE 1
#define SHEET_ERR_DIV0 2
#define SHEET_ERR_REF 3
#define SHEET_ERR_NAME 4
#define SHEET_ERR_NUM 5
#define SHEET_ERR_CYCLE 6
#define SHEET_ERR_PARSE 7
#define SHEET_ERR_LIMIT 8

#define SHEET_OK 0
#define SHEET_FULL 1
#define SHEET_BAD_ADDRESS 2
#define SHEET_TEXT_TOO_LONG 3
#define SHEET_BAD_NUMBER 4
#define SHEET_UNSUPPORTED 5

#define SHEET_FMT_GENERAL 0
#define SHEET_FMT_FIXED 1
#define SHEET_FMT_PERCENT 2
#define SHEET_FMT_CURRENCY 3
#define SHEET_FMT_SCIENTIFIC 4

#define SHEET_STYLE_BOLD 1
#define SHEET_STYLE_ITALIC 2
#define SHEET_STYLE_UNDERLINE 4
#define SHEET_STYLE_STRIKE 8
#define SHEET_BORDER_LEFT 1
#define SHEET_BORDER_TOP 2
#define SHEET_BORDER_RIGHT 4
#define SHEET_BORDER_BOTTOM 8

typedef struct SheetAppearance {
    unsigned short font_id;
    unsigned char point_size, flags, alignment, foreground, background, border;
} SheetAppearance;

typedef struct SheetRange {
    unsigned short row0, col0, row1, col1;
} SheetRange;

typedef struct SheetValue {
    unsigned char kind, error, escaped, warning;
    double number;
    const char *text;
    unsigned short length;
    SheetRange range;
} SheetValue;

typedef struct SheetCell {
    unsigned short row, col;
    unsigned char kind, state, value_kind, error;
    unsigned char format, decimals, result_escaped, warning;
    SheetAppearance appearance;
    double number;
    const char *result_text;
    unsigned short result_length;
    char text[SHEET_TEXT_MAX + 1];
} SheetCell;

typedef struct Sheet {
    SheetCell cells[SHEET_MAX_CELLS];
    unsigned short count, revision;
    unsigned char dirty, modified;
} Sheet;

void sheet_init(Sheet *sheet);
int sheet_set(Sheet *sheet, unsigned short row, unsigned short col,
              const char *input);
int sheet_set_number(Sheet *sheet, unsigned short row, unsigned short col,
                     double number);
int sheet_set_text(Sheet *sheet, unsigned short row, unsigned short col,
                   const char *text);
/* Preserve an unsupported imported formula's cached numeric result. This is
 * explicitly an external/unevaluated cell, not a supported formula. The import
 * codec owns any original token stream needed for lossless re-export.
 */
int sheet_set_external(Sheet *sheet, unsigned short row, unsigned short col,
                       const char *description, double cached_number);
int sheet_set_format(Sheet *sheet, unsigned short row, unsigned short col,
                     unsigned char format, unsigned char decimals);
/* Appearance occupies eight bytes. Zero font/point size uses app defaults;
 * point size is 0 or 4..72, styles use bits 0..3, and alignment is
 * natural=0, left=1, center=2, right=3. Colors are GEOS indices
 * 0..15. Border flags select the four edges. */
void sheet_default_appearance(SheetAppearance *appearance);
int sheet_set_appearance(Sheet *sheet, unsigned short row, unsigned short col,
                          const SheetAppearance *appearance);
/* Sparse range operations visit occupied cells; they do not allocate blank
 * cells or alter default column formats. Invalid input never mutates cells. */
int sheet_clear_range(Sheet *sheet, const SheetRange *range);
int sheet_format_range(Sheet *sheet, const SheetRange *range,
                        unsigned char format, unsigned char decimals);
int sheet_appearance_range(Sheet *sheet, const SheetRange *range,
                            const SheetAppearance *appearance);
/* GeoCalc-derived paste helpers. No clipboard/undo memory lives in Sheet.
 * Translation preserves $ markers and string literals, and rejects shifted
 * references outside the grid. Output remains unchanged on failure. */
int sheet_translate_formula(const char *source, int row_delta, int col_delta,
                              char *output, unsigned short capacity);
/* snapshot may refer to an existing cell; caches are rebuilt. An adjusted
 * external/unevaluated formula is rejected because its opaque tokens belong
 * to the import codec. NULL/empty snapshot clears the destination. */
int sheet_copy_cell(Sheet *sheet, unsigned short row, unsigned short col,
                     const SheetCell *snapshot, int adjust_references);
int sheet_paste_extent(const SheetRange *selection, unsigned short scrap_rows,
                         unsigned short scrap_cols, SheetRange *destination);
/* Single-cell selections expand to scrap size; otherwise selection dimensions
 * must be exact multiples of the scrap, following GeoCalc's repeat-paste rule.
 * On success row_repeat/col_repeat describe the number of repetitions. */
int sheet_paste_shape(const SheetRange *selection, unsigned short scrap_rows,
                        unsigned short scrap_cols, unsigned short *row_repeat,
                        unsigned short *col_repeat);

const SheetCell *sheet_get(const Sheet *sheet, unsigned short row,
                           unsigned short col);
/* Physical slot index: iterate all SHEET_MAX_CELLS slots, skipping NULL.
 * Deleted cells leave holes; sheet->count is the count of occupied slots.
 */
const SheetCell *sheet_cell_at(const Sheet *sheet, unsigned short slot);
void sheet_recalc(Sheet *sheet);
SheetValue sheet_value(Sheet *sheet, unsigned short row, unsigned short col);
void sheet_format(Sheet *sheet, unsigned short row, unsigned short col,
                   char *output, unsigned short capacity);
void sheet_format_number(double number, unsigned char format,
                          unsigned char decimals, char *output,
                          unsigned short capacity);
const char *sheet_error_text(unsigned char error);
int sheet_parse_address(const char *text, unsigned short *row,
                         unsigned short *col, const char **end);
/* Parse a signed decimal/exponent prefix after optional white space.
 * 1 = parsed, 0 = no numeric token, -1 = numeric range exceeded.
 */
int sheet_parse_number(const char *text, const char **end, double *number);
void sheet_address(unsigned short row, unsigned short col,
                    char *output, unsigned short capacity);
int sheet_parse_range(const char *text, SheetRange *range);
/* Numeric samples for one row/column. Text/blank samples become gaps (valid=0).
 * A range with both multiple rows and multiple columns is rejected.
 * Return sample count, or -1 for invalid range/capacity.
 */
int sheet_series(Sheet *sheet, const SheetRange *range, double *values,
                  unsigned char *valid, unsigned short capacity);

#endif
