#include "sheet.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static Sheet sheet, before;
static unsigned checks, failures;
#define CHECK(x) check((x), #x, __LINE__)

static void check(int ok, const char *expression, int line)
{
    ++checks;
    if (!ok) { ++failures; fprintf(stderr, "line %d: %s\n", line, expression); }
}

static void translation(const char *source, int row_delta, int col_delta,
                        const char *expected)
{
    char output[SHEET_TEXT_MAX + 1];
    CHECK(sheet_translate_formula(source, row_delta, col_delta,
                                   output, sizeof(output)) == SHEET_OK);
    if (strcmp(output, expected)) fprintf(stderr, "translated '%s' to '%s'; expected '%s'\n",
                                           source, output, expected);
    CHECK(strcmp(output, expected) == 0);
}

static void number(unsigned short row, unsigned short col, double expected)
{
    SheetValue value;
    value = sheet_value(&sheet, row, col);
    CHECK(value.kind == SHEET_VALUE_NUMBER && value.number == expected);
}

static void test_translation_complete(void)
{
    char output[SHEET_TEXT_MAX + 1], input[SHEET_TEXT_MAX + 1];
    unsigned short i;
    translation("=SUM(B2:D4)+AVERAGE($B2:C$2)", -1, -1,
                "=SUM(A1:C3)+AVERAGE($B1:B$2)");
    translation("=IF(A1=\"A1\"\"B2\",1E3,A2)", 1, 1,
                "=IF(B2=\"A1\"\"B2\",1E3,B3)");
    translation("=A1_name+Z99(1)+TRUE+PI()+.5e2+A1", 1, 1,
                "=A1_name+Z99(1)+TRUE+PI()+.5e2+B2");
    translation("=a1:b2+$iv$8192", 1, 1, "=B2:C3+$IV$8192");
    translation("=$A$1", -32767, 32767, "=$A$1");
    translation("=1E3+1e-3+1.e+9+A1", 1, 1, "=1E3+1e-3+1.e+9+B2");
    translation("plain A1 text", 1, 1, "plain A1 text");
    strcpy(output, "unchanged");
    CHECK(sheet_translate_formula("=A1", -1, 0, output, sizeof(output)) == SHEET_BAD_ADDRESS);
    CHECK(!strcmp(output, "unchanged"));
    CHECK(sheet_translate_formula("=IV8192", 0, 1, output, sizeof(output)) == SHEET_BAD_ADDRESS);
    CHECK(!strcmp(output, "unchanged"));
    CHECK(sheet_translate_formula("=A1", 1, 1, output, 3) == SHEET_TEXT_TOO_LONG);
    CHECK(!strcmp(output, "unchanged"));
    strcpy(output, "=a1+$B2");
    CHECK(sheet_translate_formula(output, 1, 1, output, sizeof(output)) == SHEET_OK);
    CHECK(!strcmp(output, "=B2+$B3"));
    strcpy(input, "=A1");
    for (i = 0; i < 30; ++i) strcat(input, "+A1");
    strcpy(output, "unchanged");
    CHECK(sheet_translate_formula(input, 8191, 255, output, sizeof(output)) == SHEET_TEXT_TOO_LONG);
    CHECK(!strcmp(output, "unchanged"));
    CHECK(sheet_translate_formula(0, 0, 0, output, sizeof(output)) == SHEET_BAD_ADDRESS);
}

static void test_paste_geometry(void)
{
    SheetRange selected, destination, old;
    unsigned short rr, cc;
    CHECK(sheet_parse_range("B2", &selected));
    CHECK(sheet_paste_extent(&selected, 3, 4, &destination) == SHEET_OK);
    CHECK(destination.row0 == 1 && destination.col0 == 1 &&
          destination.row1 == 3 && destination.col1 == 4);
    CHECK(sheet_paste_shape(&selected, 3, 4, &rr, &cc) == SHEET_OK && rr == 1 && cc == 1);
    CHECK(sheet_parse_range("A1:F4", &selected));
    CHECK(sheet_paste_shape(&selected, 2, 3, &rr, &cc) == SHEET_OK && rr == 2 && cc == 2);
    rr = 77; cc = 88;
    CHECK(sheet_paste_shape(&selected, 3, 3, &rr, &cc) == SHEET_BAD_ADDRESS && rr == 77 && cc == 88);
    CHECK(sheet_paste_shape(&selected, 2, 4, &rr, &cc) == SHEET_BAD_ADDRESS);
    CHECK(sheet_paste_shape(&selected, 0, 4, &rr, &cc) == SHEET_BAD_ADDRESS);
    CHECK(sheet_parse_range("IV8192", &selected));
    old = destination;
    CHECK(sheet_paste_extent(&selected, 2, 1, &destination) == SHEET_BAD_ADDRESS);
    CHECK(!memcmp(&destination, &old, sizeof(old)));
    CHECK(sheet_paste_extent(&selected, 65535U, 65535U, &destination) == SHEET_BAD_ADDRESS);
    CHECK(sheet_paste_shape(&selected, 1, 1, &rr, &cc) == SHEET_OK);
    selected.row0 = 1; selected.row1 = 0;
    CHECK(sheet_paste_extent(&selected, 1, 1, &destination) == SHEET_BAD_ADDRESS);
}

