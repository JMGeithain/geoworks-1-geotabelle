#include "app.h"
#include "app_edit.h"
#include "locale_de.h"
#include <string.h>

#define ROW_HEADER 36
#define FORMULA_HEIGHT 24
#define COLUMN_HEADER 20
#define CELL_WIDTH 80
#define CELL_HEIGHT 18
#define STATUS_HEIGHT 18

typedef char AppStateMustFitNativeBlock[(sizeof(AppState) < 60000UL) ? 1 : -1];

unsigned short app_state_bytes(void) { return (unsigned short)sizeof(AppState); }

void app_status(AppState *a, const char *s)
{
    unsigned short n;
    for (n = 0; n < sizeof(a->status) - 1 && s[n]; ++n) a->status[n] = s[n];
    a->status[n] = 0;
}
void app_redraw(AppState *a)
{ if (a->host.invalidate) a->host.invalidate(a->host.context); }
void app_changed(AppState *a)
{
    a->sheet.modified = 1;
    if (a->host.changed) a->host.changed(a->host.context);
}
static int row_height(const AppState *a)
{ return a->point_size + 8; }
static int column_width(const AppState *a, unsigned short col)
{
    unsigned short chars;
    if (a->layout.hidden[col / 8] & (1 << (col % 8))) return 0;
    chars = a->layout.widths[col];
    if (!chars) chars = a->layout.default_width;
    return (int)(((unsigned long)chars * 8 + 8) * a->point_size / 10);
}
static unsigned short visible_rows(const AppState *a)
{
    int n;
    n = ((int)a->height-FORMULA_HEIGHT-COLUMN_HEADER-STATUS_HEIGHT)/row_height(a);
    return (unsigned short)(n>0?n:1);
}
static unsigned short visible_cols(const AppState *a)
{
    unsigned short col, n;
    int width;
    width=0; n=0;
    for(col=a->left_col;col<SHEET_MAX_COLS;++col) {
        width+=column_width(a,col);
        if(width>(int)a->width-ROW_HEADER) break;
        ++n;
    }
    return n?n:1;
}
static void ensure_visible(AppState *a)
{
    unsigned short n;
    n = visible_rows(a);
    if (a->row < a->top_row) a->top_row = a->row;
    if (a->row >= a->top_row + n) a->top_row = (unsigned short)(a->row - n + 1);
    n = visible_cols(a);
    if (a->col < a->left_col) a->left_col = a->col;
    if (a->col >= a->left_col + n) a->left_col = (unsigned short)(a->col - n + 1);
}
SheetRange app_selection(const AppState *a)
{
    SheetRange r;
    r.row0 = a->row < a->anchor_row ? a->row : a->anchor_row;
    r.row1 = a->row > a->anchor_row ? a->row : a->anchor_row;
    r.col0 = a->col < a->anchor_col ? a->col : a->anchor_col;
    r.col1 = a->col > a->anchor_col ? a->col : a->anchor_col;
    return r;
}
void app_init(AppState *a, const AppHost *host)
{
    memset(a, 0, sizeof(*a));
    if (host) a->host = *host;
    sheet_init(&a->sheet); wq1_extras_init(&a->extras);
    wq1_layout_init(&a->layout); a->font_id=0x1000; a->point_size=10; a->borders=1; a->fit_graph=1;
    a->width = 640; a->height = 400;
    app_status(a, "Zelle anklicken und tippen. Eingabe \237bernimmt, Doppelklick bearbeitet. Men\237 Hilfe erkl\212rt alles.");
}
void app_resize(AppState *a, unsigned short width, unsigned short height)
{
    if (width >= 220 && width <= 2000) a->width = width;
    if (height >= 140 && height <= 2000) a->height = height;
    ensure_visible(a);
}
static void begin_edit(AppState *a, int existing)
{
    const SheetCell *c;
    a->editing = 1; a->chart_view = 0;
    a->edit_existing = (unsigned char)existing; a->edit_kind = SHEET_CELL_EMPTY;
    a->edit[0] = 0;
    c = sheet_get(&a->sheet, a->row, a->col);
    if (existing && c) {
        a->edit_kind = c->kind;
        /* Stored text is canonical; edit its German form when it fits. */
        if (de_display(c->text, c->kind, a->edit, sizeof(a->edit))) {
            strncpy(a->edit, c->text, SHEET_TEXT_MAX);
            a->edit[SHEET_TEXT_MAX] = 0;
        }
        if (c->kind == SHEET_CELL_NUMBER && !a->edit[0]) {
            sheet_format_number(c->number, SHEET_FMT_GENERAL, 2, a->edit, sizeof(a->edit));
            de_number(a->edit, sizeof(a->edit), SHEET_FMT_GENERAL);
        }
    }
    a->edit_length = (unsigned short)strlen(a->edit);
    a->edit_cursor = a->edit_length;
    app_status(a, existing ? "Bearbeiten: Pfeiltasten, Pos1 und Ende bewegen; Eingabe \237bernimmt; Esc bricht ab."
                           : "Eingabe: Eingabe- oder Pfeiltaste \237bernimmt; Esc bricht ab.");
}
int app_commit(AppState *a)
{
    int result, text;
    const SheetCell *existing;
    char input[SHEET_TEXT_MAX + 1];
    unsigned char format, decimals;
    if (!a->editing) return SHEET_OK;
    if (a->eps) { a->editing=0; return SHEET_UNSUPPORTED; }
    existing = sheet_get(&a->sheet, a->row, a->col);
    text = a->edit_existing && a->edit_kind == SHEET_CELL_TEXT;
    format = DE_NO_FORMAT; decimals = 0;
    if (text) { strncpy(input, a->edit, SHEET_TEXT_MAX); input[SHEET_TEXT_MAX] = 0; }
    else if (de_input(a->edit, input, sizeof(input), &format, &decimals)) {
        app_status(a, "Eingabe zu lang (h\232chstens 127 Zeichen).");
        app_redraw(a); return SHEET_TEXT_TOO_LONG;
    }
    if (a->edit_existing && existing && existing->kind == a->edit_kind &&
        !strcmp(existing->text, input) && format == DE_NO_FORMAT) {
        a->editing = 0;
        app_status(a, "Zelle unver\212ndert.");
        return SHEET_OK;
    }
    if (app_snapshot(a) != SHEET_OK) return SHEET_FULL;
    if (text) result = sheet_set_text(&a->sheet, a->row, a->col, input);
    else result = sheet_set(&a->sheet, a->row, a->col, input);
    if (result == SHEET_OK && format != DE_NO_FORMAT && sheet_get(&a->sheet, a->row, a->col))
        sheet_set_format(&a->sheet, a->row, a->col, format, decimals);
    if (result != SHEET_OK) {
        app_status(a, result == SHEET_FULL ? "Zellgrenze der Tabelle erreicht (256 Zellen). Zelle nicht ge\212ndert." :
                      result == SHEET_BAD_NUMBER ? "Zahl au\247erhalb des Bereichs. Zelle nicht ge\212ndert." :
                      "Eingabe konnte nicht gespeichert werden.");
        app_redraw(a); return result;
    }
    a->editing = 0; sheet_recalc(&a->sheet); app_changed(a);
    app_status(a, "Zelle \237bernommen.");
    return SHEET_OK;
}
void app_character(AppState *a, unsigned short character)
{
    if (a->eps || character < 32 || character > 255) return;
    if (!a->editing) begin_edit(a, 0);
    if (a->edit_cursor > a->edit_length) a->edit_cursor = a->edit_length;
    if (a->edit_length < SHEET_TEXT_MAX) {
        memmove(a->edit + a->edit_cursor + 1, a->edit + a->edit_cursor,
                (unsigned short)(a->edit_length - a->edit_cursor + 1));
        a->edit[a->edit_cursor++] = (char)character;
        ++a->edit_length;
    } else app_status(a, "Eingabegrenze erreicht (127 Zeichen).");
    app_redraw(a);
}
static void used_extent(AppState *a, unsigned short *row, unsigned short *col)
{
    unsigned short slot;
    const SheetCell *cell;
    *row = *col = 0;
    for (slot = 0; slot < SHEET_MAX_CELLS; ++slot) {
        cell = sheet_cell_at(&a->sheet, slot);
        if (!cell) continue;
        if (cell->row > *row) *row = cell->row;
        if (cell->col > *col) *col = cell->col;
    }
}

