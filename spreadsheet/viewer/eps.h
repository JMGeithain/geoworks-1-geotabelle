#ifndef GEOS1_VIEWER_EPS_H
#define GEOS1_VIEWER_EPS_H
#include "../chart/chart.h"

/* Borland BGI EPS body decoder, not an arbitrary PostScript interpreter.
 * Source geometry uses 1/20 PostScript point units, stored as signed shorts.
 * Caller owns the document and scratch block; the core allocates nothing.
 */
#define EPS_MAX_COMMANDS 256
#define EPS_MAX_POINTS 2048
#define EPS_MAX_TEXT 4096
#define EPS_PATH_MAX 512
#define EPS_STRING_MAX 255
#define EPS_STACK_MAX 32
#define EPS_OK 0
#define EPS_IO_ERROR 1
#define EPS_BAD_FILE 2
#define EPS_UNSUPPORTED 3
#define EPS_LIMIT 4
#define EPS_BAD_ARGUMENT 5
#define EPS_WARN_ARC_TESSELLATION 1
#define EPS_WARN_FONT_METRICS 2
#define EPS_WARN_GRAY_PALETTE 4
#define EPS_WARN_LINE_WIDTH 8
#define EPS_WARN_TEXT_CLIP 16
#define EPS_WARN_FONT_SUBSTITUTION 32
#define EPS_COMMAND_PATH 1
#define EPS_COMMAND_TEXT 2
#define EPS_FLAG_FILL 1
#define EPS_FLAG_STROKE 2

typedef int (*EpsRead)(void *, unsigned char *, unsigned short);
typedef struct EpsPoint {
    short x, y;
    unsigned char move, reserved;
} EpsPoint;
typedef struct EpsCommand {
    unsigned char kind, color, fill_color, flags;
    unsigned short first, count, text;
    short clip[4];
    unsigned short width, font, size, attributes;
    unsigned char just_x, just_y;
} EpsCommand;
typedef struct EpsDocument {
    short bounds[4];
    unsigned short commands, points, text_used;
    EpsCommand command[EPS_MAX_COMMANDS];
    EpsPoint point[EPS_MAX_POINTS];
    char text[EPS_MAX_TEXT];
} EpsDocument;
typedef struct EpsReport {
    int status;
    unsigned long position, line;
    unsigned short operators, paths, labels, arcs, warnings;
    char operator_name[24];
} EpsReport;
typedef struct EpsPainter {
    const ChartPainter *base;
    /* Optional style adapter: size is the scaled screen point/pixel size.
     * Called before base->text. This custom callback receives BGI font IDs.
     * If NULL, base->font receives mapped native GEOS IDs (1000 Roman,
     * 1200 Sans, 1a00 Mono) and portable bold1/italic2/underline4 style bits.
     * Optional measure returns screen width using the selected style.
     */
    void (*font)(void *, unsigned short font, unsigned short size,
                 unsigned short attributes);
    int (*measure)(void *, const char *);
} EpsPainter;
typedef struct EpsWork {
    double stack[EPS_STACK_MAX];
    unsigned char types[EPS_STACK_MAX];
    unsigned short depth, path_count, string_length;
    EpsPoint path[EPS_PATH_MAX];
    char token[EPS_STRING_MAX + 1], string[EPS_STRING_MAX + 1];
    int screen_x[EPS_PATH_MAX], screen_y[EPS_PATH_MAX];
    int intersections[EPS_PATH_MAX];
    double current_x, current_y, translate_x, translate_y;
    short clip[4];
    unsigned short color, fill_color, fill, width, font, size, attributes;
    unsigned short text_color, mono, resolution, orientation;
    unsigned char pending, have_pending, saw_showpage;
} EpsWork;

void eps_init(EpsDocument *document);
/* Exact-read callback: 0 means all requested bytes read, nonzero means EOF or
 * error. Load into temporary storage and commit only after EPS_OK.
 */
int eps_load(EpsRead read_fn, void *stream, EpsDocument *document,
             EpsReport *report, EpsWork *work);
int eps_draw(const EpsDocument *document, int left, int top,
             int width, int height, const EpsPainter *painter,
             EpsReport *report, EpsWork *work);
const char *eps_status_text(int status);
unsigned short eps_geos_font(unsigned short bgi_font, unsigned short *style);
#endif
