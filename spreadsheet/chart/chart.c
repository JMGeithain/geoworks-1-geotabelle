/* SPDX-License-Identifier: Apache-2.0
 * Copyright (c) GeoWorks 1992 -- All Rights Reserved.
 * Copyright (c) 2026 GeoSheet contributors -- portable translations/adapters.
 * GeoCalc source revision caa9b436a7e870ca405c68c0a1ac1091f929f2a1:
 * Series/seriesColumn.asm::ColumnGetPosition and BarGetPosition -> group_edges
 * Series/seriesScatter.asm::ScatterGetPointPosition -> paired XY convention
 * Series/seriesArea.asm::AreaSetPrevPoint -> filled segment to zero position
 * Series/seriesPie.asm::PieRealize/getAngle and NormalizeAngle -> pie_angles
 * and normalize_angle. Originals and license: ../upstream/geocalc/.
 * Original GrObj/Float calls are replaced by bounded C and 1.x painter calls.
 */
#include "chart.h"
#include <float.h>

static const unsigned short series_colors[CHART_MAX_SERIES] = {9, 12, 2};

static void append_char(char *text, unsigned short capacity,
                         unsigned short *length, char value)
{
    if (*length + 1 < capacity) {
        text[*length] = value;
        ++*length;
        text[*length] = 0;
    }
}

static void append_unsigned(char *text, unsigned short capacity,
                            unsigned short *length, unsigned long value)
{
    char digits[12];
    unsigned short n;
    n = 0;
    do {
        digits[n++] = (char)('0' + value % 10);
        value /= 10;
    } while (value != 0 && n < sizeof(digits));
    while (n != 0)
        append_char(text, capacity, length, digits[--n]);
}

void chart_number(double value, char *text, unsigned short capacity)
{
    unsigned short length, decimals, n;
    unsigned long integer, fraction;
    int exponent;
    double scaled;
    if (capacity == 0) return;
    text[0] = 0;
    length = 0;
    if (value != value || value > DBL_MAX || value < -DBL_MAX) {
        append_char(text, capacity, &length, '?');
        return;
    }
    if (value < 0) {
        append_char(text, capacity, &length, '-');
        value = -value;
    }
    exponent = 0;
    scaled = value;
    if (value != 0 && (value >= 1000000.0 || value < 0.001)) {
        while (scaled >= 10.0) { scaled /= 10.0; ++exponent; }
        while (scaled < 1.0) { scaled *= 10.0; --exponent; }
    }
    decimals = scaled < 10.0 ? 2 : (scaled < 100.0 ? 1 : 0);
    if (decimals == 2) scaled += 0.005;
    else if (decimals == 1) scaled += 0.05;
    else scaled += 0.5;
    integer = (unsigned long)scaled;
    append_unsigned(text, capacity, &length, integer);
    if (decimals != 0) {
        fraction = (unsigned long)((scaled - (double)integer) *
                                  (decimals == 2 ? 100.0 : 10.0));
        if (fraction != 0) {
            /* GeoTabelle: German decimal comma on chart axes and labels. */
            append_char(text, capacity, &length, ',');
            if (decimals == 2) {
                append_char(text, capacity, &length, (char)('0' + fraction / 10));
                n = (unsigned short)(fraction % 10);
                if (n != 0)
                    append_char(text, capacity, &length, (char)('0' + n));
            } else append_char(text, capacity, &length, (char)('0' + fraction));
        }
    }
    if (exponent != 0) {
        append_char(text, capacity, &length, 'e');
        if (exponent < 0) {
            append_char(text, capacity, &length, '-');
            exponent = -exponent;
        } else append_char(text, capacity, &length, '+');
        append_unsigned(text, capacity, &length, (unsigned long)exponent);
    }
}

static int usable(const ChartData *data, unsigned short series, unsigned short point)
{
    double value;
    value = data->values[series][point];
    return data->valid[series][point] && value == value &&
           value <= DBL_MAX && value >= -DBL_MAX;
}

