#include "sheet.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static Sheet sheet;
static int failures, checks;

#define CHECK(test) check((test), #test, __LINE__)

static void check(int ok, const char *description, int line)
{
    ++checks;
    if (!ok) { ++failures; fprintf(stderr, "line %d: %s\n", line, description); }
}

static double abs_number(double x) { return x < 0.0 ? -x : x; }

static void expect_number(unsigned short row, unsigned short col, double n)
{
    SheetValue v;
    v = sheet_value(&sheet, row, col);
    if (v.kind != SHEET_VALUE_NUMBER)
        fprintf(stderr, "cell %u,%u '%s' returned kind=%u error=%u\n", (unsigned)row, (unsigned)col,
                sheet_get(&sheet, row, col) ? sheet_get(&sheet, row, col)->text : "<blank>",
                (unsigned)v.kind, (unsigned)v.error);
    CHECK(v.kind == SHEET_VALUE_NUMBER);
    if (v.kind == SHEET_VALUE_NUMBER)
        CHECK(abs_number(v.number - n) <= (abs_number(n) + 1.0) * 1.0e-11);
}

static void formula(const char *input, double n)
{
    CHECK(sheet_set(&sheet, 10, 10, input) == SHEET_OK);
    expect_number(10, 10, n);
}

static void expect_error(const char *input, unsigned char error)
{
    SheetValue v;
    CHECK(sheet_set(&sheet, 10, 10, input) == SHEET_OK);
    v = sheet_value(&sheet, 10, 10);
    if (v.kind != SHEET_VALUE_ERROR || v.error != error)
        fprintf(stderr, "formula %s returned kind=%u err=%u expected=%u\n", input, (unsigned)v.kind, (unsigned)v.error, (unsigned)error);
    CHECK(v.kind == SHEET_VALUE_ERROR && v.error == error);
}

static void format_number(double n, unsigned char format, unsigned char decimals, const char *expected)
{
    char out[128];
    sheet_format_number(n, format, decimals, out, sizeof(out));
    if (strcmp(out, expected)) fprintf(stderr, "format %g yielded '%s', expected '%s'\n", n, out, expected);
    CHECK(!strcmp(out, expected));
}

static void test_addresses(void)
{
    unsigned short r, c;
    const char *end;
    char out[20];
    SheetRange range;
    CHECK(sheet_parse_address("$iv$8192+1", &r, &c, &end));
    CHECK(r == 8191 && c == 255 && !strcmp(end, "+1"));
    CHECK(!sheet_parse_address("IW1", &r, &c, &end));
    CHECK(!sheet_parse_address("A8193", &r, &c, &end));
    CHECK(!sheet_parse_address("A0", &r, &c, &end));
    CHECK(!sheet_parse_address("A01", &r, &c, &end));
    CHECK(!sheet_parse_address("1A", &r, &c, &end));
    sheet_address(8191, 255, out, sizeof(out)); CHECK(!strcmp(out, "IV8192"));
    sheet_address(0, 26, out, sizeof(out)); CHECK(!strcmp(out, "AA1"));
    CHECK(sheet_parse_range("  $C$12 : A2  ", &range));
    CHECK(range.row0 == 1 && range.row1 == 11 && range.col0 == 0 && range.col1 == 2);
    CHECK(!sheet_parse_range("A1:B2junk", &range));
}

