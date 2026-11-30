#ifndef GEOS1_CHART_SHEET_H
#define GEOS1_CHART_SHEET_H
#include "chart.h"
#include "../engine/sheet.h"

/* Multi-column selections use the first column as category labels and up to
 * three remaining columns as numeric series. A one-column selection charts
 * its values using row numbers. A text header row is recognized separately.
 * Returns 0, 1 for no numeric data, 2 for an invalid/oversize selection.
 */
int chart_from_sheet(Sheet *sheet, const SheetRange *range, ChartData *data);
#endif