static int analyze(const ChartData *data, unsigned short kind,
                   double *low, double *high, double *xlow, double *xhigh)
{
    unsigned short s, i, found, first;
    double value, positive, negative, xvalue;
    if (!data || !data->series || data->series > CHART_MAX_SERIES ||
        !data->count || data->count > CHART_MAX_POINTS || kind > CHART_LAST)
        return 2;
    *low = *high = *xlow = *xhigh = 0.0;
    found = 0;
    if (kind == CHART_PIE) {
        for (i = 0; i < data->count; ++i) {
            if (!usable(data, 0, i)) continue;
            value = data->values[0][i];
            if (value < 0.0) return 2;
            if (value > 0.0) found = 1;
        }
        return found ? 0 : 1;
    }
    if (kind == CHART_STACKED_COLUMN) {
        for (i = 0; i < data->count; ++i) {
            positive = negative = 0.0;
            for (s = 0; s < data->series; ++s) {
                if (!usable(data, s, i)) continue;
                value = data->values[s][i]; found = 1;
                if (value >= 0.0) {
                    if (positive > DBL_MAX - value) return 2;
                    positive += value;
                } else {
                    if (negative < -DBL_MAX - value) return 2;
                    negative += value;
                }
            }
            if (positive > *high) *high = positive;
            if (negative < *low) *low = negative;
        }
    } else if (kind == CHART_SCATTER) {
        first = data->series > 1 ? 1 : 0;
        for (s = first; s < data->series; ++s) {
            for (i = 0; i < data->count; ++i) {
                if (!usable(data, s, i) || (first && !usable(data, 0, i))) continue;
                value = data->values[s][i];
                xvalue = first ? data->values[0][i] : (double)i + 1.0;
                if (value < *low) *low = value;
                if (value > *high) *high = value;
                if (xvalue < *xlow) *xlow = xvalue;
                if (xvalue > *xhigh) *xhigh = xvalue;
                found = 1;
            }
        }
    } else {
        for (s = 0; s < data->series; ++s) {
            for (i = 0; i < data->count; ++i) {
                if (!usable(data, s, i)) continue;
                value = data->values[s][i];
                if (value < *low) *low = value;
                if (value > *high) *high = value;
                found = 1;
            }
        }
    }
    if (!found) return 1;
    if (*low == *high) *high = *low + 1.0;
    if (*xlow == *xhigh) *xhigh = *xlow + 1.0;
    return 0;
}

int chart_validate(const ChartData *data, unsigned short kind)
{
    double low, high, xlow, xhigh;
    return analyze(data, kind, &low, &high, &xlow, &xhigh);
}

static double fraction(double value, double low, double high)
{
    double result, scale;
    if (low < 0.0 && high > 0.0) {
        scale = high > -low ? high : -low;
        result = ((value / scale) - (low / scale)) /
                 ((high / scale) - (low / scale));
    } else result = (value - low) / (high - low);
    if (result < 0.0) result = 0.0;
    if (result > 1.0) result = 1.0;
    return result;
}

static int value_y(double value, double low, double high, int y, int h)
{
    return y + h - (int)(fraction(value, low, high) * h + 0.5);
}

static int value_x(double value, double low, double high, int x, int w)
{
    return x + (int)(fraction(value, low, high) * w + 0.5);
}

static int category_position(unsigned short point, unsigned short count, int start, int extent)
{
    return start + (int)(((2L * point + 1L) * extent) / (2L * count));
}

static int clamp(int value, int minimum, int maximum)
{
    if (value < minimum) return minimum;
    if (value > maximum) return maximum;
    return value;
}

/* Numeric tick labels use the native adapter's nine-point chart font.
 * Seven pixels per character conservatively bounds its glyph widths. The
 * caller's 24-byte label buffer and minimum 220-pixel chart width ensure
 * that even its longest label fits between these two outer margins.
 */
