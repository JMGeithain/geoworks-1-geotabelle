#ifndef GEOS1_INFO_DE_H
#define GEOS1_INFO_DE_H
#include "../chart/chart.h"
/* Info dialog of GeoTabelle: size of its GenView and position of the logo. */
#define INFO_WIDTH 360
#define INFO_HEIGHT 262
#define INFO_LOGO_Y 76
void app_paint_info(const ChartPainter *painter, unsigned short width, unsigned short height);
#endif
