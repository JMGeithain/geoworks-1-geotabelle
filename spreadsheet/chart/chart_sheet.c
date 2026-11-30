#include "chart_sheet.h"
#include "../app/locale_de.h"
#include <string.h>

static void copy_label(char *to, const char *from, unsigned short maximum)
{
    unsigned short n;
    for (n = 0; n < maximum && from[n]; ++n) to[n] = from[n];
    to[n] = 0;
}

static void append_title(char *to, const char *from)
{
    unsigned short n, i;
    n = (unsigned short)strlen(to);
    for (i = 0; n < 39 && from[i]; ++i) to[n++] = from[i];
    to[n] = 0;
}

int chart_from_sheet(Sheet *sheet, const SheetRange *r, ChartData *data)
{
    unsigned short start, col, row, s, i, header, series, any;
    SheetValue value;
    char buffer[128], end[16];
    if (!sheet || !r || !data || r->row1 < r->row0 || r->col1 < r->col0 ||
        r->row1 >= SHEET_MAX_ROWS || r->col1 >= SHEET_MAX_COLS)
        return 2;
    series = r->col1 == r->col0 ? 1 : (unsigned short)(r->col1 - r->col0);
    if (series > CHART_MAX_SERIES) return 2;
    header = 0;
    for (s = 0; s < series; ++s) {
        col = r->col0 == r->col1 ? r->col0 : (unsigned short)(r->col0 + 1 + s);
        value = sheet_value(sheet, r->row0, col);
        if (value.kind == SHEET_VALUE_TEXT) header = 1;
    }
    start = (unsigned short)(r->row0 + header);
    if (start > r->row1 || r->row1 - start + 1 > CHART_MAX_POINTS) return 2;
    memset(data, 0, sizeof(*data));
    data->series = series;
    data->count = (unsigned short)(r->row1 - start + 1);
    sheet_address(r->row0, r->col0, buffer, sizeof(buffer));
    sheet_address(r->row1, r->col1, end, sizeof(end));
    copy_label(data->title, "Diagramm ", 39);
    append_title(data->title, buffer);
    append_title(data->title, ":");
    append_title(data->title, end);
    any = 0;
    for (s = 0; s < series; ++s) {
        col = r->col0 == r->col1 ? r->col0 : (unsigned short)(r->col0 + 1 + s);
        if (header) de_format_cell(sheet, r->row0, col, buffer, sizeof(buffer));
        else sheet_address(start, col, buffer, sizeof(buffer));
        copy_label(data->names[s], buffer, CHART_LABEL_MAX);
        for (i = 0; i < data->count; ++i) {
            row = (unsigned short)(start + i);
            value = sheet_value(sheet, row, col);
            if (value.kind == SHEET_VALUE_NUMBER) {
                data->values[s][i] = value.number;
                data->valid[s][i] = 1;
                any = 1;
            }
        }
    }
    for (i = 0; i < data->count; ++i) {
        row = (unsigned short)(start + i);
        if (r->col0 != r->col1)
            de_format_cell(sheet, row, r->col0, buffer, sizeof(buffer));
        else {
            chart_number((double)row + 1, buffer, sizeof(buffer));
        }
        copy_label(data->labels[i], buffer, CHART_LABEL_MAX);
    }
    return any ? 0 : 1;
}