static void test_copy_and_appearance(void)
{
    const SheetCell *cell;
    SheetCell snapshot;
    SheetAppearance appearance, bad;
    unsigned short revision;
    CHECK(sizeof(SheetAppearance) == 8);
    sheet_init(&sheet);
    CHECK(sheet_set(&sheet, 0, 0, "3") == SHEET_OK);
    cell = sheet_get(&sheet, 0, 0);
    CHECK(cell && !cell->appearance.font_id && !cell->appearance.point_size &&
          !cell->appearance.flags && !cell->appearance.alignment &&
          !cell->appearance.foreground && cell->appearance.background == 15 &&
          !cell->appearance.border);
    CHECK(sheet_set(&sheet, 0, 1, "5") == SHEET_OK);
    CHECK(sheet_set(&sheet, 1, 0, "11") == SHEET_OK);
    CHECK(sheet_set(&sheet, 1, 1, "7") == SHEET_OK);
    CHECK(sheet_set(&sheet, 5, 5, "=A1+$B$1+A$1+$A1") == SHEET_OK);
    number(5, 5, 14.0);
    sheet_default_appearance(&appearance);
    appearance.font_id = 0x1000;
    appearance.point_size = 14;
    appearance.flags = SHEET_STYLE_BOLD | SHEET_STYLE_ITALIC;
    appearance.alignment = 2;
    appearance.foreground = 4;
    appearance.background = 14;
    appearance.border = SHEET_BORDER_LEFT | SHEET_BORDER_BOTTOM;
    CHECK(sheet_set_appearance(&sheet, 5, 5, &appearance) == SHEET_OK);
    CHECK(sheet_set_format(&sheet, 5, 5, SHEET_FMT_CURRENCY, 1) == SHEET_OK);
    memcpy(&snapshot, sheet_get(&sheet, 5, 5), sizeof(snapshot));
    CHECK(sheet_copy_cell(&sheet, 6, 6, &snapshot, 1) == SHEET_OK);
    cell = sheet_get(&sheet, 6, 6);
    CHECK(cell && !strcmp(cell->text, "=B2+$B$1+B$1+$A2"));
    CHECK(cell && cell->format == SHEET_FMT_CURRENCY && cell->decimals == 1);
    CHECK(cell && !memcmp(&cell->appearance, &appearance, sizeof(appearance)));
    number(6, 6, 28.0);
    CHECK(sheet_copy_cell(&sheet, 7, 7, &snapshot, 0) == SHEET_OK);
    number(7, 7, 14.0);
    CHECK(sheet_copy_cell(&sheet, 5, 5, sheet_get(&sheet, 5, 5), 1) == SHEET_OK);
    number(5, 5, 14.0);
    CHECK(sheet_set_text(&sheet, 9, 9, "00123") == SHEET_OK);
    CHECK(sheet_copy_cell(&sheet, 9, 10, sheet_get(&sheet, 9, 9), 1) == SHEET_OK);
    CHECK(sheet_get(&sheet, 9, 10)->kind == SHEET_CELL_TEXT &&
          !strcmp(sheet_get(&sheet, 9, 10)->text, "00123"));
    CHECK(sheet_set_external(&sheet, 10, 10, "=OPAQUE()", 9.0) == SHEET_OK);
    memcpy(&before, &sheet, sizeof(sheet));
    CHECK(sheet_copy_cell(&sheet, 10, 11, sheet_get(&sheet, 10, 10), 1) == SHEET_UNSUPPORTED);
    CHECK(!memcmp(&sheet, &before, sizeof(sheet)));
    CHECK(sheet_copy_cell(&sheet, 10, 11, sheet_get(&sheet, 10, 10), 0) == SHEET_OK);
    number(10, 11, 9.0);
    CHECK(sheet_get(&sheet, 10, 11)->kind == SHEET_CELL_EXTERNAL);
    CHECK(sheet_set(&sheet, 20, 20, "=A1") == SHEET_OK);
    memcpy(&before, &sheet, sizeof(sheet));
    CHECK(sheet_copy_cell(&sheet, 0, 0, sheet_get(&sheet, 20, 20), 1) == SHEET_BAD_ADDRESS);
    CHECK(!memcmp(&sheet, &before, sizeof(sheet)));
    bad = appearance; bad.foreground = 16;
    revision = sheet.revision;
    CHECK(sheet_set_appearance(&sheet, 0, 0, &bad) == SHEET_BAD_NUMBER);
    CHECK(sheet.revision == revision);
    bad = appearance; bad.point_size = 3;
    CHECK(sheet_set_appearance(&sheet, 0, 0, &bad) == SHEET_BAD_NUMBER);
    bad.point_size = 73;
    CHECK(sheet_set_appearance(&sheet, 0, 0, &bad) == SHEET_BAD_NUMBER);
    bad.point_size = 255;
    CHECK(sheet_set_appearance(&sheet, 30, 30, &bad) == SHEET_BAD_NUMBER && !sheet_get(&sheet, 30, 30));
    bad = appearance; bad.flags = 16;
    CHECK(sheet_set_appearance(&sheet, 0, 0, &bad) == SHEET_BAD_NUMBER);
    CHECK(sheet.revision == revision);
    memcpy(&before, &sheet, sizeof(sheet));
    snapshot.appearance = appearance; snapshot.appearance.point_size = 255;
    CHECK(sheet_copy_cell(&sheet, 30, 30, &snapshot, 0) == SHEET_BAD_NUMBER);
    snapshot.appearance = appearance; snapshot.appearance.flags = 128;
    CHECK(sheet_copy_cell(&sheet, 30, 30, &snapshot, 0) == SHEET_BAD_NUMBER);
    CHECK(!memcmp(&before, &sheet, sizeof(sheet)));
    CHECK(sheet_copy_cell(&sheet, 9, 10, 0, 0) == SHEET_OK);
    CHECK(!sheet_get(&sheet, 9, 10));
}