void app_key(AppState *a, unsigned short key, unsigned short extend)
{
    unsigned short delta;
    if (a->eps) return;
    if (key == APP_KEY_ESCAPE) {
        a->editing = 0; a->chart_view = 0; app_status(a, "Bereit."); app_redraw(a); return;
    }
    if (key == APP_KEY_EDIT) { begin_edit(a, 1); app_redraw(a); return; }
    if (a->edit_cursor > a->edit_length) a->edit_cursor = a->edit_length;
    if (key == APP_KEY_BACKSPACE) {
        if (!a->editing) begin_edit(a, 1);
        if (a->edit_cursor) {
            memmove(a->edit + a->edit_cursor - 1, a->edit + a->edit_cursor,
                    (unsigned short)(a->edit_length - a->edit_cursor + 1));
            --a->edit_cursor; --a->edit_length;
        }
        app_redraw(a); return;
    }
    if (key == APP_KEY_DELETE) {
        if (!a->editing) { app_command(a, 2); return; }
        if (a->edit_cursor < a->edit_length) {
            memmove(a->edit + a->edit_cursor, a->edit + a->edit_cursor + 1,
                    (unsigned short)(a->edit_length - a->edit_cursor));
            --a->edit_length;
        }
        app_redraw(a); return;
    }
    if (a->editing && a->edit_existing) {
        /* Edit mode: the caret moves inside the cell input. */
        if (key == APP_KEY_LEFT) { if (a->edit_cursor) --a->edit_cursor; app_redraw(a); return; }
        if (key == APP_KEY_RIGHT) { if (a->edit_cursor < a->edit_length) ++a->edit_cursor; app_redraw(a); return; }
        if (key == APP_KEY_HOME) { a->edit_cursor = 0; app_redraw(a); return; }
        if (key == APP_KEY_END) { a->edit_cursor = a->edit_length; app_redraw(a); return; }
    }
    if (app_commit(a) != SHEET_OK) return;
    a->chart_view = 0;
    switch (key) {
    case APP_KEY_LEFT: if (a->col) --a->col; break;
    case APP_KEY_RIGHT: case APP_KEY_TAB:
        if (a->col + 1 < SHEET_MAX_COLS) ++a->col;
        break;
    case APP_KEY_UP: if (a->row) --a->row; break;
    case APP_KEY_DOWN: case APP_KEY_ENTER:
        if (a->row + 1 < SHEET_MAX_ROWS) ++a->row;
        break;
    case APP_KEY_PAGE_UP:
        delta = visible_rows(a); a->row = a->row > delta ? (unsigned short)(a->row - delta) : 0; break;
    case APP_KEY_PAGE_DOWN:
        delta = visible_rows(a); a->row = a->row + delta < SHEET_MAX_ROWS ? (unsigned short)(a->row + delta) : SHEET_MAX_ROWS - 1; break;
    case APP_KEY_HOME: a->row = a->col = 0; break;
    case APP_KEY_END: used_extent(a, &a->row, &a->col); break;
    default: return;
    }
    if (!extend) { a->anchor_row = a->row; a->anchor_col = a->col; }
    ensure_visible(a); app_redraw(a);
}
void app_pointer(AppState *a, int x, int y, unsigned short action, unsigned short extend)
{
    unsigned short row, col;
    int edge, width;
    if (action == 2) { a->dragging = 0; return; }
    if (a->eps || a->chart_view || x < ROW_HEADER || y < FORMULA_HEIGHT + COLUMN_HEADER ||
        x >= a->width || y >= a->height - STATUS_HEIGHT) return;
    for(col=a->left_col,edge=ROW_HEADER;col<SHEET_MAX_COLS;++col) {
        width=column_width(a,col); if(!width) continue;
        if(x<edge+width) break;
        edge+=width;
    }
    row = (unsigned short)(a->top_row + (y-FORMULA_HEIGHT-COLUMN_HEADER)/row_height(a));
    if (col >= SHEET_MAX_COLS || row >= SHEET_MAX_ROWS || (action == 1 && !a->dragging)) return;
    if (action == 1 && row == a->row && col == a->col) return;
    if (app_commit(a) != SHEET_OK) return;
    a->row = row; a->col = col;
    if (action != 1 && !extend) { a->anchor_row = row; a->anchor_col = col; }
    if (action == 0) a->dragging = 1;
    if (action == 3) begin_edit(a, 1);
    app_redraw(a);
}
int app_graph(AppState *a, unsigned short kind)
{
    int result;
    SheetRange range;
    if (a->eps || kind > CHART_LAST) return 2;
    if (app_commit(a) != SHEET_OK) return 2;
    range = app_selection(a);
    /* Reopen the saved chart when there is no explicit multi-cell selection. */
    if (range.row0 == range.row1 && range.col0 == range.col1 && a->graph.enabled)
        range = a->graph.range;
    result = chart_from_sheet(&a->sheet, &range, &a->chart);
    if (result) {
        app_status(a, result == 1 ? "Im markierten Bereich stehen keine Zahlen." : "F\237r ein Diagramm bis zu 32 Zeilen und 1 bis 4 Spalten markieren.");
        app_redraw(a); return result;
    }
    result=chart_validate(&a->chart,kind);
    if(result) {
        app_status(a,kind==CHART_PIE ? "Kreisdiagramme brauchen in der ersten Zahlenreihe Werte ab 0." : "Die Auswahl enth\212lt keine passenden Daten f\237r diesen Diagrammtyp.");
        app_redraw(a); return result;
    }
    if (app_snapshot(a) != SHEET_OK) return 2;
    a->graph.range = range;
    a->graph.enabled = 1; a->graph.kind = (unsigned char)kind;
    a->chart_view = 1; app_changed(a); app_status(a, "Diagramm: Esc f\237hrt zur Tabelle zur\237ck."); app_redraw(a);
    return 0;
}
void app_grid(AppState *a) { if (!a->eps) a->chart_view = 0; app_redraw(a); }
static void clear_document(AppState *a)
{
    app_release_undo(a);
    if(a->host.release) {
        if(a->eps) a->host.release(a->host.context,a->eps);
        if(a->eps_work) a->host.release(a->host.context,a->eps_work);
    }
    a->eps=0; a->eps_work=0;
}
void app_new(AppState *a)
{
    clear_document(a);
    a->font_id=0x1000; a->point_size=10; a->borders=1;
    wq1_layout_init(&a->layout);
    sheet_init(&a->sheet); wq1_extras_init(&a->extras);
    a->row = a->col = a->anchor_row = a->anchor_col = a->top_row = a->left_col = 0;
    a->editing = a->dragging = a->chart_view = 0;
    a->edit_cursor = 0;
    memset(&a->graph, 0, sizeof(a->graph)); app_status(a, "Neue Tabelle."); app_redraw(a);
}

