#include "native_file.h"
#include <string.h>

static void put16(unsigned char *p, unsigned short n)
{ p[0] = (unsigned char)n; p[1] = (unsigned char)(n >> 8); }
static unsigned short get16(const unsigned char *p)
{ return (unsigned short)(p[0] | ((unsigned short)p[1] << 8)); }

static int save_file(Wq1Write writer, void *stream, Sheet *sheet,
                       const Wq1Extras *extras,
                       const SheetChartSettings *chart,
                       const Wq1Layout *layout)
{
    unsigned char b[32];
    unsigned short slot, n;
    const SheetCell *cell;
    if (sizeof(double) != 8 || !writer || !sheet || !extras || !chart ||
        extras->count > WQ1_RAW_MAX || extras->used > WQ1_RAW_POOL ||
        chart->enabled > 1 || chart->kind > (layout ? 6 : 1))
        return WQ1_BAD_VALUE;
    memset(b, 0, sizeof(b));
    memcpy(b, "GSSHEET1", 8);
    put16(b + 8, layout ? 2 : 1); put16(b + 10, sheet->count);
    b[12] = chart->enabled; b[13] = chart->kind;
    put16(b + 14, chart->range.row0); put16(b + 16, chart->range.col0);
    put16(b + 18, chart->range.row1); put16(b + 20, chart->range.col1);
    put16(b + 22, extras->count); put16(b + 24, extras->used);
    if (writer(stream, b, 26)) return WQ1_IO_ERROR;
    if (layout) {
        for (slot = 0; slot < 256; ++slot) {
            put16(b, layout->widths[slot]);
            if (writer(stream, b, 2)) return WQ1_IO_ERROR;
        }
        if (writer(stream, layout->hidden, 32) ||
            writer(stream, layout->window, 38) ||
            writer(stream, layout->margins, 10)) return WQ1_IO_ERROR;
        put16(b, layout->default_width); b[2] = layout->default_alignment;
        if (writer(stream, b, 3)) return WQ1_IO_ERROR;
        put16(b, chart->font_id); put16(b+2,chart->point_size); b[4]=chart->borders;
        if (writer(stream,b,5)) return WQ1_IO_ERROR;
        put16(b,chart->page_width); put16(b+2,chart->page_height);
        put16(b+4,chart->margin_left); put16(b+6,chart->margin_top);
        put16(b+8,chart->margin_right); put16(b+10,chart->margin_bottom);
        if (writer(stream,b,12)) return WQ1_IO_ERROR;
    }
    sheet_recalc(sheet);
    for (slot = 0; slot < SHEET_MAX_CELLS; ++slot) {
        cell = sheet_cell_at(sheet, slot);
        if (!cell || cell->kind == SHEET_CELL_EMPTY) continue;
        n = (unsigned short)strlen(cell->text);
        if (n > SHEET_TEXT_MAX) return WQ1_BAD_VALUE;
        put16(b, cell->row); put16(b + 2, cell->col);
        b[4] = cell->kind; b[5] = cell->format; b[6] = cell->decimals;
        b[7] = (unsigned char)n;
        memcpy(b + 8, &cell->number, 8);
        if (layout) {
            put16(b + 16, cell->appearance.font_id);
            b[18] = cell->appearance.point_size; b[19] = cell->appearance.flags;
            b[20] = cell->appearance.alignment; b[21] = cell->appearance.foreground;
            b[22] = cell->appearance.background; b[23] = cell->appearance.border;
        }
        if (writer(stream, b, layout ? 24 : 16) || writer(stream, (const unsigned char *)cell->text, n))
            return WQ1_IO_ERROR;
    }
    for (slot = 0; slot < extras->count; ++slot) {
        put16(b, extras->raw[slot].row); put16(b + 2, extras->raw[slot].col);
        put16(b + 4, extras->raw[slot].offset); put16(b + 6, extras->raw[slot].length);
        if (writer(stream, b, 8)) return WQ1_IO_ERROR;
    }
    return writer(stream, extras->bytes, extras->used) ? WQ1_IO_ERROR : WQ1_OK;
}

