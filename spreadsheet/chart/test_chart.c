#include "chart.h"
#include <float.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct PaintedRect {
    int left, top, right, bottom;
    unsigned short color;
} PaintedRect;
typedef struct Audit {
    unsigned long lines, fills, labels, series_lines, fonts;
    int outside, inverted, left, top, right, bottom;
    int audit_numeric_x, text_extent_outside, negative_label, scientific_label;
    unsigned short numeric_labels, longest_label, saw_2400;
    PaintedRect rects[128];
    unsigned short recorded;
} Audit;

static unsigned checks, failures;
static ChartData data;
static Audit audit;
static ChartPainter painter;
#define CHECK(x) check((x), #x, __LINE__)

static void check(int ok, const char *description, int line)
{
    ++checks;
    if (!ok) { ++failures; fprintf(stderr, "line %d: %s\n", line, description); }
}
static void point(Audit *a, int x, int y)
{
    if (x < a->left || y < a->top || x > a->right || y > a->bottom)
        a->outside = 1;
}
static void draw_line(void *context, int x0, int y0, int x1, int y1, unsigned short color)
{
    Audit *a;
    a = (Audit *)context;
    point(a, x0, y0); point(a, x1, y1); ++a->lines;
    if (color == 9 || color == 12 || color == 2) ++a->series_lines;
}
static void draw_fill(void *context, int x0, int y0, int x1, int y1, unsigned short color)
{
    Audit *a;
    PaintedRect *r;
    a = (Audit *)context;
    point(a, x0, y0); point(a, x1, y1); ++a->fills;
    if (x0 > x1 || y0 > y1) a->inverted = 1;
    if (a->recorded < 128) {
        r = &a->rects[a->recorded++];
        r->left = x0; r->top = y0; r->right = x1; r->bottom = y1; r->color = color;
    }
}
static void draw_text(void *context, int x, int y, const char *text, unsigned short color)
{
    Audit *a;
    unsigned short length;
    a = (Audit *)context;
    (void)color;
    point(a, x, y); ++a->labels;
    if (a->audit_numeric_x && y == a->bottom - 42) {
        ++a->numeric_labels;
        length = (unsigned short)strlen(text);
        if (length > a->longest_label) a->longest_label = length;
        if (x < a->left + 2 || (long)x + (long)length * 7 > (long)a->right - 3)
            a->text_extent_outside = 1;
        if (text[0] == '-') a->negative_label = 1;
        if (strchr(text, 'e')) a->scientific_label = 1;
        if (!strcmp(text, "2400")) a->saw_2400 = 1;
    }
}
static void draw_font(void *context, unsigned short font, unsigned short size, unsigned short style)
{
    Audit *a;
    a = (Audit *)context;
    CHECK(font == 0 && ((size == 12 && style == 1) || (size == 9 && style == 0)));
    ++a->fonts;
}
static void reset_audit(int left, int top, int width, int height)
{
    memset(&audit, 0, sizeof(audit));
    audit.left = left; audit.top = top;
    audit.right = left + width - 1; audit.bottom = top + height - 1;
}
static void setup(unsigned short count, unsigned short series)
{
    unsigned short s, i;
    memset(&data, 0, sizeof(data));
    data.count = count; data.series = series;
    strcpy(data.title, "Monthly data");
    strcpy(data.names[0], "Sales"); strcpy(data.names[1], "Costs");
    strcpy(data.names[2], "Profit");
    for (s = 0; s < series; ++s) for (i = 0; i < count; ++i) {
        data.valid[s][i] = 1;
        data.values[s][i] = (double)(i + 1) * (s + 1);
        strcpy(data.labels[i], "Month");
    }
    reset_audit(0, 0, 640, 400);
    painter.context = &audit; painter.line = draw_line;
    painter.fill = draw_fill; painter.text = draw_text; painter.font = 0;
}
static void bounded_draw(unsigned short kind, int left, int top, int width, int height)
{
    reset_audit(left, top, width, height);
    CHECK(chart_validate(&data, kind) == 0);
    CHECK(chart_draw(&data, kind, left, top, width, height, &painter) == 0);
    CHECK(!audit.outside && !audit.inverted && audit.fills && audit.labels);
}
static void test_families_and_bounds(void)
{
    unsigned short kind;
    setup(3, 3);
    for (kind = 0; kind <= CHART_LAST; ++kind) {
        bounded_draw(kind, 0, 0, 640, 400);
        bounded_draw(kind, 100, 200, 220, 140);
        bounded_draw(kind, 32547, 32627, 220, 140);
    }
    setup(CHART_MAX_POINTS, CHART_MAX_SERIES);
    for (kind = 0; kind <= CHART_LAST; ++kind)
        bounded_draw(kind, 0, 0, 220, 140);
    painter.font = draw_font;
    bounded_draw(CHART_COLUMN, 0, 0, 640, 400);
    CHECK(audit.fonts == 2);
    painter.font = 0;
    CHECK(chart_draw(&data, CHART_LAST + 1, 0, 0, 640, 400, &painter) == 2);
    CHECK(chart_draw(&data, CHART_LINE, 0, 0, 100, 100, &painter) == 2);
    CHECK(chart_draw(&data, CHART_LINE, 32548, 0, 220, 140, &painter) == 2);
    CHECK(chart_validate(0, CHART_COLUMN) == 2);
    data.count = 0; CHECK(chart_validate(&data, CHART_COLUMN) == 2);
}
static void test_line_and_area_gaps(void)
{
    setup(4, 1);
    data.valid[0][1] = 0;
    data.values[0][0] = -10.0; data.values[0][2] = 5.0; data.values[0][3] = 10.0;
    bounded_draw(CHART_LINE, 0, 0, 640, 400);
    CHECK(audit.series_lines == 1);
    bounded_draw(CHART_AREA, 0, 0, 640, 400);
    CHECK(audit.series_lines == 1 && audit.fills > 100);
    data.values[0][0] = -1e308; data.values[0][3] = 1e308;
    bounded_draw(CHART_LINE, 0, 0, 640, 400);
    bounded_draw(CHART_AREA, 0, 0, 640, 400);
}
static void test_bar_orientation(void)
{
    PaintedRect *negative, *positive;
    setup(2, 1);
    data.values[0][0] = -10.0; data.values[0][1] = 10.0;
    bounded_draw(CHART_BAR, 0, 0, 640, 400);
    negative = &audit.rects[1]; positive = &audit.rects[2];
    CHECK(negative->color == 9 && positive->color == 9);
    CHECK(negative->left == 64 && negative->right == 346);
    CHECK(positive->left == 346 && positive->right == 628);
    CHECK(negative->right - negative->left > negative->bottom - negative->top);
    CHECK(negative->bottom < positive->top);
}
static void test_stacked_extents(void)
{
    PaintedRect *p0, *p1, *n0, *n1;
    setup(2, 2);
    data.values[0][0] = 3.0; data.values[1][0] = 4.0;
    data.values[0][1] = -2.0; data.values[1][1] = -5.0;
    bounded_draw(CHART_STACKED_COLUMN, 0, 0, 640, 400);
    p0 = &audit.rects[1]; p1 = &audit.rects[2];
    n0 = &audit.rects[3]; n1 = &audit.rects[4];
    CHECK(p0->left == p1->left && p0->right == p1->right);
    CHECK(p0->bottom == 189 && p1->top == 28 && p1->bottom == p0->top);
    CHECK(n0->top == 189 && n1->bottom == 350 && n1->top == n0->bottom);
    data.values[0][0] = 1e308; data.values[1][0] = 1e308;
    reset_audit(0, 0, 640, 400);
    CHECK(chart_validate(&data, CHART_STACKED_COLUMN) == 2);
    CHECK(chart_draw(&data, CHART_STACKED_COLUMN, 0, 0, 640, 400, &painter) == 2);
    CHECK(!audit.fills && !audit.lines && !audit.labels);
}
static void test_scatter_pairs(void)
{
    PaintedRect *first, *second;
    setup(3, 2);
    data.values[0][0] = 1.0; data.values[0][1] = 100.0; data.values[0][2] = 10.0;
    data.values[1][0] = 2.0; data.values[1][1] = 4.0; data.values[1][2] = 3.0;
    data.valid[0][2] = 0;
    bounded_draw(CHART_SCATTER, 0, 0, 640, 400);
    CHECK(audit.series_lines == 0 && audit.fills == 4); /* background,2XY,legend */
    first = &audit.rects[1]; second = &audit.rects[2];
    CHECK(first->color == 12 && second->color == 12);
    CHECK(first->left < 70 && second->right == 628);
    CHECK(first->top > second->top);
    data.valid[0][0] = data.valid[0][1] = 0;
    CHECK(chart_validate(&data, CHART_SCATTER) == 1);
    setup(3, 1);
    bounded_draw(CHART_SCATTER, 0, 0, 640, 400);
    CHECK(audit.fills == 5); /* one series uses indices1,2,3 forX */
}
static void test_pie_semantics(void)
{
    setup(3, 2);
    data.values[0][0] = 4.0; data.values[0][1] = 2.0; data.values[0][2] = 1.0;
    data.values[1][0] = -1000.0; /* ignored second series is not secretly abs'd */
    bounded_draw(CHART_PIE, 0, 0, 640, 400);
    CHECK(audit.fills > 100 && audit.lines >= 360);
    data.values[0][1] = -1.0;
    reset_audit(0, 0, 640, 400);
    CHECK(chart_validate(&data, CHART_PIE) == 2);
    CHECK(chart_draw(&data, CHART_PIE, 0, 0, 640, 400, &painter) == 2);
    CHECK(!audit.fills);
    data.values[0][0] = data.values[0][1] = data.values[0][2] = 0.0;
    CHECK(chart_validate(&data, CHART_PIE) == 1);
    data.values[0][0] = data.values[0][1] = 1e308;
    data.valid[0][2] = 0;
    bounded_draw(CHART_PIE, 0, 0, 640, 400); /* scaled total avoids overflow */
    setup(1, 1);
    bounded_draw(CHART_PIE, 0, 0, 220, 140);
}
static void test_number_helpers(void)
{
    char text[24], tiny[2];
    chart_number(-1.5, text, sizeof(text)); CHECK(!strcmp(text, "-1.5"));
    chart_number(12345678.0, text, sizeof(text)); CHECK(strchr(text, 'e') != 0);
    chart_number(-2.0, tiny, sizeof(tiny)); CHECK(tiny[1] == 0);
}