static int numeric_x_anchor(int tick, int left, int width, const char *label)
{
    unsigned short length;
    int label_width;
    for (length = 0; length < 23 && label[length]; ++length) {}
    label_width = (int)length * 7;
    return clamp(tick - label_width / 2, left + 2,
                 left + width - 4 - label_width);
}

/* Translated ColumnGetPosition/BarGetPosition: start with the category's
 * center, offset half the group, then series*width (no offset when stacked).
 * The original bar routine reverses the vertical series order. */
static void group_edges(int center, int series_width, unsigned short series,
                        unsigned short count, int horizontal, int stacked,
                        int *first, int *last)
{
    int total;
    total = series_width * (stacked ? 1 : count);
    if (horizontal) {
        *last = center + total / 2 - (stacked ? 0 : series * series_width);
        *first = *last - series_width + 1;
    } else {
        *first = center - total / 2 + (stacked ? 0 : series * series_width);
        *last = *first + series_width - 1;
    }
}

static void rectangle(const ChartPainter *p, int x0, int y0, int x1, int y1,
                       int x, int y, int w, int h, unsigned short color)
{
    int swap;
    if (x0 > x1) { swap = x0; x0 = x1; x1 = swap; }
    if (y0 > y1) { swap = y0; y0 = y1; y1 = swap; }
    x0 = clamp(x0, x, x + w); x1 = clamp(x1, x, x + w);
    y0 = clamp(y0, y, y + h); y1 = clamp(y1, y, y + h);
    p->fill(p->context, x0, y0, x1, y1, color);
}

static void short_text(const char *source, char *destination, unsigned short maximum)
{
    unsigned short i;
    for (i = 0; i < maximum && source[i]; ++i) destination[i] = source[i];
    destination[i] = 0;
}

static void legend(const ChartData *data, unsigned short first, int left, int top,
                    int width, int height, const ChartPainter *p)
{
    unsigned short s, count, limit;
    int x, space;
    char name[CHART_LABEL_MAX + 1];
    count = (unsigned short)(data->series - first);
    space = (width - 60) / count;
    limit = (unsigned short)((space - 12) / 6);
    if (limit > CHART_LABEL_MAX) limit = CHART_LABEL_MAX;
    for (s = first; s < data->series; ++s) {
        x = left + 54 + (s - first) * space;
        p->fill(p->context, x, top + height - 13, x + 7,
                top + height - 6, series_colors[s]);
        short_text(data->names[s], name, limit);
        p->text(p->context, x + 11, top + height - 14, name, 0);
    }
}

/* Source adaptation of AreaSetPrevPoint's value/category/zero-point closure.
 * Scan vertical spans of the linear segment to its zero baseline instead of
 * allocating a later GrObj polygon. Missing samples never call this helper. */
static void area_segment(const ChartPainter *p, int x0, int y0, int x1, int y1,
                          int zero, unsigned short color)
{
    int xx, yy, low, high;
    if (x1 < x0) return;
    for (xx = x0; xx <= x1; ++xx) {
        yy = x1 == x0 ? y0 : y0 + (int)(((long)(y1 - y0) * (xx - x0)) / (x1 - x0));
        low = yy < zero ? yy : zero;
        high = yy > zero ? yy : zero;
        p->fill(p->context, xx, low, xx, high, color);
    }
}

/* Direct C translation of GeoCalc seriesPie.asm::NormalizeAngle. */
static int normalize_angle(int angle)
{
    while (angle < 0) angle += 360;
    while (angle >= 360) angle -= 360;
    return angle;
}

/* PieRealize/getAngle uses cumulative previous/current fractions times 360.
 * Scale input values before summing to avoid overflow with very large values. */
