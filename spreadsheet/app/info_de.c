/* GeoTabelle: "Info ueber GeoTabelle", painted into the GenView of a real
 * GenSummons (built by native/objects/native_toolbar.py) like the info dialog
 * of BeispielApp and Zeichensatz Tabelle: every line centred with the pixel
 * widths of the Berkeley font, the JME logo is drawn by the native bridge
 * (InfoExposed) between the lines. C89; texts in the GEOS 1.x character set. */
#include "app.h"
#include "info_de.h"

#define FONT_BERKELEY 0x0202
#define COLOR_DIALOG 7
#define COLOR_TEXT 0

/* generated from BERKELEY.FNT (Zeichensatz Tabelle, tools/gen_berk.py):
 * pixel widths of the characters 20h..FFh */
static const unsigned char bw10[224] = {
    4,3,6,8,7,11,8,4,5,5,8,7,4,5,3,6,
    7,7,7,7,7,7,7,7,7,7,3,4,5,6,5,7,
    10,7,7,7,7,6,6,7,7,3,7,8,6,10,8,7,
    7,7,7,8,7,7,7,10,8,7,7,4,6,4,6,7,
    4,7,7,7,7,7,6,7,7,3,5,7,3,11,7,7,
    7,7,6,7,5,7,7,11,8,7,6,5,3,5,7,0,
    7,7,7,6,8,7,7,7,7,7,7,7,7,7,7,7,
    7,7,3,3,4,3,7,7,7,7,7,7,7,7,7,7,
    5,7,8,8,8,6,9,9,11,11,14,3,4,7,10,9,
    13,7,6,6,7,8,7,8,8,9,5,6,6,8,11,8,
    7,3,6,9,5,9,9,9,9,9,5,7,7,7,10,11,
    6,9,7,7,4,4,7,9,6,7,8,9,5,5,7,7,
    4,3,4,8,14,7,6,7,6,6,3,3,3,3,7,7,
    9,7,7,7,7,3,4,7,6,5,2,4,3,5,3,4};
static const unsigned char bw12[224] = {
    5,4,7,9,9,12,10,4,6,6,10,8,4,7,4,8,
    9,9,9,9,9,9,9,9,9,9,4,4,7,7,7,9,
    12,9,9,9,9,8,8,9,10,4,8,10,8,11,10,9,
    9,9,9,9,10,9,9,11,10,10,8,5,8,5,9,8,
    5,9,9,9,9,9,6,9,9,4,5,9,4,14,9,9,
    9,9,8,9,7,9,9,14,10,9,8,6,4,6,8,0,
    9,9,9,8,10,9,9,9,9,9,9,9,9,9,9,9,
    9,9,4,4,4,4,9,9,9,9,9,9,9,9,9,9,
    6,8,9,9,9,8,11,9,13,12,14,4,5,9,12,9,
    14,8,7,7,10,10,9,10,11,11,6,8,8,11,14,9,
    8,4,8,11,6,9,10,10,10,12,8,9,9,9,13,14,
    6,9,7,7,4,4,8,11,9,10,8,9,7,7,9,10,
    6,3,4,7,15,9,8,9,8,8,4,4,4,4,9,9,
    9,9,9,9,9,4,4,8,6,5,2,5,3,6,3,6};
static const unsigned char bw18[224] = {
    7,4,8,12,11,14,14,4,7,7,10,12,6,10,5,10,
    11,11,11,11,11,11,11,11,11,11,5,5,8,10,8,10,
    16,12,12,12,12,11,10,12,12,4,10,13,10,15,12,12,
    12,12,12,12,12,12,13,15,12,12,12,5,10,5,10,12,
    6,11,11,11,11,11,9,11,11,4,6,11,4,16,11,11,
    11,11,10,11,8,11,11,16,13,11,11,6,4,6,12,0,
    12,12,12,11,12,12,12,11,11,11,11,11,11,11,11,11,
    11,11,4,5,4,5,11,11,11,11,11,11,11,11,11,11,
    6,8,11,12,11,11,12,13,16,16,18,6,8,11,19,12,
    17,12,10,10,12,12,11,13,12,15,8,9,9,15,18,11,
    10,4,10,14,9,10,16,16,16,15,9,12,12,12,19,18,
    9,14,10,10,5,5,11,17,11,12,14,11,10,10,11,12,
    6,4,5,10,17,12,11,12,11,11,4,4,5,4,12,12,
    0,12,12,12,12,4,7,12,10,9,4,6,5,10,5,9};

typedef struct InfoLine { unsigned char points; int y; const char *text; } InfoLine;

/* The logo (72 x 72) sits at INFO_LOGO_Y, between the version and the
 * copyright lines. */
static const InfoLine lines[] = {
    {18, 8, "GeoTabelle"},
    {12, 34, "Version 1.2"},
    {12, 52, "Tabellenkalkulation f\237r GeoWorks 1.*"},
    {12, 158, "2026 \251 by M\232llerjaner"},
    {12, 176, "Johannes M\232ller, Syhra"},
    {12, 200, "MIT-Lizenz, GeoCalc-Teile Apache-Lizenz 2.0"},
    {12, 218, "Deutsche Fassung von GeoSheet 0.2"},
    {10, 242, "Build: 20261208-INFO1"},
    {0, 0, 0}
};

static int text_width(const char *text, const unsigned char *table)
{
    int width = 0;
    unsigned char c;
    while ((c = (unsigned char)*text++) != 0)
        if (c >= 0x20) width += table[c - 0x20];
    return width;
}

void app_paint_info(const ChartPainter *p, unsigned short width, unsigned short height)
{
    const InfoLine *line;
    const unsigned char *table;
    int x;
    if (!p || !width || !height) return;
    p->fill(p->context, 0, 0, (int)width - 1, (int)height - 1, COLOR_DIALOG);
    for (line = lines; line->text; ++line) {
        table = line->points >= 18 ? bw18 : line->points >= 12 ? bw12 : bw10;
        if (p->font) p->font(p->context, FONT_BERKELEY, line->points, 0);
        x = ((int)width - text_width(line->text, table)) / 2;
        if (x < 0) x = 0;
        p->text(p->context, x, line->y, line->text, COLOR_TEXT);
    }
}
