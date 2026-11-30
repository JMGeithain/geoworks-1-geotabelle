/* Host-only inspection utility. Production codec remains free of stdio. */
#include "../wq1.h"
#include <stdio.h>

static Sheet sheet;
static Wq1Extras extras;
static Wq1Report report;
static Wq1Work work;

static int read_file(void *stream, unsigned char *bytes, unsigned short count)
{
    return fread(bytes, 1, count, (FILE *)stream) != count;
}

static void quoted(const char *text, unsigned short length)
{
    unsigned short i;
    unsigned char c;
    putchar('"');
    for (i = 0; i < length; ++i) {
        c = (unsigned char)text[i];
        if (c == '"' || c == '\\') {
            putchar('\\'); putchar(c);
        } else if (c < 32 || c >= 127) {
            printf("\\u%04x", (unsigned int)c);
        } else putchar(c);
    }
    putchar('"');
}

static unsigned short text_length(const char *text)
{
    unsigned short length = 0;
    while (text[length]) ++length;
    return length;
}

static int validate(const char *path)
{
    FILE *file;
    const SheetCell *cell;
    SheetValue value;
    unsigned short slot;
    char address[16];
    int status, first = 1;

    file = fopen(path, "rb");
    if (!file) { perror(path); return 1; }
    status = wq1_load(read_file, file, &sheet, &extras, &report, &work);
    fclose(file);
    printf("{\"file\":"); quoted(path, text_length(path));
    printf(",\"status\":%d,\"description\":", status);
    quoted(wq1_status_text(status), text_length(wq1_status_text(status)));
    printf(",\"position\":%lu,\"last_record\":%u,\"active_cells\":%u,"
           "\"cell_records\":%u,\"formulas\":%u,\"external_formulas\":%u,"
           "\"ignored_records\":%u,\"formats_simplified\":%u,\"cells\":[",
           report.position, report.last_record, sheet.count, report.cells,
           report.formulas, report.external_formulas,
           report.ignored_records, report.lost_styles);
    if (status == WQ1_OK) {
        sheet_recalc(&sheet);
        for (slot = 0; slot < SHEET_MAX_CELLS; ++slot) {
            cell = sheet_cell_at(&sheet, slot);
            if (!cell) continue;
            if (!first) putchar(',');
            first = 0;
            sheet_address(cell->row, cell->col, address, sizeof(address));
            printf("{\"address\":"); quoted(address, text_length(address));
            printf(",\"kind\":%u,\"format\":%u,\"decimals\":%u,\"input\":",
                   cell->kind, cell->format, cell->decimals);
            quoted(cell->text, text_length(cell->text));
            value = sheet_value(&sheet, cell->row, cell->col);
            printf(",\"value_kind\":%u", value.kind);
            if (value.kind == SHEET_VALUE_NUMBER)
                printf(",\"number\":%.17g", value.number);
            else if (value.kind == SHEET_VALUE_TEXT) {
                printf(",\"text\":"); quoted(value.text, value.length);
            } else if (value.kind == SHEET_VALUE_ERROR) {
                printf(",\"error\":");
                quoted(sheet_error_text(value.error),
                       text_length(sheet_error_text(value.error)));
            }
            printf(",\"cached_external\":%s}",
                   cell->kind == SHEET_CELL_EXTERNAL ? "true" : "false");
        }
    }
    printf("]}\n");
    return status != WQ1_OK;
}

int main(int argc, char **argv)
{
    int i, failed = 0;
    if (argc < 2) {
        fprintf(stderr, "Usage: validate_file workbook.WQ1 [other.WQ1 ...]\n");
        return 2;
    }
    for (i = 1; i < argc; ++i)
        if (validate(argv[i])) failed = 1;
    return failed;
}
