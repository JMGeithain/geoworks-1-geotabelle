/* Reproducible GeoSheet demo generator. This is a host-side C89 tool.
 * Build instructions and expected results are in README.txt.
 */
#include "../app/native_file.h"
#include "../chart/chart_sheet.h"
#include <stdio.h>
#include <string.h>

static Sheet source_sheet, loaded_sheet;
static Wq1Extras source_extras, loaded_extras;
static SheetChartSettings source_graph, loaded_graph;
static ChartData chart;
static unsigned short checks;

static int file_write(void *stream, const unsigned char *bytes,
                      unsigned short count)
{
    return fwrite(bytes, 1, count, (FILE *)stream) == count ? 0 : 1;
}

static int file_read(void *stream, unsigned char *bytes,
                     unsigned short count)
{
    return fread(bytes, 1, count, (FILE *)stream) == count ? 0 : 1;
}

static int set_cell(unsigned short row, unsigned short col, const char *input)
{
    if (sheet_set(&source_sheet, row, col, input) != SHEET_OK) {
        fprintf(stderr, "Could not set demo cell at row %u column %u.\n",
                (unsigned)row + 1, (unsigned)col + 1);
        return 1;
    }
    return 0;
}

static int check(int condition, const char *description)
{
    ++checks;
    if (condition) return 0;
    fprintf(stderr, "Verification failed: %s\n", description);
    return 1;
}

static int check_number(unsigned short row, unsigned short col, double expected)
{
    SheetValue v;
    double difference;
    v = sheet_value(&loaded_sheet, row, col);
    difference = v.number - expected;
    if (difference < 0.0) difference = -difference;
    return check(v.kind == SHEET_VALUE_NUMBER && !v.error &&
                 difference < 0.000000001, "recalculated numeric cell");
}

static int verify_loaded(void)
{
    unsigned short row, col;
    const SheetCell *cell;
    char formatted[64];
    int failed;
    static const double sales[] = {1200.0, 1600.0, 1900.0, 4700.0};
    static const double costs[] = {800.0, 1000.0, 1100.0, 2900.0};
    static const double profits[] = {400.0, 600.0, 800.0, 1800.0};
    static const char *months[] = {"Jan", "Feb", "Mar"};
    static const char *names[] = {"Sales", "Costs", "Profit"};
    failed = check(loaded_sheet.count == 25, "25 occupied cells");
    failed |= check(loaded_extras.count == 0 && loaded_extras.used == 0,
                    "no unsupported imported formulas");
    failed |= check(!loaded_sheet.modified, "loaded workbook starts clean");
    for (row = 1; row <= 4; ++row) {
        failed |= check_number(row, 1, sales[row - 1]);
        failed |= check_number(row, 2, costs[row - 1]);
        failed |= check_number(row, 3, profits[row - 1]);
        failed |= check_number(row, 4, profits[row - 1] / sales[row - 1]);
        for (col = 1; col <= 4; ++col) {
            cell = sheet_get(&loaded_sheet, row, col);
            failed |= check(cell && cell->format ==
                            (col == 4 ? SHEET_FMT_PERCENT : SHEET_FMT_CURRENCY),
                            "saved numeric format");
            failed |= check(cell && cell->decimals == (col == 4 ? 1 : 0),
                            "saved decimal places");
        }
    }
    sheet_format(&loaded_sheet, 4, 1, formatted, sizeof(formatted));
    failed |= check(strcmp(formatted, "$4700") == 0, "total sales display");
    sheet_format(&loaded_sheet, 4, 4, formatted, sizeof(formatted));
    failed |= check(strcmp(formatted, "38.3%") == 0, "total margin display");
    failed |= check(loaded_graph.enabled == 1 && loaded_graph.kind == CHART_COLUMN,
                    "enabled column chart");
    failed |= check(loaded_graph.range.row0 == 0 && loaded_graph.range.col0 == 0 &&
                    loaded_graph.range.row1 == 3 && loaded_graph.range.col1 == 3,
                    "chart range A1:D4 excludes totals and margin");
    failed |= check(chart_from_sheet(&loaded_sheet, &loaded_graph.range, &chart) == 0,
                    "native chart adapter accepts loaded workbook");
    failed |= check(chart.count == 3 && chart.series == 3,
                    "three month categories and three series");
    for (row = 0; row < 3; ++row) {
        failed |= check(strcmp(chart.labels[row], months[row]) == 0,
                        "month chart category");
        failed |= check(strcmp(chart.names[row], names[row]) == 0,
                        "chart legend name");
        failed |= check(chart.valid[0][row] && chart.values[0][row] == sales[row],
                        "sales chart data");
        failed |= check(chart.valid[1][row] && chart.values[1][row] == costs[row],
                        "cost chart data");
        failed |= check(chart.valid[2][row] && chart.values[2][row] == profits[row],
                        "profit chart data");
    }
    /* Prove that formulas, rather than cached totals, survived the file. */
    failed |= check(sheet_set(&loaded_sheet, 1, 1, "0") == SHEET_OK,
                    "editable loaded sales cell");
    sheet_recalc(&loaded_sheet);
    failed |= check_number(1, 3, -800.0);
    failed |= check_number(1, 4, 0.0);
    failed |= check_number(4, 1, 3500.0);
    failed |= check_number(4, 3, 600.0);
    failed |= check_number(4, 4, 600.0 / 3500.0);
    return failed;
}

