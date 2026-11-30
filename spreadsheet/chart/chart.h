#ifndef GEOS1_CHART_H
#define GEOS1_CHART_H

/* Small, allocation-free chart renderer. A native GEOS adapter implements
 * these primitives with the application's GState. Coordinates are pixels.
 */
#define CHART_MAX_POINTS 32
#define CHART_MAX_SERIES 3
#define CHART_LABEL_MAX 16
#define CHART_COLUMN 0
#define CHART_LINE 1
#define CHART_BAR 2
#define CHART_PIE 3
#define CHART_AREA 4
#define CHART_SCATTER 5
#define CHART_STACKED_COLUMN 6
#define CHART_LAST 6

typedef struct ChartData {
    unsigned short count, series;
    char title[40];
    char labels[CHART_MAX_POINTS][CHART_LABEL_MAX + 1];
    char names[CHART_MAX_SERIES][CHART_LABEL_MAX + 1];
    double values[CHART_MAX_SERIES][CHART_MAX_POINTS];
    unsigned char valid[CHART_MAX_SERIES][CHART_MAX_POINTS];
} ChartData;

typedef struct ChartPainter {
    void *context;
    void (*line)(void *context, int x0, int y0, int x1, int y1,
                 unsigned short color);
    void (*fill)(void *context, int left, int top, int right, int bottom,
                 unsigned short color);
    void (*text)(void *context, int x, int y, const char *text,
                 unsigned short color);
    void (*font)(void *context, unsigned short font_id,
                 unsigned short points, unsigned short style);
} ChartPainter;

/* Returns 0 on success, 1 for no numeric data, 2 for invalid arguments.
 * Draws into a minimum 220x140 rectangle. Missing values create line gaps.
 */
int chart_validate(const ChartData *data, unsigned short kind);
int chart_draw(const ChartData *data, unsigned short kind,
               int left, int top, int width, int height,
               const ChartPainter *painter);
void chart_number(double value, char *text, unsigned short capacity);

#endif