static void test_numeric_x_label_extents(void)
{
    static const int bounds[3][4] = {
        {0, 0, 640, 400}, {100, 200, 220, 140}, {32547, 32627, 220, 140}
    };
    static const double extremes[3][2] = {
        {0.0, 2400.0}, {-9.876e307, 9.876e307}, {-987654.0, 999999.0}
    };
    unsigned short family, position, sample, kind;
    for (family = 0; family < 2; ++family) {
        kind = family ? CHART_SCATTER : CHART_BAR;
        for (sample = 0; sample < 3; ++sample) for (position = 0; position < 3; ++position) {
            setup(2, family ? 2 : 1);
            data.values[0][0] = extremes[sample][0];
            data.values[0][1] = extremes[sample][1];
            reset_audit(bounds[position][0], bounds[position][1],
                        bounds[position][2], bounds[position][3]);
            audit.audit_numeric_x = 1;
            CHECK(chart_validate(&data, kind) == 0);
            CHECK(chart_draw(&data, kind, bounds[position][0], bounds[position][1],
                             bounds[position][2], bounds[position][3], &painter) == 0);
            CHECK(audit.numeric_labels == 5 && !audit.text_extent_outside);
            CHECK(!audit.outside && !audit.inverted);
            if (!sample) CHECK(audit.saw_2400);
            else CHECK(audit.negative_label && audit.longest_label >= 7);
            if (sample == 1) CHECK(audit.scientific_label);
        }
    }
}
int main(void)
{
    test_families_and_bounds();
    test_line_and_area_gaps();
    test_bar_orientation();
    test_stacked_extents();
    test_scatter_pairs();
    test_pie_semantics();
    test_number_helpers();
    test_numeric_x_label_extents();
    printf("chart families/GeoCalc ports: %u checks; %u failures\n", checks, failures);
    return failures ? EXIT_FAILURE : EXIT_SUCCESS;
}