static void pie_angles(const ChartData *data, int *ends, double *percentages)
{
    unsigned short i;
    double maximum, total, accumulated;
    maximum = total = accumulated = 0.0;
    for (i = 0; i < data->count; ++i)
        if (usable(data, 0, i) && data->values[0][i] > maximum)
            maximum = data->values[0][i];
    for (i = 0; i < data->count; ++i)
        if (usable(data, 0, i)) total += data->values[0][i] / maximum;
    for (i = 0; i < data->count; ++i) {
        percentages[i] = usable(data, 0, i) ?
                         (data->values[0][i] / maximum) * 100.0 / total : 0.0;
        if (usable(data, 0, i)) accumulated += data->values[0][i] / maximum;
        ends[i] = clamp((int)(accumulated * 360.0 / total + 0.5), 0, 360);
    }
    ends[data->count - 1] = 360;
}

/* Scan-fill a simple circular sector polygon. A horizontal line intersects
 * the arc at most twice and its two radial edges at most twice. */
static void pie_polygon(const ChartPainter *p, const int *px, const int *py,
                         int count, unsigned short color)
{
    int min_y, max_y, yy, i, j, used, a, b, crossings[4], swap;
    min_y = max_y = py[0];
    for (i = 1; i < count; ++i) {
        if (py[i] < min_y) min_y = py[i];
        if (py[i] > max_y) max_y = py[i];
    }
    for (yy = min_y; yy < max_y; ++yy) {
        used = 0;
        for (i = 0; i < count; ++i) {
            j = i + 1 == count ? 0 : i + 1;
            if (!((py[i] <= yy && py[j] > yy) || (py[j] <= yy && py[i] > yy)))
                continue;
            if (used < 4) crossings[used++] = px[i] +
                (int)(((long)(yy - py[i]) * (px[j] - px[i])) / (py[j] - py[i]));
        }
        for (a = 0; a < used; ++a) for (b = a + 1; b < used; ++b) {
            if (crossings[b] < crossings[a]) {
                swap = crossings[a]; crossings[a] = crossings[b]; crossings[b] = swap;
            }
        }
        for (a = 0; a + 1 < used; a += 2)
            p->fill(p->context, crossings[a], yy, crossings[a + 1], yy, color);
    }
}

static void draw_pie(const ChartData *data, int left, int top, int width,
                      int height, const ChartPainter *p)
{
    static const unsigned short colors[14] = {9,12,2,14,5,11,6,4,10,3,13,1,8,0};
    int circle_x[361], circle_y[361], px[363], py[363];
    int ends[CHART_MAX_POINTS], radius, cx, cy, a, start, end, n, label_x, label_y;
    unsigned short i, stride, rows;
    double vx, vy, next_x, percentages[CHART_MAX_POINTS];
    char name[CHART_LABEL_MAX + 1];
    radius = (width - 120) / 2;
    if (radius > (height - 52) / 2) radius = (height - 52) / 2;
    cx = left + 8 + (width - 112) / 2;
    cy = top + 26 + (height - 52) / 2;
    vx = 0.0; vy = -1.0;
    /* One-degree rotation recurrence: no FPU or libm sine/cosine calls. */
    for (a = 0; a < 360; ++a) {
        circle_x[a] = cx + (int)(vx * radius + (vx < 0.0 ? -0.5 : 0.5));
        circle_y[a] = cy + (int)(vy * radius + (vy < 0.0 ? -0.5 : 0.5));
        next_x = vx * 0.99984769515639124 - vy * 0.01745240643728351;
        vy = vx * 0.01745240643728351 + vy * 0.99984769515639124;
        vx = next_x;
    }
    circle_x[360] = circle_x[0]; circle_y[360] = circle_y[0];
    pie_angles(data, ends, percentages);
    start = 0;
    for (i = 0; i < data->count; ++i) {
        end = ends[i];
        if (end > start && usable(data, 0, i) && data->values[0][i] > 0.0) {
            px[0] = cx; py[0] = cy; n = 1;
            for (a = start; a <= end; ++a) {
                px[n] = circle_x[a]; py[n++] = circle_y[a];
            }
            pie_polygon(p, px, py, n, colors[i % 14]);
            p->line(p->context, cx, cy, circle_x[start], circle_y[start], 0);
            p->line(p->context, cx, cy, circle_x[end], circle_y[end], 0);
            /* Calling the ported normalization also keeps the midpoint in
             * the original routine's [0,360) convention. */
            a = normalize_angle((start + end) / 2);
            if (end - start > 22) {
                unsigned short length;
                label_x = cx + (circle_x[a] - cx) / 2 - 12;
                label_y = cy + (circle_y[a] - cy) / 2 - 4;
                chart_number(percentages[i], name, sizeof(name));
                length = 0;
                while (name[length]) ++length;
                append_char(name, sizeof(name), &length, '%');
                p->text(p->context, label_x, label_y, name, 0);
            }
        }
        start = end;
    }
    for (a = 0; a < 360; ++a)
        p->line(p->context, circle_x[a], circle_y[a], circle_x[a + 1], circle_y[a + 1], 0);
    p->text(p->context, left + width - 102, top + 26, data->names[0], 0);
    rows = (unsigned short)((height - 48) / 13);
    stride = (unsigned short)((data->count + rows - 1) / rows);
    if (!stride) stride = 1;
    for (i = 0; i < data->count; i = (unsigned short)(i + stride)) {
        label_x = left + width - 102;
        label_y = top + 43 + (i / stride) * 13;
        p->fill(p->context, label_x, label_y, label_x + 7, label_y + 7, colors[i % 14]);
        short_text(data->labels[i], name, 14);
        p->text(p->context, label_x + 11, label_y - 1, name, 0);
    }
}