static void test_calculations(void)
{
    char text[128];
    SheetValue v;
    sheet_init(&sheet);
    CHECK(sheet_value(&sheet, 0, 0).kind == SHEET_VALUE_BLANK);
    CHECK(sheet_set(&sheet, 0, 0, "10") == SHEET_OK);
    CHECK(sheet_set_number(&sheet, 0, 1, 20.0) == SHEET_OK);
    CHECK(sheet_set(&sheet, 0, 2, "=SUM(A1:B1)") == SHEET_OK);
    CHECK(sheet_set(&sheet, 0, 3, "=C1*2") == SHEET_OK);
    expect_number(0, 3, 60.0);
    CHECK(sheet_set(&sheet, 0, 0, "12") == SHEET_OK);
    expect_number(0, 3, 64.0);
    CHECK(sheet_set_text(&sheet, 1, 0, "label") == SHEET_OK);
    CHECK(sheet_set(&sheet, 1, 1, "-3.5e1") == SHEET_OK);
    formula("=SUM(A1:B2)", -3.0);
    formula("=SUM(B2:A1)", -3.0);
    formula("=AVERAGE(A1:B2)", -1.0);
    formula("=COUNT(A1:B2)", 3.0);
    formula("=MIN(A1:B2)", -35.0);
    formula("=MAX(A1:B2)", 20.0);
    formula("=SUM()", 0.0);
    formula("=COUNT()", 0.0);
    formula("=SUM(1;2;3)", 6.0);
    formula("=1+2*3^2", 19.0);
    formula("=-2^2", -4.0);
    formula("=(-2)^2", 4.0);
    formula("=2^3^2", 512.0);
    formula("=2^-2", 0.25);
#ifndef SHEET_NO_LIBM
    formula("=9^0.5", 3.0);
#endif
    formula("=ABS(-12.5)", 12.5);
    formula("=SQRT(25)", 5.0);
    formula("=SQRT(1e300)", 1e150);
    formula("=ROUND(12.345,2)", 12.35);
    formula("=ROUND(-12.345,2)", -12.35);
    formula("=ROUND(12345,-2)", 12300.0);
    formula("=INT(-1.1)", -2.0);
    formula("=INT(10000000000.8)", 10000000000.0);
    formula("=MOD(-3,2)", 1.0);
    formula("=MOD(3,-2)", -1.0);
    formula("=AND(TRUE,1<2,NOT(0))", 1.0);
    formula("=OR(FALSE,0,3)", 1.0);
    formula("=AND(A1:B1)", 1.0);
    formula("=PI()", 3.141592653589793);
    formula("=Z99+2", 2.0);
    formula("=IF(1<2,5,1/0)", 5.0);
    formula("=IF(FALSE,1/0,7)", 7.0);
    CHECK(sheet_set(&sheet, 2, 0, "=IF(FALSE,A3,3)") == SHEET_OK);
    expect_number(2, 0, 3.0);
    CHECK(sheet_set(&sheet, 10, 10, "=IF(A1>0,\"A\"\"B\",\"No\")") == SHEET_OK);
    sheet_format(&sheet, 10, 10, text, sizeof(text)); CHECK(!strcmp(text, "A\"B"));
    formula("=\"Hello\"=\"hELLo\"", 1.0);
    formula("=\"A\"\"B\"=\"A\"\"B\"", 1.0);
    expect_error("=1/0", SHEET_ERR_DIV0);
    expect_error("=0^-1", SHEET_ERR_DIV0);
    expect_error("=AVERAGE(Z80:Z90)", SHEET_ERR_DIV0);
    expect_error("=A2+1", SHEET_ERR_VALUE);
    expect_error("=SUM(K11:K11)", SHEET_ERR_CYCLE);
    expect_error("=SUM(A1:IV8192)", SHEET_ERR_CYCLE);
    expect_error("=IW1", SHEET_ERR_REF);
    expect_error("=A8193", SHEET_ERR_REF);
    expect_error("=UNKNOWN(1)", SHEET_ERR_NAME);
    expect_error("=1+", SHEET_ERR_PARSE);
    expect_error("=IF(TRUE,1)", SHEET_ERR_PARSE);
    expect_error("=IF(TRUE,1,\"unterminated)", SHEET_ERR_PARSE);
    expect_error("=SQRT(-1)", SHEET_ERR_NUM);
    expect_error("=1e300*1e300", SHEET_ERR_NUM);
    expect_error("=MOD(1,0)", SHEET_ERR_DIV0);
    CHECK(sheet_set(&sheet, 10, 10, "=1+2") == SHEET_OK);
    v = sheet_value(&sheet, 10, 10); CHECK(v.kind == SHEET_VALUE_NUMBER && v.number == 3.0);
}