#include "paint_grid.inc"

typedef struct LoadWorkspace {
    Sheet sheet;
    Wq1Extras extras;
    SheetChartSettings chart;
    Wq1Layout layout;
} LoadWorkspace;
typedef struct PrefixStream {
    Wq1Read read;
    void *stream;
    unsigned char bytes[8];
    unsigned short position;
} PrefixStream;
static int prefix_read(void *context, unsigned char *bytes, unsigned short count)
{
    PrefixStream *p = (PrefixStream *)context;
    unsigned short n;
    n = 0;
    while (n < count && p->position < 8) bytes[n++] = p->bytes[p->position++];
    return n == count ? 0 : p->read(p->stream, bytes + n, (unsigned short)(count - n));
}
static int load_eps(AppState *a, PrefixStream *prefix)
{
    EpsDocument *document;
    EpsWork *work;
    EpsReport report;
    int result;
    document=(EpsDocument *)a->host.allocate(a->host.context,sizeof(*document));
    if(!document) return WQ1_LIMIT;
    work=(EpsWork *)a->host.allocate(a->host.context,sizeof(*work));
    if(!work) { a->host.release(a->host.context,document); return WQ1_LIMIT; }
    result=eps_load(prefix_read,prefix,document,&report,work);
    if(!result) {
        clear_document(a); sheet_init(&a->sheet); wq1_extras_init(&a->extras);
        a->eps=document; a->eps_work=work;
        a->editing=a->dragging=a->chart_view=0;
        app_status(a,"Quattro-EPS-Diagramm: nur lesen. Kopieren \237bertr\212gt die Grafik in GEOS-Programme.");
    } else {
        a->host.release(a->host.context,document); a->host.release(a->host.context,work);
        app_status(a,"EPS-Datei lie\247 sich nicht \232ffnen. Die bisherige Tabelle bleibt erhalten.");
    }
    app_redraw(a);
    return result ? WQ1_BAD_FILE : WQ1_OK;
}
int app_load_stream(AppState *a, Wq1Read read, void *stream)
{
    LoadWorkspace *temporary;
    PrefixStream prefix;
    Wq1Report report;
    int result;
    if (!a->host.allocate || !a->host.release) return WQ1_LIMIT;
    prefix.read = read; prefix.stream = stream; prefix.position = 0;
    if(read(stream,prefix.bytes,8)) return WQ1_IO_ERROR;
    if(!memcmp(prefix.bytes,"%!PS",4)) return load_eps(a,&prefix);
    temporary = (LoadWorkspace *)a->host.allocate(a->host.context, sizeof(*temporary));
    if (!temporary) return WQ1_LIMIT;
    memset(temporary, 0, sizeof(*temporary));
    if (!memcmp(prefix.bytes, "GSSHEET1", 8))
        result = native_sheet_load_ex(prefix_read, &prefix, &temporary->sheet, &temporary->extras, &temporary->chart, &temporary->layout);
    else result = wq1_load_ex(prefix_read, &prefix, &temporary->sheet, &temporary->extras, &temporary->layout, &report, &a->work);
    if (!result) {
        clear_document(a);
        memcpy(&a->layout,&temporary->layout,sizeof(a->layout));
        /* Watcom 2020 miscompiles assignment of structs above 32 KiB into an
         * oversized REP MOVSW. Explicit unsigned-size copies also avoid that
         * native-only corruption of the callbacks following the Sheet. */
        memcpy(&a->sheet, &temporary->sheet, sizeof(a->sheet));
        memcpy(&a->extras, &temporary->extras, sizeof(a->extras));
        memcpy(&a->graph, &temporary->chart, sizeof(a->graph));
        a->font_id=a->graph.font_id?a->graph.font_id:0x1000;
        a->point_size=a->graph.point_size?a->graph.point_size:10;
        a->borders=a->graph.point_size?a->graph.borders:1;
        /* Cached string results point into their owning cell arrays. Rebase
         * all caches by recalculating after the transactional struct copy. */
        sheet_recalc(&a->sheet);
        a->row = a->col = a->anchor_row = a->anchor_col = a->top_row = a->left_col = 0;
        a->editing = a->dragging = a->chart_view = 0; a->sheet.modified = 0;
        if (memcmp(prefix.bytes, "GSSHEET1", 8) && (report.external_formulas || report.ignored_records))
            app_status(a, "Tabelle importiert. Nicht unterst\237tzte Formeln behalten ihre Werte; Makros laufen nicht.");
        else app_status(a, "Tabelle ge\232ffnet.");
    } else app_status(a, "\205ffnen fehlgeschlagen. Es wurde nichts teilweise eingelesen.");
    a->host.release(a->host.context, temporary); app_redraw(a); return result;
}
static int discard_write(void *stream, const unsigned char *bytes, unsigned short count)
{
    (void)stream; (void)bytes; (void)count; return 0;
}
int app_prepare_save(AppState *a, unsigned short format)
{
    Wq1Report report;
    int result;
    if (a->eps) return WQ1_UNSUPPORTED;
    a->graph.font_id=a->font_id; a->graph.point_size=a->point_size; a->graph.borders=a->borders;
    if (app_commit(a) != SHEET_OK) return WQ1_LIMIT;
    if (format == APP_FORMAT_WQ1)
        result = wq1_save_ex(discard_write, 0, &a->sheet, &a->extras, &a->layout, &report, &a->work);
    else result = native_sheet_save_ex(discard_write, 0, &a->sheet, &a->extras, &a->graph, &a->layout);
    if (result) {
        app_status(a, "In diesem Format nicht speicherbar. Die vorhandene Datei bleibt unver\212ndert.");
        app_redraw(a);
    }
    return result;
}
int app_save_stream(AppState *a, Wq1Write write, void *stream, unsigned short format)
{
    int result;
    Wq1Report report;
    if (a->eps) return WQ1_UNSUPPORTED;
    a->graph.font_id=a->font_id; a->graph.point_size=a->point_size; a->graph.borders=a->borders;
    if (app_commit(a) != SHEET_OK) return WQ1_LIMIT;
    if (format == APP_FORMAT_WQ1)
        result = wq1_save_ex(write, stream, &a->sheet, &a->extras, &a->layout, &report, &a->work);
    else result = native_sheet_save_ex(write, stream, &a->sheet, &a->extras, &a->graph, &a->layout);
    if (!result) {
        if (format == APP_FORMAT_NATIVE) a->sheet.modified = 0;
        app_status(a, format == APP_FORMAT_WQ1 ? "WQ1 exportiert. Schriften und Diagramme bleiben nur in GSS-Dateien erhalten." : "Tabelle gesichert.");
    } else app_status(a, "Sichern fehlgeschlagen. Die Tabelle gilt nicht als gesichert.");
    app_redraw(a); return result;
}

