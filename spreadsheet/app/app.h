#ifndef GEOS1_SHEET_APP_H
#define GEOS1_SHEET_APP_H
#include "native_file.h"
#include "../chart/chart_sheet.h"
#include "../viewer/eps.h"

#define APP_KEY_LEFT 1
#define APP_KEY_RIGHT 2
#define APP_KEY_UP 3
#define APP_KEY_DOWN 4
#define APP_KEY_ENTER 5
#define APP_KEY_TAB 6
#define APP_KEY_ESCAPE 7
#define APP_KEY_BACKSPACE 8
#define APP_KEY_DELETE 9
#define APP_KEY_EDIT 10
#define APP_KEY_PAGE_UP 11
#define APP_KEY_PAGE_DOWN 12
#define APP_KEY_HOME 13
#define APP_KEY_END 14
#define APP_FORMAT_NATIVE 0
#define APP_FORMAT_WQ1 1

typedef struct AppHost {
    void *context;
    void (*invalidate)(void *context);
    void (*changed)(void *context);
    void *(*allocate)(void *context, unsigned short size);
    void (*release)(void *context, void *block);
} AppHost;

/* Allocate this in a separate locked far heap block, not the process DGroup
 * containing its thread stack. All pointers are far under the native large
 * memory model; callbacks use C calling conventions through native wrappers.
 */
typedef struct AppState {
    Sheet sheet;
    Wq1Extras extras;
    Wq1Work work;
    ChartData chart;
    SheetChartSettings graph;
    Wq1Layout layout;
    void *clipboard, *undo;
    EpsDocument *eps;
    EpsWork *eps_work;
    unsigned short font_id, point_size;
    unsigned char borders, fit_graph;
    AppHost host;
    unsigned short row, col, anchor_row, anchor_col, top_row, left_col;
    unsigned short width, height, edit_length;
    unsigned char editing, dragging, chart_view, edit_existing, edit_kind;
    char edit[SHEET_TEXT_MAX + 1];
    char status[128];
    /* GeoTabelle: insertion caret of the cell editor. */
    unsigned short edit_cursor;
} AppState;

unsigned short app_state_bytes(void);
void app_init(AppState *app, const AppHost *host);
void app_resize(AppState *app, unsigned short width, unsigned short height);
void app_paint(AppState *app, const ChartPainter *painter);
void app_pointer(AppState *app, int x, int y, unsigned short action,
                  unsigned short extend);
/* Pointer action: 0=down, 1=drag, 2=up, 3=double click. */
void app_character(AppState *app, unsigned short character);
void app_key(AppState *app, unsigned short key, unsigned short extend);
int app_commit(AppState *app);
int app_graph(AppState *app, unsigned short kind);
void app_grid(AppState *app);
void app_new(AppState *app);
/* Native document-controller callbacks supply already-open file streams.
 * Loading is transactional: old cells survive any parse/read/allocation error.
 * Saving returns an error to the native controller on any failed write.
 */
int app_load_stream(AppState *app, Wq1Read reader, void *stream);
/* Validate/encode to a discard sink before the native bridge truncates an
 * existing destination. A rejected formula must not destroy its old file. */
int app_prepare_save(AppState *app, unsigned short format);
int app_save_stream(AppState *app, Wq1Write writer, void *stream,
                     unsigned short format);

/* Native menu/toolbar commands. Editing commands are ignored for EPS views. */
int app_command(AppState *app, unsigned short command);
unsigned short app_input_enabled(AppState *app);
void app_set_font(AppState *app, unsigned short font_id, unsigned short points);
void app_set_column_width(AppState *app, unsigned short characters);
int app_set_range(AppState *app, const char *range);
void app_set_page(AppState *app, unsigned short width, unsigned short height,
                  unsigned short left,unsigned short top,unsigned short right,unsigned short bottom);
void app_set_borders(AppState *app, unsigned short enabled);
unsigned short app_copy_width(AppState *app);
unsigned short app_copy_height(AppState *app);
void app_paint_selection(AppState *app, const ChartPainter *painter);
unsigned short app_print_pages(AppState *app, unsigned short width, unsigned short height);
void app_print_page(AppState *app, const ChartPainter *painter, unsigned short width,
                    unsigned short height, unsigned short page);
void app_print_done(AppState *app, unsigned short pages);
/* Shared editor helpers; exposed for the separate heap clipboard module. */
SheetRange app_selection(const AppState *app);
void app_status(AppState *app, const char *text);
void app_redraw(AppState *app);
void app_changed(AppState *app);
int app_snapshot(AppState *app);
void app_release_edit(AppState *app);
void app_dispose(AppState *app);
#endif
