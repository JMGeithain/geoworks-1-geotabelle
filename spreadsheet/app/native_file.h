#ifndef GEOS1_NATIVE_SHEET_FILE_H
#define GEOS1_NATIVE_SHEET_FILE_H
#include "../wq1/wq1.h"

typedef struct SheetChartSettings {
    unsigned char enabled, kind;
    SheetRange range;
    /* Native workbook view preferences; zero defaults are accepted in v1. */
    unsigned short font_id, point_size;
    unsigned char borders;
    unsigned short page_width,page_height,margin_left,margin_top,margin_right,margin_bottom;

} SheetChartSettings;

/* Native GeoSheet file, little-endian IEEE-double records. Version 2
 * stores cell appearance and WQ1 layout; the reader also accepts version 1.
 * Load into a temporary Sheet/Extras and commit only on success.
 */
int native_sheet_save(Wq1Write writer, void *stream, Sheet *sheet,
                       const Wq1Extras *extras,
                       const SheetChartSettings *chart);
int native_sheet_load(Wq1Read reader, void *stream, Sheet *sheet,
                       Wq1Extras *extras, SheetChartSettings *chart);
int native_sheet_save_ex(Wq1Write writer, void *stream, Sheet *sheet,
                          const Wq1Extras *extras,
                          const SheetChartSettings *chart,
                          const Wq1Layout *layout);
int native_sheet_load_ex(Wq1Read reader, void *stream, Sheet *sheet,
                          Wq1Extras *extras, SheetChartSettings *chart,
                          Wq1Layout *layout);
#endif