unsigned short app_input_enabled(AppState *a) { return (unsigned short)(a && !a->eps); }
void app_dispose(AppState *a)
{
    clear_document(a);
    app_release_edit(a);
}
void app_set_font(AppState *a, unsigned short font, unsigned short points)
{
    SheetRange range;
    SheetAppearance style;
    const SheetCell *cell;
    unsigned short slot;
    if(a->eps) { app_status(a,"EPS-Diagramme behalten ihre eigenen Schriften."); return; }
    if(points && (points<4 || points>72)) return;
    if(app_commit(a)!=SHEET_OK || app_snapshot(a)!=SHEET_OK) return;
    range=app_selection(a);
    if(font) a->font_id=font;
    if(points) a->point_size=points;
    for(slot=0;slot<SHEET_MAX_CELLS;++slot) {
        cell=sheet_cell_at(&a->sheet,slot);
        if(!cell || cell->row<range.row0 || cell->row>range.row1 ||
           cell->col<range.col0 || cell->col>range.col1) continue;
        style=cell->appearance;
        if(font) style.font_id=font;
        if(points) style.point_size=(unsigned char)points;
        sheet_set_appearance(&a->sheet,cell->row,cell->col,&style);
    }
    ensure_visible(a); app_changed(a); app_redraw(a);
}
void app_set_column_width(AppState *a,unsigned short characters)
{
    SheetRange range;
    unsigned short col;
    if(a->eps || characters>255 || !characters || app_snapshot(a)!=SHEET_OK) return;
    range=app_selection(a);
    for(col=range.col0;col<=range.col1;++col) {
        a->layout.widths[col]=characters;
        a->layout.hidden[col/8]&=(unsigned char)~(1<<(col%8));
    }
    ensure_visible(a); app_changed(a); app_redraw(a);
}
int app_set_range(AppState *a,const char *text)
{
    const char *end;
    SheetRange range;
    if(a->eps || !text || !sheet_parse_address(text,&range.row0,&range.col0,&end)) return SHEET_BAD_ADDRESS;
    range.row1=range.row0; range.col1=range.col0;
    if(*end==':') {
        if(!sheet_parse_address(end+1,&range.row1,&range.col1,&end)) return SHEET_BAD_ADDRESS;
    }
    if(*end || range.row0>range.row1 || range.col0>range.col1) return SHEET_BAD_ADDRESS;
    if(app_commit(a)!=SHEET_OK) return SHEET_FULL;
    a->anchor_row=range.row0; a->anchor_col=range.col0;
    a->row=range.row1; a->col=range.col1; a->chart_view=0;
    ensure_visible(a); app_status(a,"Bereich ausgew\212hlt."); app_redraw(a); return SHEET_OK;
}
void app_set_borders(AppState *a,unsigned short enabled)
{
    if(a->eps || a->borders==(enabled!=0)) return;
    if(app_snapshot(a)!=SHEET_OK) return;
    a->borders=(unsigned char)(enabled!=0); app_changed(a); app_redraw(a);
}
unsigned short app_copy_width(AppState *a)
{
    SheetRange range;
    unsigned short col;
    unsigned long width;
    if(a->eps || a->chart_view) return a->width;
    range=app_selection(a); width=0;
    for(col=range.col0;col<=range.col1;++col) width+=(unsigned short)column_width(a,col);
    if(a->graph.page_width && width>(unsigned long)(a->graph.page_width-a->graph.margin_left-a->graph.margin_right))
        width=a->graph.page_width-a->graph.margin_left-a->graph.margin_right;
    if(width>30000UL) width=30000UL;
    return (unsigned short)(width?width:1);
}
unsigned short app_copy_height(AppState *a)
{
    SheetRange range;
    unsigned long height;
    if(a->eps || a->chart_view) return (unsigned short)(a->height-STATUS_HEIGHT);
    range=app_selection(a); height=((unsigned long)range.row1-range.row0+1)*row_height(a);
    if(a->graph.page_height && height>(unsigned long)(a->graph.page_height-a->graph.margin_top-a->graph.margin_bottom))
        height=a->graph.page_height-a->graph.margin_top-a->graph.margin_bottom;
    if(height>30000UL) height=30000UL;
    return (unsigned short)height;
}

void app_set_page(AppState *a,unsigned short width,unsigned short height,
                  unsigned short left,unsigned short top,unsigned short right,unsigned short bottom)
{
    if(a->eps || width>30000 || height>30000 ||
       (unsigned long)left+right>=width || (unsigned long)top+bottom>=height) return;
    if(app_snapshot(a)!=SHEET_OK) return;
    a->graph.page_width=width; a->graph.page_height=height;
    a->graph.margin_left=left; a->graph.margin_top=top;
    a->graph.margin_right=right; a->graph.margin_bottom=bottom;
    app_changed(a); app_status(a,"Seitengr\232\247e und R\212nder f\237r die Grafik-Zwischenablage gesetzt."); app_redraw(a);
}
