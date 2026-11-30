/* Host checks for the German presentation layer. */
#include "locale_de.h"
#include "../engine/sheet.h"
#include <stdio.h>
#include <string.h>
static int failures, checks;
#define CHECK(x) do { ++checks; if (!(x)) { ++failures; printf("line%d: %s\n", __LINE__, #x); } } while (0)
static void in(const char *s, const char *expect, unsigned char fmt)
{
    char out[160]; unsigned char f, d;
    CHECK(de_input(s, out, sizeof(out), &f, &d) == 0);
    if (strcmp(out, expect) || f != fmt) { ++failures; printf("in [%s] -> [%s] fmt %u (want [%s] %u)\n", s, out, f, expect, fmt); }
    ++checks;
}
static void disp(const char *s, unsigned char kind, const char *expect)
{
    char out[160];
    de_display(s, kind, out, sizeof(out));
    if (strcmp(out, expect)) { ++failures; printf("disp [%s] -> [%s] (want [%s])\n", s, out, expect); }
    ++checks;
}
static void num(double n, unsigned char fmt, unsigned char dec, const char *expect)
{
    char out[64];
    sheet_format_number(n, fmt, dec, out, sizeof(out));
    de_number(out, sizeof(out), fmt);
    if (strcmp(out, expect)) { ++failures; printf("num %g -> [%s] (want [%s])\n", n, out, expect); }
    ++checks;
}
int main(void)
{
    in("1,5", "1.5", DE_NO_FORMAT);
    in("1.5", "1.5", DE_NO_FORMAT);
    in("1.234,5", "1234.5", DE_NO_FORMAT);
    in("1.234.567", "1234567", DE_NO_FORMAT);
    in("1.500", "1500", DE_NO_FORMAT);
    in("0.125", "0.125", DE_NO_FORMAT);
    in("-12,25", "-12.25", DE_NO_FORMAT);
    in("12,5%", "0.125", SHEET_FMT_PERCENT);
    in("5 %", "0.05", SHEET_FMT_PERCENT);
    in("125%", "1.25", SHEET_FMT_PERCENT);
    in("3,50 \xdb", "3.50", SHEET_FMT_CURRENCY);
    in("1.200 EUR", "1200", SHEET_FMT_CURRENCY);
    in("1,5E3", "1.5E3", DE_NO_FORMAT);
    in("30.11.2026", "30.11.2026", DE_NO_FORMAT);
    in("Hallo, Welt", "Hallo, Welt", DE_NO_FORMAT);
    in("1,2,3", "1,2,3", DE_NO_FORMAT);
    in("'1,5", "'1,5", DE_NO_FORMAT);
    in("=SUMME(A1:A3;B1)*1,5", "=SUM(A1:A3,B1)*1.5", DE_NO_FORMAT);
    in("=wenn(B2=0;0;D2/B2)", "=IF(B2=0,0,D2/B2)", DE_NO_FORMAT);
    in("=MITTELWERT($A$1:B7)", "=AVERAGE($A$1:B7)", DE_NO_FORMAT);
    in("=SUM(A1,B1)", "=SUM(A1,B1)", DE_NO_FORMAT);
    in("=WENN(A1>0;\"ja; gut\";\"nein\")", "=IF(A1>0,\"ja; gut\",\"nein\")", DE_NO_FORMAT);
    in("=WURZEL(2)+RUNDEN(PI();2)", "=SQRT(2)+ROUND(PI(),2)", DE_NO_FORMAT);
    in("=UND(WAHR;NICHT(FALSCH))", "=AND(TRUE,NOT(FALSE))", DE_NO_FORMAT);
    disp("=SUM(A1:A3,B1)*1.5", SHEET_CELL_FORMULA, "=SUMME(A1:A3;B1)*1,5");
    disp("=IF(B2=0,0,D2/B2)", SHEET_CELL_FORMULA, "=WENN(B2=0;0;D2/B2)");
    disp("=COUNT(A1:A9)+INT(2.5)+MOD(7,3)", SHEET_CELL_FORMULA, "=ANZAHL(A1:A9)+GANZZAHL(2,5)+REST(7;3)");
    disp("=\"a,b\"&A1", SHEET_CELL_FORMULA, "=\"a,b\"&A1");
    disp("1234.5", SHEET_CELL_NUMBER, "1234,5");
    disp("Text, mit. Punkt", SHEET_CELL_TEXT, "Text, mit. Punkt");
    num(1200.0, SHEET_FMT_CURRENCY, 2, "1.200,00 \xdb");
    num(-1234567.891, SHEET_FMT_FIXED, 2, "-1.234.567,89");
    num(0.333, SHEET_FMT_PERCENT, 1, "33,3%");
    num(1.5, SHEET_FMT_GENERAL, 2, "1,5");
    num(12345.0, SHEET_FMT_GENERAL, 2, "12345");
    num(1500.0, SHEET_FMT_SCIENTIFIC, 2, "1,50E+3");
    num(999.0, SHEET_FMT_CURRENCY, 2, "999,00 \xdb");
    CHECK(!strcmp(de_error_text(SHEET_ERR_REF), "#BEZUG!"));
    printf("locale: %d checks; %d failures\n", checks, failures);
    return failures != 0;
}
