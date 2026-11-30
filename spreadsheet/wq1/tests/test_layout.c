#include "../wq1.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static Sheet first, second;
static Wq1Extras first_extra, second_extra;
static Wq1Layout first_layout, second_layout;
static Wq1Work work;
static Wq1Report report;
static unsigned int checks;

static void check(int condition, const char *what)
{
    ++checks;
    if (!condition) { fprintf(stderr, "FAIL %s\n", what); exit(1); }
}
static int read_file(void *stream, unsigned char *data, unsigned short length)
{ return fread(data, 1, length, (FILE *)stream) != length; }
static int write_file(void *stream, const unsigned char *data, unsigned short length)
{ return fwrite(data, 1, length, (FILE *)stream) != length; }
static int load(const char *path, Sheet *sheet, Wq1Extras *extras, Wq1Layout *layout)
{
    FILE *file = fopen(path, "rb");
    int status;
    if (!file) { perror(path); exit(1); }
    status = wq1_load_ex(read_file, file, sheet, extras, layout, &report, &work);
    fclose(file); return status;
}
static int save(const char *path, Sheet *sheet, Wq1Extras *extras, Wq1Layout *layout)
{
    FILE *file = fopen(path, "wb");
    int status;
    if (!file) { perror(path); exit(1); }
    status = wq1_save_ex(write_file, file, sheet, extras, layout, &report, &work);
    fclose(file); return status;
}
int main(int argc, char **argv)
{
    int argument;
    unsigned short slot, alignments[4];
    char output[512];
    const SheetCell *cell, *other;
    SheetAppearance appearance;
    for (argument = 1; argument < argc; ++argument) {
        check(!load(argv[argument], &first, &first_extra, &first_layout), "load supplied layout");
        memset(alignments, 0, sizeof(alignments));
        for (slot = 0; slot < SHEET_MAX_CELLS; ++slot) {
            cell = sheet_cell_at(&first, slot);
            if (cell && cell->kind == SHEET_CELL_TEXT) ++alignments[cell->appearance.alignment];
        }
        if (argument == 1) {
            check(first_layout.widths[0] == 4 && first_layout.widths[2] == 12, "LOAN widths from original");
            check(alignments[3] == 19, "LOAN right-aligned labels");
            check(first_layout.default_width == 10, "LOAN window default width");
        }
        if (argument == 2) {
            check(first_layout.widths[2] == 16 && first_layout.widths[3] == 16, "BUDGET widths from original");
            check(alignments[1] == 11, "BUDGET left-aligned labels");
        }
        if (argument == 3) check(first_layout.widths[1] == 25, "INCOME width from original");
        if (argument == 4) check(first_layout.widths[2] == 20, "BALANCE width from original");
        sprintf(output, "spreadsheet/wq1/tests/output/LAYOUT%d.WQ1", argument);
        check(!save(output, &first, &first_extra, &first_layout), "save supplied layout");
        check(!load(output, &second, &second_extra, &second_layout), "reload supplied layout");
        check(!memcmp(&first_layout, &second_layout, sizeof(first_layout)), "all logical layout metadata retained");
        check(first.count == second.count, "layout keeps cell count");
        for (slot = 0; slot < SHEET_MAX_CELLS; ++slot) {
            cell = sheet_cell_at(&first, slot);
            if (!cell) continue;
            other = sheet_get(&second, cell->row, cell->col);
            check(other && cell->kind == other->kind, "layout keeps coordinates/kind");
            check(other && cell->appearance.alignment == other->appearance.alignment, "label alignment roundtrip");
        }
        printf("%s cells=%u default_width=%u label_alignments=%u/%u/%u/%u\n",
               argv[argument], first.count, first_layout.default_width,
               alignments[0], alignments[1], alignments[2], alignments[3]);
    }
    sheet_init(&first); wq1_extras_init(&first_extra); wq1_layout_init(&first_layout);
    sheet_set_text(&first, 0, 0, "Centered"); sheet_default_appearance(&appearance);
    appearance.alignment = 2; sheet_set_appearance(&first, 0, 0, &appearance);
    first_layout.widths[0] = 22; first_layout.widths[255] = 1;
    first_layout.hidden[31] = 0x80; first_layout.default_width = 13;
    first_layout.default_alignment = '^'; first_layout.margins[0] = 7;
    check(!save("spreadsheet/wq1/tests/output/LAYOUT-DEMO.WQ1", &first, &first_extra, &first_layout), "save new layout");
    check(!load("spreadsheet/wq1/tests/output/LAYOUT-DEMO.WQ1", &second, &second_extra, &second_layout), "load new layout");
    check(second_layout.window[6] == 13 && second_layout.window[7] == 0, "updated default width mirrored into WINDOW");
    first_layout.window[6] = 13;
    check(!memcmp(&first_layout, &second_layout, sizeof(first_layout)), "new layout metadata retained");
    check(sheet_get(&second, 0, 0)->appearance.alignment == 2, "new center alignment retained");
    first_layout.widths[0] = 256;
    check(save("spreadsheet/wq1/tests/output/LAYOUT-REJECTED.WQ1", &first, &first_extra, &first_layout) == WQ1_LIMIT, "out-of-format width rejected");
    printf("PASS %u layout checks\n", checks); return 0;
}