int main(int argc, char **argv)
{
    const char *path;
    FILE *file;
    unsigned short row, col;
    int result;
    static const char *inputs[5][5] = {
        {"Month", "Sales", "Costs", "Profit", "Margin"},
        {"Jan", "1200", "800", "=B2-C2", "=IF(B2=0,0,D2/B2)"},
        {"Feb", "1600", "1000", "=B3-C3", "=IF(B3=0,0,D3/B3)"},
        {"Mar", "1900", "1100", "=B4-C4", "=IF(B4=0,0,D4/B4)"},
        {"Total", "=SUM(B2:B4)", "=SUM(C2:C4)", "=SUM(D2:D4)",
                  "=IF(B5=0,0,D5/B5)"}
    };
    if (argc > 2) {
        fprintf(stderr, "Usage: make_examples [output/DEMO.GSS]\n");
        return 2;
    }
    path = argc == 2 ? argv[1] : "DEMO.GSS";
    sheet_init(&source_sheet);
    memset(&source_extras, 0, sizeof(source_extras));
    memset(&source_graph, 0, sizeof(source_graph));
    for (row = 0; row < 5; ++row) {
        for (col = 0; col < 5; ++col) {
            if (set_cell(row, col, inputs[row][col])) return 1;
            if (row && col && sheet_set_format(&source_sheet, row, col,
                    (unsigned char)(col == 4 ? SHEET_FMT_PERCENT : SHEET_FMT_CURRENCY),
                    (unsigned char)(col == 4 ? 1 : 0)) != SHEET_OK) return 1;
        }
    }
    sheet_recalc(&source_sheet);
    source_graph.enabled = 1;
    source_graph.kind = CHART_COLUMN;
    source_graph.range.row0 = 0; source_graph.range.col0 = 0;
    source_graph.range.row1 = 3; source_graph.range.col1 = 3;
    file = fopen(path, "wb");
    if (!file) { fprintf(stderr, "Could not create %s.\n", path); return 1; }
    result = native_sheet_save(file_write, file, &source_sheet,
                               &source_extras, &source_graph);
    if (fclose(file) || result != WQ1_OK) {
        fprintf(stderr, "Could not finish writing %s.\n", path); return 1;
    }
    file = fopen(path, "rb");
    if (!file) { fprintf(stderr, "Could not reopen %s.\n", path); return 1; }
    result = native_sheet_load(file_read, file, &loaded_sheet,
                               &loaded_extras, &loaded_graph);
    if (fclose(file) || result != WQ1_OK) {
        fprintf(stderr, "Native loader rejected %s (error %d).\n", path, result);
        return 1;
    }
    if (verify_loaded()) return 1;
    printf("Created %s; native load/formula/format/chart verification: %u checks passed.\n",
           path, (unsigned)checks);
    return 0;
}