int chart_draw(const ChartData *data, unsigned short kind,
               int left, int top, int width, int height,
               const ChartPainter *p)
{
    unsigned short s, i, stride, first;
    int x, y, w, h, zero, px, py, previous_x, previous_y, previous_valid;
    int slot, bar, edge0, edge1, end0, end1, status;
    double low, high, xlow, xhigh, value, tick, positive, negative, base;
    char label[24];
    if (!p || !p->line || !p->fill || !p->text || width < 220 || height < 140 ||
        width > 30000 || height > 30000 || left < 0 || top < 0 ||
        left > 32767 - width || top > 32767 - height)
        return 2;
    status = analyze(data, kind, &low, &high, &xlow, &xhigh);
    if (status) return status;
    p->fill(p->context, left, top, left + width - 1, top + height - 1, 15);
    if (p->font) p->font(p->context, 0, 12, 1);
    p->text(p->context, left + 10, top + 4, data->title, 0);
    if (p->font) p->font(p->context, 0, 9, 0);
    if (kind == CHART_PIE) {
        draw_pie(data, left, top, width, height, p);
        return 0;
    }
    x = left + (kind == CHART_BAR ? 64 : 54);
    y = top + 28; w = left + width - 12 - x; h = height - 78;
    zero = kind == CHART_BAR ? value_x(0.0, low, high, x, w) : value_y(0.0, low, high, y, h);
    for (i = 0; i <= 4; ++i) {
        tick = low * ((4.0 - i) / 4.0) + high * (i / 4.0);
        chart_number(tick, label, sizeof(label));
        if (kind == CHART_BAR) {
            px = value_x(tick, low, high, x, w);
            p->line(p->context, px, y, px, y + h, 7);
            p->text(p->context, numeric_x_anchor(px, left, width, label),
                    y + h + 7, label, 0);
        } else {
            py = value_y(tick, low, high, y, h);
            p->line(p->context, x, py, x + w, py, 7);
            p->text(p->context, left + 2, py - 5, label, 0);
        }
    }
    p->line(p->context, x, y, x, y + h, 0);
    p->line(p->context, x, y + h, x + w, y + h, 0);
    if (kind == CHART_BAR) p->line(p->context, zero, y, zero, y + h, 0);
    else p->line(p->context, x, zero, x + w, zero, 0);
    if (kind == CHART_SCATTER) {
        for (i = 0; i <= 4; ++i) {
            tick = xlow * ((4.0 - i) / 4.0) + xhigh * (i / 4.0);
            px = value_x(tick, xlow, xhigh, x, w);
            p->line(p->context, px, y, px, y + h, 7);
            chart_number(tick, label, sizeof(label));
            p->text(p->context, numeric_x_anchor(px, left, width, label),
                    y + h + 7, label, 0);
        }
    }
    slot = (kind == CHART_BAR ? h : w) / data->count;
    if (slot < 1) slot = 1;
    bar = (slot - 4) / (kind == CHART_STACKED_COLUMN ? 1 : data->series);
    if (bar < 1) bar = 1;
    first = kind == CHART_SCATTER && data->series > 1 ? 1 : 0;
    if (kind == CHART_STACKED_COLUMN) {
        for (i = 0; i < data->count; ++i) {
            positive = negative = 0.0;
            px = category_position(i, data->count, x, w);
            group_edges(px, bar, 0, 1, 0, 1, &edge0, &edge1);
            for (s = 0; s < data->series; ++s) {
                if (!usable(data, s, i)) continue;
                value = data->values[s][i];
                if (value >= 0.0) { base = positive; positive += value; value = positive; }
                else { base = negative; negative += value; value = negative; }
                end0 = value_y(base, low, high, y, h);
                end1 = value_y(value, low, high, y, h);
                rectangle(p, edge0, end0, edge1, end1, x, y, w, h, series_colors[s]);
            }
        }
    } else for (s = first; s < data->series; ++s) {
        previous_valid = 0; previous_x = previous_y = 0;
        for (i = 0; i < data->count; ++i) {
            if (!usable(data, s, i) ||
                (kind == CHART_SCATTER && first && !usable(data, 0, i))) {
                previous_valid = 0; continue;
            }
            value = data->values[s][i];
            px = category_position(i, data->count, x, w);
            py = value_y(value, low, high, y, h);
            if (kind == CHART_COLUMN) {
                group_edges(px, bar, s, data->series, 0, 0, &edge0, &edge1);
                rectangle(p, edge0, py, edge1, zero, x, y, w, h, series_colors[s]);
            } else if (kind == CHART_BAR) {
                py = category_position(i, data->count, y, h);
                px = value_x(value, low, high, x, w);
                group_edges(py, bar, s, data->series, 1, 0, &edge0, &edge1);
                rectangle(p, zero, edge0, px, edge1, x, y, w, h, series_colors[s]);
            } else if (kind == CHART_SCATTER) {
                value = first ? data->values[0][i] : (double)i + 1.0;
                px = value_x(value, xlow, xhigh, x, w);
                rectangle(p, px - 2, py - 2, px + 2, py + 2, x, y, w, h, series_colors[s]);
            } else {
                if (kind == CHART_AREA) {
                    if (previous_valid)
                        area_segment(p, previous_x, previous_y, px, py, zero, series_colors[s]);
                    else area_segment(p, px, py, px, py, zero, series_colors[s]);
                }
                if (previous_valid)
                    p->line(p->context, previous_x, previous_y, px, py, series_colors[s]);
                rectangle(p, px - 1, py - 1, px + 1, py + 1, x, y, w, h, series_colors[s]);
                previous_x = px; previous_y = py; previous_valid = 1;
            }
        }
    }
    if (kind != CHART_SCATTER) {
        slot = (kind == CHART_BAR ? h / 16 : w / 44);
        if (slot < 1) slot = 1;
        stride = (unsigned short)((data->count + slot - 1) / slot);
        for (i = 0; i < data->count; i = (unsigned short)(i + stride)) {
            if (kind == CHART_BAR) {
                py = category_position(i, data->count, y, h);
                short_text(data->labels[i], label, 9);
                p->text(p->context, left + 2, py - 4, label, 0);
            } else {
                px = category_position(i, data->count, x, w);
                p->text(p->context, px - 12, y + h + 7, data->labels[i], 0);
            }
        }
    }
    legend(data, first, left, top, width, height, p);
    return 0;
}