static void test_cycles_and_cache(void)
{
    SheetValue v;
    unsigned short i;
    char addr[20], formula_text[30];
    sheet_init(&sheet);
    CHECK(sheet_set(&sheet, 0, 0, "=B1") == SHEET_OK);
    CHECK(sheet_set(&sheet, 0, 1, "=A1") == SHEET_OK);
    v = sheet_value(&sheet, 0, 0); CHECK(v.error == SHEET_ERR_CYCLE);
    v = sheet_value(&sheet, 0, 1); CHECK(v.error == SHEET_ERR_CYCLE);
    CHECK(sheet_set(&sheet, 0, 1, "4") == SHEET_OK);
    expect_number(0, 0, 4.0);
    CHECK(sheet_set_external(&sheet, 0, 2, "=UNSUPPORTED_WQ1()", 6.0) == SHEET_OK);
    CHECK(sheet_set(&sheet, 0, 3, "=C1*2") == SHEET_OK);
    v = sheet_value(&sheet, 0, 3); CHECK(v.kind == SHEET_VALUE_NUMBER && v.number == 12.0 && v.warning);
    CHECK(sheet_set_number(&sheet, 0, 2, 7.0) == SHEET_OK);
    v = sheet_value(&sheet, 0, 3); CHECK(v.kind == SHEET_VALUE_NUMBER && v.number == 14.0 && !v.warning);
    sheet_init(&sheet);
    for (i = 0; i < SHEET_MAX_EVAL_DEPTH + 2; ++i) {
        sheet_address((unsigned short)(i + 1), 0, addr, sizeof(addr));
        strcpy(formula_text, "="); strcat(formula_text, addr);
        CHECK(sheet_set(&sheet, i, 0, formula_text) == SHEET_OK);
    }
    CHECK(sheet_set_number(&sheet, SHEET_MAX_EVAL_DEPTH + 2, 0, 5.0) == SHEET_OK);
    v = sheet_value(&sheet, 0, 0); CHECK(v.error == SHEET_ERR_LIMIT);
}

static void test_formatting(void)
{
    char guard[8];
    sheet_init(&sheet);
    format_number(0.0, SHEET_FMT_GENERAL, 2, "0");
    format_number(12.5, SHEET_FMT_GENERAL, 2, "12.5");
    format_number(0.000001, SHEET_FMT_GENERAL, 2, "0.000001");
    format_number(12.345, SHEET_FMT_FIXED, 2, "12.35");
    format_number(9.999, SHEET_FMT_FIXED, 2, "10.00");
    format_number(0.004, SHEET_FMT_FIXED, 2, "0.00");
    format_number(0.006, SHEET_FMT_FIXED, 2, "0.01");
    format_number(0.125, SHEET_FMT_PERCENT, 1, "12.5%");
    format_number(-15.25, SHEET_FMT_CURRENCY, 2, "-$15.25");
    format_number(123.0, SHEET_FMT_SCIENTIFIC, 2, "1.23E+2");
    memset(guard, 'X', sizeof(guard));
    sheet_format_number(100.0, SHEET_FMT_GENERAL, 2, guard + 2, 1);
    CHECK(guard[2] == 0 && guard[1] == 'X' && guard[3] == 'X');
    sheet_format_number(100.0, SHEET_FMT_GENERAL, 2, guard + 4, 0);
    CHECK(guard[4] == 'X');
}

