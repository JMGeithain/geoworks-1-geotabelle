#ifndef GEOS1_WQ1_H
#define GEOS1_WQ1_H
#include "../engine/sheet.h"

/* Quattro Pro DOS WQ1 (BOF 0x5120), not CSV or Lotus WK1.
 * Exact-read/write callbacks return 0 on success and nonzero on short I/O.
 * Callers should load into a temporary workbook, and save through a temporary
 * file, committing only after success. No allocation or DOS I/O in this core.
 */
#define WQ1_OK 0
#define WQ1_IO_ERROR 1
#define WQ1_BAD_FILE 2
#define WQ1_LIMIT 3
#define WQ1_UNSUPPORTED 4
#define WQ1_BAD_VALUE 5
#define WQ1_RAW_MAX 32
#define WQ1_RAW_POOL 4096
#define WQ1_FORMULA_MAX 512
#define WQ1_STACK_MAX 24

typedef int (*Wq1Read)(void *, unsigned char *, unsigned short);
typedef int (*Wq1Write)(void *, const unsigned char *, unsigned short);

typedef struct Wq1RawFormula {
    unsigned short row, col, offset, length;
} Wq1RawFormula;

typedef struct Wq1Extras {
    unsigned short count, used;
    Wq1RawFormula raw[WQ1_RAW_MAX];
    unsigned char bytes[WQ1_RAW_POOL];
} Wq1Extras;

/* WQ1 display metadata, separate from retained formula bytes. Widths are raw
 * character counts (1..255); zero uses default_width. A zero-width record
 * imports as a hidden column. Hidden bits are low-bit-first within each byte.
 * window/margins retain their original 38/10-byte payloads; default_width is
 * mirrored into window[6..7] when writing. default_alignment is the original
 * label-format byte ('\'', '\\', '^' or '"'), not SheetAppearance's enum.
 */
typedef struct Wq1Layout {
    unsigned short widths[256];
    unsigned char hidden[32], window[38], margins[10];
    unsigned short default_width;
    unsigned char default_alignment;
} Wq1Layout;

typedef struct Wq1Report {
    unsigned long records, position;
    unsigned short cells, formulas, external_formulas, ignored_records;
    unsigned short last_row, last_col, last_record;
    unsigned short lost_styles, chart_records;
    int status;
} Wq1Report;

/* Caller-owned scratch workspace: ~6 KiB; can be shared between loads/saves. */
typedef struct Wq1Work {
    unsigned char record[WQ1_FORMULA_MAX + 32];
    unsigned char rpn[WQ1_FORMULA_MAX];
    unsigned char singles[256], ranges[256];
    unsigned short rpn_used, singles_used, ranges_used;
    char stack[WQ1_STACK_MAX][SHEET_TEXT_MAX + 1];
    unsigned short depth;
} Wq1Work;

void wq1_extras_init(Wq1Extras *extras);
void wq1_layout_init(Wq1Layout *layout);
int wq1_load(Wq1Read read_fn, void *stream, Sheet *sheet,
             Wq1Extras *extras, Wq1Report *report, Wq1Work *work);
int wq1_save(Wq1Write write_fn, void *stream, Sheet *sheet,
             const Wq1Extras *extras, Wq1Report *report, Wq1Work *work);
int wq1_load_ex(Wq1Read read_fn, void *stream, Sheet *sheet,
                Wq1Extras *extras, Wq1Layout *layout,
                Wq1Report *report, Wq1Work *work);
int wq1_save_ex(Wq1Write write_fn, void *stream, Sheet *sheet,
                const Wq1Extras *extras, const Wq1Layout *layout,
                Wq1Report *report, Wq1Work *work);
/* Formula section includes its 3-word WQ1 header. */
int wq1_formula_decode(const unsigned char *data, unsigned short length,
                       unsigned short row, unsigned short col,
                       char *text, unsigned short capacity, Wq1Work *work);
int wq1_formula_encode(const char *text, unsigned short row,
                       unsigned short col, unsigned char *data,
                       unsigned short capacity, unsigned short *length,
                       Wq1Work *work);
/* Lotus 1-2-3 2.x inline-RPN import adapter. Unsupported Lotus formulas keep
 * cached values in the loader, but do not acquire invented WQ1 raw tokens. */
int wq1_formula_decode_lotus(const unsigned char *data, unsigned short length,
                             unsigned short row, unsigned short col,
                             char *text, unsigned short capacity, Wq1Work *work);
const char *wq1_status_text(int status);
#endif