int native_sheet_load_ex(Wq1Read reader, void *stream, Sheet *sheet,
                       Wq1Extras *extras, SheetChartSettings *chart, Wq1Layout *layout)
{
    unsigned char b[32];
    unsigned short count, i, j, row, col, n, version;
    int result;
    double number;
    char text[SHEET_TEXT_MAX + 1];
    if (sizeof(double) != 8 || !reader || !sheet || !extras || !chart)
        return WQ1_BAD_VALUE;
    if (reader(stream, b, 26)) return WQ1_IO_ERROR;
    version = get16(b + 8);
    if (memcmp(b, "GSSHEET1", 8) || (version != 1 && version != 2))
        return WQ1_BAD_FILE;
    count = get16(b + 10);
    if (count > SHEET_MAX_CELLS) return WQ1_LIMIT;
    memset(chart,0,sizeof(*chart));
    chart->enabled = b[12]; chart->kind = b[13];
    chart->range.row0 = get16(b + 14); chart->range.col0 = get16(b + 16);
    chart->range.row1 = get16(b + 18); chart->range.col1 = get16(b + 20);
    extras->count = get16(b + 22); extras->used = get16(b + 24);
    if (chart->enabled > 1 || chart->kind > 6 ||
        chart->range.row0 > chart->range.row1 || chart->range.col0 > chart->range.col1 ||
        chart->range.row1 >= SHEET_MAX_ROWS || chart->range.col1 >= SHEET_MAX_COLS ||
        extras->count > WQ1_RAW_MAX || extras->used > WQ1_RAW_POOL)
        return WQ1_BAD_FILE;
    if (layout) wq1_layout_init(layout);
    if (version == 2) {
        for (i = 0; i < 256; ++i) {
            if (reader(stream, b, 2)) return WQ1_IO_ERROR;
            if (get16(b) > 255) return WQ1_BAD_FILE;
            if (layout) layout->widths[i] = get16(b);
        }
        for (i = 0; i < 80; ++i) {
            if (reader(stream, b, 1)) return WQ1_IO_ERROR;
            if (layout) {
                if (i < 32) layout->hidden[i] = b[0];
                else if (i < 70) layout->window[i - 32] = b[0];
                else layout->margins[i - 70] = b[0];
            }
        }
        if (reader(stream, b, 3)) return WQ1_IO_ERROR;
        if (!get16(b) || get16(b) > 255) return WQ1_BAD_FILE;
        if (layout) {
            layout->default_width = get16(b); layout->default_alignment = b[2];
        }
        if (reader(stream,b,5)) return WQ1_IO_ERROR;
        chart->font_id=get16(b); chart->point_size=get16(b+2); chart->borders=b[4];
        if (chart->point_size && (chart->point_size<4 || chart->point_size>72)) return WQ1_BAD_FILE;
        if (chart->borders>1) return WQ1_BAD_FILE;
        if (reader(stream,b,12)) return WQ1_IO_ERROR;
        chart->page_width=get16(b); chart->page_height=get16(b+2);
        chart->margin_left=get16(b+4); chart->margin_top=get16(b+6);
        chart->margin_right=get16(b+8); chart->margin_bottom=get16(b+10);
        if (chart->page_width>30000 || chart->page_height>30000 ||
            ((chart->page_width || chart->page_height) &&
             ((unsigned long)chart->margin_left+chart->margin_right>=chart->page_width ||
              (unsigned long)chart->margin_top+chart->margin_bottom>=chart->page_height)))
            return WQ1_BAD_FILE;
    }
    sheet_init(sheet);
    for (i = 0; i < count; ++i) {
        if (reader(stream, b, version == 2 ? 24 : 16)) return WQ1_IO_ERROR;
        row = get16(b); col = get16(b + 2); n = b[7];
        if (row >= SHEET_MAX_ROWS || col >= SHEET_MAX_COLS || n > SHEET_TEXT_MAX ||
            b[4] < SHEET_CELL_TEXT || b[4] > SHEET_CELL_EXTERNAL ||
            b[5] > SHEET_FMT_SCIENTIFIC || b[6] > 10 || sheet_get(sheet, row, col))
            return WQ1_BAD_FILE;
        if (reader(stream, (unsigned char *)text, n)) return WQ1_IO_ERROR;
        text[n] = 0;
        if (strlen(text) != n) return WQ1_BAD_FILE;
        memcpy(&number, b + 8, 8);
        if (b[4] == SHEET_CELL_NUMBER) result = sheet_set_number(sheet, row, col, number);
        else if (b[4] == SHEET_CELL_EXTERNAL) result = sheet_set_external(sheet, row, col, text, number);
        else if (b[4] == SHEET_CELL_TEXT) result = sheet_set_text(sheet, row, col, text);
        else {
            if (!n || text[0] != '=') return WQ1_BAD_FILE;
            result = sheet_set(sheet, row, col, text);
        }
        if (result != SHEET_OK) return WQ1_BAD_FILE;
        if (sheet_set_format(sheet, row, col, b[5], b[6]) != SHEET_OK)
            return WQ1_BAD_FILE;
        if (version == 2) {
            SheetAppearance appearance;
            appearance.font_id = get16(b + 16); appearance.point_size = b[18];
            appearance.flags = b[19]; appearance.alignment = b[20];
            appearance.foreground = b[21]; appearance.background = b[22];
            appearance.border = b[23];
            if (sheet_set_appearance(sheet, row, col, &appearance) != SHEET_OK)
                return WQ1_BAD_FILE;
        }
    }
    for (i = 0; i < extras->count; ++i) {
        if (reader(stream, b, 8)) return WQ1_IO_ERROR;
        extras->raw[i].row = get16(b); extras->raw[i].col = get16(b + 2);
        extras->raw[i].offset = get16(b + 4); extras->raw[i].length = get16(b + 6);
        if (extras->raw[i].row >= SHEET_MAX_ROWS || extras->raw[i].col >= SHEET_MAX_COLS ||
            extras->raw[i].length > extras->used || extras->raw[i].offset > extras->used - extras->raw[i].length)
            return WQ1_BAD_FILE;
        for (j = 0; j < i; ++j)
            if (extras->raw[i].row == extras->raw[j].row && extras->raw[i].col == extras->raw[j].col)
                return WQ1_BAD_FILE;
    }
    if (reader(stream, extras->bytes, extras->used)) return WQ1_IO_ERROR;
    sheet_recalc(sheet);
    sheet->modified = 0;
    return WQ1_OK;
}

int native_sheet_save(Wq1Write writer, void *stream, Sheet *sheet,
                       const Wq1Extras *extras, const SheetChartSettings *chart)
{ return save_file(writer, stream, sheet, extras, chart, 0); }
int native_sheet_save_ex(Wq1Write writer, void *stream, Sheet *sheet,
                          const Wq1Extras *extras, const SheetChartSettings *chart,
                          const Wq1Layout *layout)
{ return save_file(writer, stream, sheet, extras, chart, layout); }
int native_sheet_load(Wq1Read reader, void *stream, Sheet *sheet,
                       Wq1Extras *extras, SheetChartSettings *chart)
{ return native_sheet_load_ex(reader, stream, sheet, extras, chart, 0); }