static void test_mutation_limits(void)
{
    char text[SHEET_TEXT_MAX + 2];
    unsigned short i, count, revision;
    sheet_init(&sheet);
    memset(text, 'a', SHEET_TEXT_MAX); text[SHEET_TEXT_MAX] = 0;
    CHECK(sheet_set_text(&sheet, 0, 0, text) == SHEET_OK);
    CHECK(strlen(sheet_get(&sheet, 0, 0)->text) == SHEET_TEXT_MAX);
    text[SHEET_TEXT_MAX] = 'b'; text[SHEET_TEXT_MAX + 1] = 0;
    revision = sheet.revision;
    CHECK(sheet_set_text(&sheet, 0, 0, text) == SHEET_TEXT_TOO_LONG);
    CHECK(sheet.revision == revision && strlen(sheet_get(&sheet, 0, 0)->text) == SHEET_TEXT_MAX);
    count = sheet.count; revision = sheet.revision;
    CHECK(sheet_set(&sheet, 0, 1, "1e999") == SHEET_BAD_NUMBER);
    CHECK(sheet.count == count && sheet.revision == revision && !sheet_get(&sheet, 0, 1));
    CHECK(sheet_set(&sheet, 0, 0, "'123") == SHEET_OK);
    CHECK(sheet_get(&sheet, 0, 0)->kind == SHEET_CELL_TEXT);
    CHECK(sheet_set(&sheet, 0, 0, sheet_get(&sheet, 0, 0)->text) == SHEET_OK);
    expect_number(0, 0, 123.0);
    sheet_init(&sheet);
    for (i = 0; i < SHEET_MAX_CELLS; ++i) CHECK(sheet_set_number(&sheet, i, 0, i) == SHEET_OK);
    CHECK(sheet.count == SHEET_MAX_CELLS);
    CHECK(sheet_set(&sheet, 8000, 255, "full") == SHEET_FULL);
    CHECK(sheet_set(&sheet, 1, 0, "") == SHEET_OK);
    CHECK(!sheet_cell_at(&sheet, 1) && sheet.count == SHEET_MAX_CELLS - 1);
    CHECK(sheet_cell_at(&sheet, SHEET_MAX_CELLS - 1) != 0);
    CHECK(sheet_set(&sheet, 8000, 255, "reused") == SHEET_OK);
    CHECK(sheet.count == SHEET_MAX_CELLS && sheet_cell_at(&sheet, 1)->row == 8000);
}

static void test_chart_series(void)
{
    SheetRange r;
    double values[4];
    unsigned char valid[4];
    sheet_init(&sheet);
    CHECK(sheet_set_number(&sheet, 0, 0, 4.0) == SHEET_OK);
    CHECK(sheet_set_text(&sheet, 1, 0, "gap") == SHEET_OK);
    CHECK(sheet_set(&sheet, 3, 0, "=A1*3") == SHEET_OK);
    CHECK(sheet_parse_range("A1:A4", &r));
    CHECK(sheet_series(&sheet, &r, values, valid, 4) == 4);
    CHECK(valid[0] && !valid[1] && !valid[2] && valid[3] && values[3] == 12.0);
    CHECK(sheet_series(&sheet, &r, values, valid, 3) == -1);
    CHECK(sheet_parse_range("A1:B2", &r));
    CHECK(sheet_series(&sheet, &r, values, valid, 4) == -1);
}

static void test_parser_fuzz(void)
{
    unsigned long random;
    char input[SHEET_TEXT_MAX + 1];
    const char alphabet[] = "0123456789+-*/^()=<>:,;ABCDEFGHIJKLMNOPQRSTUVWXYZ$\" .";
    unsigned short i, j, length;
    random = 0x12345678UL;
    sheet_init(&sheet);
    for (i = 0; i < 3000; ++i) {
        random = random * 1664525UL + 1013904223UL;
        length = (unsigned short)(random % (SHEET_TEXT_MAX - 1) + 1);
        input[0] = '=';
        for (j = 1; j <= length; ++j) {
            random = random * 1664525UL + 1013904223UL;
            input[j] = alphabet[random % (sizeof(alphabet) - 1)];
        }
        input[length + 1] = 0;
        CHECK(sheet_set(&sheet, 0, 0, input) == SHEET_OK);
        sheet_value(&sheet, 0, 0);
    }
}

int main(void)
{
    CHECK(sizeof(Sheet) < 65536UL);
    test_addresses();
    test_calculations();
    test_cycles_and_cache();
    test_formatting();
    test_mutation_limits();
    test_chart_series();
    test_parser_fuzz();
    printf("sheet engine: %d checks; %d failures; sizeof(Sheet)=%lu\n", checks, failures, (unsigned long)sizeof(Sheet));
    return failures ? EXIT_FAILURE : EXIT_SUCCESS;
}