static void test_sparse_ranges(void)
{
    SheetRange range;
    SheetAppearance appearance;
    unsigned short count, revision;
    sheet_init(&sheet);
    CHECK(sheet_set(&sheet, 0, 0, "5") == SHEET_OK);
    CHECK(sheet_set(&sheet, 1, 1, "=A1*2") == SHEET_OK);
    CHECK(sheet_set(&sheet, 10, 10, "20") == SHEET_OK);
    CHECK(sheet_parse_range("A1:D4", &range));
    count = sheet.count;
    CHECK(sheet_format_range(&sheet, &range, SHEET_FMT_PERCENT, 1) == SHEET_OK);
    CHECK(sheet.count == count && sheet_get(&sheet, 1, 1)->format == SHEET_FMT_PERCENT);
    CHECK(sheet_get(&sheet, 10, 10)->format == SHEET_FMT_GENERAL);
    revision = sheet.revision;
    CHECK(sheet_format_range(&sheet, &range, SHEET_FMT_PERCENT, 1) == SHEET_OK);
    CHECK(sheet.revision == revision);
    sheet_default_appearance(&appearance); appearance.alignment = 3;
    CHECK(sheet_appearance_range(&sheet, &range, &appearance) == SHEET_OK);
    CHECK(sheet.count == count && sheet_get(&sheet, 0, 0)->appearance.alignment == 3 &&
          sheet_get(&sheet, 1, 1)->appearance.alignment == 3 &&
          sheet_get(&sheet, 10, 10)->appearance.alignment == 0);
    revision = sheet.revision;
    appearance.background = 16;
    CHECK(sheet_appearance_range(&sheet, &range, &appearance) == SHEET_BAD_NUMBER);
    CHECK(sheet.revision == revision);
    sheet_default_appearance(&appearance); appearance.point_size = 255;
    CHECK(sheet_appearance_range(&sheet, &range, &appearance) == SHEET_BAD_NUMBER);
    appearance.point_size = 0; appearance.flags = 16;
    CHECK(sheet_appearance_range(&sheet, &range, &appearance) == SHEET_BAD_NUMBER);
    CHECK(sheet.revision == revision);
    CHECK(sheet_format_range(&sheet, &range, 255, 1) == SHEET_BAD_NUMBER);
    CHECK(sheet_clear_range(&sheet, &range) == SHEET_OK);
    CHECK(sheet.count == 1 && !sheet_get(&sheet, 0, 0) && !sheet_get(&sheet, 1, 1));
    number(10, 10, 20.0);
    revision = sheet.revision;
    CHECK(sheet_clear_range(&sheet, &range) == SHEET_OK);
    CHECK(sheet.revision == revision);
}

int main(void)
{
    translation("=A1+$A1+A$1+$A$1", 2, 3, "=D3+$A3+D$1+$A$1");
    test_translation_complete();
    test_paste_geometry();
    test_copy_and_appearance();
    test_sparse_ranges();
    printf("spreadsheet edit/GeoCalc ports: %u checks; %u failures; Sheet=%lu bytes\n",
           checks, failures, (unsigned long)sizeof(Sheet));
    return failures ? EXIT_FAILURE : EXIT_SUCCESS;
}
