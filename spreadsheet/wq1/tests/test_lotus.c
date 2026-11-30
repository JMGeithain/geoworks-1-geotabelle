/* Synthetic structural/unit checks, not an independent compatibility fixture.
 * Genuine corpus provenance and external-reader results are documented apart.
 */
#include "../wq1.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct Stream { unsigned char bytes[2048]; unsigned short used, position; } Stream;
static Stream input, output;
static Sheet sheet;
static Wq1Extras extras;
static Wq1Layout layout;
static Wq1Report report;
static Wq1Work work;
static unsigned int checks;
static void check(int ok, const char *name)
{ ++checks; if (!ok) { fprintf(stderr, "FAIL %s\n", name); exit(1); } }
static void word(unsigned char *p, unsigned short n)
{ p[0] = (unsigned char)n; p[1] = (unsigned char)(n >> 8); }
static int read_memory(void *context, unsigned char *bytes, unsigned short count)
{
    Stream *s = (Stream *)context;
    if (count > s->used - s->position) return 1;
    memcpy(bytes, s->bytes + s->position, count); s->position += count; return 0;
}
static int write_memory(void *context, const unsigned char *bytes, unsigned short count)
{
    Stream *s = (Stream *)context;
    if (count > sizeof(s->bytes) - s->used) return 1;
    memcpy(s->bytes + s->used, bytes, count); s->used += count; return 0;
}
static int read_file(void *context, unsigned char *bytes, unsigned short count)
{ return fread(bytes, 1, count, (FILE *)context) != count; }
static int write_file(void *context, const unsigned char *bytes, unsigned short count)
{ return fwrite(bytes, 1, count, (FILE *)context) != count; }
static void record(unsigned short type, const unsigned char *data, unsigned short size)
{
    unsigned char header[4]; word(header, type); word(header + 2, size);
    check(!write_memory(&input, header, 4), "build unit record header");
    check(!write_memory(&input, data, size), "build unit record payload");
}
static void number(unsigned short row, unsigned short col, double value)
{
    unsigned char data[13]; data[0] = 0x71; word(data + 1, col); word(data + 3, row);
    memcpy(data + 5, &value, 8); record(14, data, 13);
}
static void formula(unsigned short row, unsigned short col, const unsigned char *tokens,
                    unsigned short length, double cached)
{
    unsigned char data[128]; data[0] = 0x22; word(data + 1, col); word(data + 3, row);
    memcpy(data + 5, &cached, 8); word(data + 13, length); memcpy(data + 15, tokens, length);
    record(16, data, (unsigned short)(length + 15));
}
static int load(void)
{
    input.position = 0;
    return wq1_load_ex(read_memory, &input, &sheet, &extras, &layout, &report, &work);
}
int main(int argc, char **argv)
{
    static const unsigned char sum[] = {2,0xfe,0xff,0,0x80,0xff,0xff,0,0x80,80,1,3};
    static const unsigned char twice[] = {1,0xfe,0xff,0,0x80,5,2,0,11,3};
    static const unsigned char mixed[] = {1,0xff,0xff,0,0,5,2,0,11,3};
    static const unsigned char unknown[] = {0,0,0,0,0,0,0,0xe0,0x3f,39,3};
    static const unsigned char malformed[] = {1,0};
    unsigned char data[64]; char expression[128]; SheetValue value;
    FILE *file; int status;
    double original, difference;
    memset(&input, 0, sizeof(input));
    word(data, 0x0406); record(0, data, 2);
    wq1_layout_init(&layout); record(7, layout.window, 32);
    word(data, 0); data[2] = 14; record(8, data, 3);
    number(1, 0, 10); number(1, 1, 20);
    formula(1, 2, sum, sizeof(sum), 30);
    formula(1, 3, twice, sizeof(twice), 40);
    formula(1, 4, unknown, sizeof(unknown), 0.479425538604203);
    data[0] = 0x75; word(data + 1, 0); word(data + 3, 0); data[5] = '\'';
    memcpy(data + 6, "00123", 6); record(15, data, 12); record(1, data, 0);
    check(!load(), "load genuine-structure WK1 synthetic unit stream");
    check(sheet.count == 6 && report.formulas == 3 && report.external_formulas == 1, "WK1 cell/formula counts");
    check(extras.count == 0, "WK1 unsupported formulas have no fabricated WQ1 token stream");
    check(layout.widths[0] == 14 && layout.default_width == 9, "WK1 width/window metadata");
    check(sheet_get(&sheet, 0, 0)->kind == SHEET_CELL_TEXT &&
          !strcmp(sheet_get(&sheet, 0, 0)->text, "00123") &&
          sheet_get(&sheet, 0, 0)->appearance.alignment == 1, "WK1 NUL literal and left alignment");
    value = sheet_value(&sheet, 1, 2); check(value.kind == SHEET_VALUE_NUMBER && value.number == 30, "WK1 inline SUM references");
    value = sheet_value(&sheet, 1, 3); check(value.kind == SHEET_VALUE_NUMBER && value.number == 40, "WK1 inline relative reference");
    check(sheet_get(&sheet, 1, 2)->format == SHEET_FMT_CURRENCY, "WK1 formula format survives normalization");
    sheet_set_number(&sheet, 1, 0, 15); value = sheet_value(&sheet, 1, 2);
    check(value.kind == SHEET_VALUE_NUMBER && value.number == 35, "WK1 imported formula recalculates");
    memset(&output, 0, sizeof(output));
    check(wq1_save_ex(write_memory, &output, &sheet, &extras, &layout, &report, &work) == WQ1_UNSUPPORTED && output.used == 0,
          "WK1 unsupported formula cannot become false WQ1 raw data");
    sheet_set(&sheet, 1, 4, "");
    check(!wq1_save_ex(write_memory, &output, &sheet, &extras, &layout, &report, &work), "supported WK1 cells can export as real WQ1");
    check(output.bytes[4] == 0x20 && output.bytes[5] == 0x51, "export remains WQ1 not renamed WK1");
    check(!wq1_formula_decode_lotus(mixed, sizeof(mixed), 1, 1, expression, sizeof(expression), &work) &&
          strstr(expression, "A$1") != 0, "WK1 mixed absolute/relative markers");
    check(wq1_formula_decode_lotus(malformed, sizeof(malformed), 0, 0, expression, sizeof(expression), &work) == WQ1_BAD_FILE,
          "truncated WK1 reference rejected");
    input.bytes[4] = 4; check(load() == WQ1_BAD_FILE, "older0404 not claimed as Viewer2.x format");
    input.bytes[4] = 5; check(load() == WQ1_BAD_FILE, "older0405 not claimed as Viewer2.x format");
    if (argc > 1) {
        file = fopen(argv[1], "rb"); check(file != 0, "open genuine-derived KSSUB fixture");
        status = wq1_load_ex(read_file, file, &sheet, &extras, &layout, &report, &work);
        if (status) fprintf(stderr, "Lotus fixture import status%d record%u position%lu row%u col%u\n", status,
                            report.last_record, report.position, report.last_row, report.last_col);
        check(!status, "import unmodified-record subset of genuine0406 file");
        fclose(file);
        check(sheet.count == 85 && report.formulas == 8 && !report.external_formulas, "genuine-derived fixture counts");
        value = sheet_value(&sheet, 2, 13); check(value.kind == SHEET_VALUE_NUMBER && value.number == 1, "genuine N3 AND expression");
        value = sheet_value(&sheet, 3, 13); check(value.kind == SHEET_VALUE_NUMBER && value.number == 0, "genuine N4 comparison");
        value = sheet_value(&sheet, 2, 14); difference = value.number - 0.25153768659966846;
        if (difference < 0) difference = -difference;
        check(value.kind == SHEET_VALUE_NUMBER && difference < 1e-10, "genuine O3 IF/arithmetic expression");
        value = sheet_value(&sheet, 4, 14); difference = value.number - 0.45506040579444473;
        if (difference < 0) difference = -difference;
        check(value.kind == SHEET_VALUE_NUMBER && difference < 1e-10, "genuine O5 IF/arithmetic expression");
        file = fopen("spreadsheet/wq1/tests/output/KSSUB.WQ1", "wb"); check(file != 0, "open WQ conversion output");
        check(!wq1_save_ex(write_file, file, &sheet, &extras, &layout, &report, &work), "export supported WK1 expressions as real WQ1");
        fclose(file);
        value = sheet_value(&sheet, 3, 2); original = value.number;
        check(!sheet_set_number(&sheet, 3, 2, original + 1), "change genuine imported precedent");
        value = sheet_value(&sheet, 2, 13); check(value.kind == SHEET_VALUE_NUMBER && value.number == 0, "genuine AND formula recalculates");
        value = sheet_value(&sheet, 2, 14); check(value.kind == SHEET_VALUE_NUMBER && value.number == 0, "genuine IF dependent recalculates");
    }
    printf("PASS %u Lotus structural/unit checks\n", checks); return 0;
}
