#include "app_edit.h"
#include <string.h>

typedef struct AppUndo {
    Sheet sheet;
    Wq1Extras extras;
    Wq1Layout layout;
    SheetChartSettings graph;
    unsigned short font_id, point_size;
    unsigned char borders, fit_graph;
} AppUndo;

/* One native heap block: header, occupied cells, raw-formula descriptors,
 * then their token bytes. The alignment member also aligns the first cell
 * on hosts where doubles or pointers need more than word alignment. No
 * cached text pointer in this snapshot is used by paste.
 */
typedef union ClipboardAlignment {
    double number;
    void *pointer;
} ClipboardAlignment;

typedef struct AppClipboard {
    SheetRange range;
    unsigned short count, raw_count, raw_used;
    ClipboardAlignment alignment;
} AppClipboard;

typedef char AppUndoMustFit[(sizeof(AppUndo) < 60000UL) ? 1 : -1];
typedef char AppClipboardMustFit[(sizeof(AppClipboard) +
    (unsigned long)SHEET_MAX_CELLS * sizeof(SheetCell) +
    (unsigned long)WQ1_RAW_MAX * sizeof(Wq1RawFormula) +
    WQ1_RAW_POOL <= 60000UL) ? 1 : -1];

static int contains(const SheetRange *range, unsigned short row, unsigned short col)
{
    return row >= range->row0 && row <= range->row1 &&
           col >= range->col0 && col <= range->col1;
}

static void release(AppState *app, void *block)
{
    if (block && app->host.release) app->host.release(app->host.context, block);
}

static void fill_snapshot(AppState *app, AppUndo *snapshot);

static AppUndo *new_snapshot(AppState *app)
{
    AppUndo *snapshot;
    if (!app->host.allocate || !app->host.release) return 0;
    snapshot = (AppUndo *)app->host.allocate(app->host.context,
                                             (unsigned short)sizeof(AppUndo));
    if (!snapshot) return 0;
    fill_snapshot(app, snapshot);
    return snapshot;
}

/* GeoTabelle 1.3: the previous Undo block is reused for the next snapshot.
 * Allocating a second sheet-sized block before releasing the first needed
 * about 90 KB of locked heap at once and could exhaust GeoWorks memory
 * (seen as "Speicher voll" when showing a chart after a WQ1 import). */
static void fill_snapshot(AppState *app, AppUndo *snapshot)
{
    memcpy(&snapshot->sheet, &app->sheet, sizeof(Sheet));
    memcpy(&snapshot->extras, &app->extras, sizeof(Wq1Extras));
    memcpy(&snapshot->layout, &app->layout, sizeof(Wq1Layout));
    snapshot->graph = app->graph;
    snapshot->font_id = app->font_id; snapshot->point_size = app->point_size;
    snapshot->borders = app->borders; snapshot->fit_graph = app->fit_graph;
}

int app_snapshot(AppState *app)
{
    AppUndo *snapshot;
    if (app->undo) { fill_snapshot(app, app->undo); return SHEET_OK; }
    snapshot = new_snapshot(app);
    if (!snapshot) {
        app_status(app, "Zu wenig Speicher f\237r R\237ckg\212ngig; nichts wurde ge\212ndert.");
        return SHEET_FULL;
    }
    release(app, app->undo); app->undo = snapshot;
    return SHEET_OK;
}

void app_release_undo(AppState *app)
{
    release(app, app->undo); app->undo = 0;
}

void app_release_edit(AppState *app)
{
    app_release_undo(app);
    release(app, app->clipboard); app->clipboard = 0;
}

/* A staged operation has the new document while app retains the old one.
 * Swapping the small chunks makes that same heap block the old-state Undo,
 * without placing a Sheet on the native stack or allocating a second Sheet.
 */
static void swap_bytes(void *left, void *right, unsigned short bytes)
{
    unsigned char temporary[128];
    unsigned char *a = (unsigned char *)left, *b = (unsigned char *)right;
    unsigned short count;
    while (bytes) {
        count = bytes > sizeof(temporary) ? sizeof(temporary) : bytes;
        memcpy(temporary, a, count); memcpy(a, b, count); memcpy(b, temporary, count);
        a += count; b += count; bytes = (unsigned short)(bytes - count);
    }
}

static void install(AppState *app, AppUndo *staged, const char *status)
{
    swap_bytes(&app->sheet, &staged->sheet, (unsigned short)sizeof(Sheet));
    swap_bytes(&app->extras, &staged->extras, (unsigned short)sizeof(Wq1Extras));
    swap_bytes(&app->layout, &staged->layout, (unsigned short)sizeof(Wq1Layout));
    swap_bytes(&app->graph, &staged->graph, (unsigned short)sizeof(SheetChartSettings));
    swap_bytes(&app->font_id, &staged->font_id, sizeof(unsigned short));
    swap_bytes(&app->point_size, &staged->point_size, sizeof(unsigned short));
    swap_bytes(&app->borders, &staged->borders, sizeof(unsigned char));
    swap_bytes(&app->fit_graph, &staged->fit_graph, sizeof(unsigned char));
    release(app, app->undo); app->undo = staged;
    app->editing = 0; app->chart_view = 0;
    sheet_recalc(&app->sheet); app_changed(app);
    app_status(app, status); app_redraw(app);
}

static const SheetCell *clipboard_cells(const AppClipboard *clipboard)
{
    return (const SheetCell *)((const unsigned char *)clipboard + sizeof(AppClipboard));
}

static const Wq1RawFormula *clipboard_raw(const AppClipboard *clipboard)
{
    return (const Wq1RawFormula *)(clipboard_cells(clipboard) + clipboard->count);
}

static const unsigned char *clipboard_bytes(const AppClipboard *clipboard)
{
    return (const unsigned char *)(clipboard_raw(clipboard) + clipboard->raw_count);
}

static const Wq1RawFormula *raw_at(const Wq1Extras *extras,
                                 unsigned short row, unsigned short col)
{
    unsigned short i;
    if (extras->count > WQ1_RAW_MAX || extras->used > WQ1_RAW_POOL) return 0;
    for (i = 0; i < extras->count; ++i)
        if (extras->raw[i].row == row && extras->raw[i].col == col)
            return &extras->raw[i];
    return 0;
}

static int copy_selection(AppState *app)
{
    AppClipboard *clipboard;
    SheetCell *cells, *out_cell;
    Wq1RawFormula *raws;
    unsigned char *bytes;
    SheetRange range = app_selection(app);
    const SheetCell *cell;
    const Wq1RawFormula *raw;
    unsigned short slot, count = 0, raw_count = 0, raw_used = 0, index = 0;
    unsigned long size;
    if (!app->host.allocate || !app->host.release) return SHEET_FULL;
    /* Validate before replacing the existing clipboard or allocating. Only
     * selected opaque formulas contribute raw tokens, not the workbook pool.
     */
    for (slot = 0; slot < SHEET_MAX_CELLS; ++slot) {
        cell = sheet_cell_at(&app->sheet, slot);
        if (!cell || !contains(&range, cell->row, cell->col)) continue;
        ++count;
        if (cell->kind != SHEET_CELL_EXTERNAL) continue;
        raw = raw_at(&app->extras, cell->row, cell->col);
        if (!raw || raw->length > app->extras.used ||
            raw->offset > app->extras.used - raw->length) return SHEET_UNSUPPORTED;
        if (raw_count == WQ1_RAW_MAX || raw->length > WQ1_RAW_POOL - raw_used)
            return SHEET_FULL;
        ++raw_count; raw_used = (unsigned short)(raw_used + raw->length);
    }
    size = sizeof(AppClipboard) + (unsigned long)count * sizeof(SheetCell) +
           (unsigned long)raw_count * sizeof(Wq1RawFormula) + raw_used;
    if (size > 60000UL) return SHEET_FULL;
    clipboard = (AppClipboard *)app->host.allocate(app->host.context, (unsigned short)size);
    if (!clipboard) return SHEET_FULL;
    memset(clipboard, 0, sizeof(AppClipboard)); clipboard->range = range;
    clipboard->count = count; clipboard->raw_count = raw_count;
    clipboard->raw_used = raw_used;
    cells = (SheetCell *)clipboard_cells(clipboard);
    raws = (Wq1RawFormula *)clipboard_raw(clipboard);
    bytes = (unsigned char *)clipboard_bytes(clipboard);
    raw_count = raw_used = 0;
    for (slot = 0; slot < SHEET_MAX_CELLS; ++slot) {
        cell = sheet_cell_at(&app->sheet, slot);
        if (!cell || !contains(&range, cell->row, cell->col)) continue;
        out_cell = &cells[index++]; memcpy(out_cell, cell, sizeof(SheetCell));
        out_cell->result_text = 0; out_cell->result_length = 0;
        out_cell->state = out_cell->value_kind = out_cell->error = 0;
        if (cell->kind != SHEET_CELL_EXTERNAL) continue;
        raw = raw_at(&app->extras, cell->row, cell->col);
        raws[raw_count] = *raw; raws[raw_count++].offset = raw_used;
        memcpy(bytes + raw_used, app->extras.bytes + raw->offset, raw->length);
        raw_used = (unsigned short)(raw_used + raw->length);
    }
    release(app, app->clipboard); app->clipboard = clipboard;
    return SHEET_OK;
}

static int rebuild_extras(AppUndo *staged, const AppState *app,
                          const AppClipboard *clipboard, const SheetRange *destination)
{
    unsigned short slot, index, used;
    const SheetCell *cell;
    const unsigned char *bytes;
    const Wq1RawFormula *raw;
    Wq1RawFormula *out;
    wq1_extras_init(&staged->extras);
    for (slot = 0; slot < SHEET_MAX_CELLS; ++slot) {
        cell = sheet_cell_at(&staged->sheet, slot);
        if (!cell || cell->kind != SHEET_CELL_EXTERNAL) continue;
        raw = 0; bytes = app->extras.bytes; used = app->extras.used;
        if (contains(destination, cell->row, cell->col)) {
            for (index = 0; index < clipboard->raw_count; ++index)
                if (clipboard_raw(clipboard)[index].row == cell->row &&
                    clipboard_raw(clipboard)[index].col == cell->col) {
                    raw = &clipboard_raw(clipboard)[index];
                    bytes = clipboard_bytes(clipboard); used = clipboard->raw_used;
                    break;
                }
        }
        if (!raw) raw = raw_at(&app->extras, cell->row, cell->col);
        if (!raw || raw->length > used || raw->offset > used - raw->length)
            return SHEET_UNSUPPORTED;
        if (staged->extras.count == WQ1_RAW_MAX ||
            raw->length > WQ1_RAW_POOL - staged->extras.used) return SHEET_FULL;
        out = &staged->extras.raw[staged->extras.count++];
        *out = *raw; out->offset = staged->extras.used;
        memcpy(staged->extras.bytes + staged->extras.used,
               bytes + raw->offset, raw->length);
        staged->extras.used = (unsigned short)(staged->extras.used + raw->length);
    }
    return SHEET_OK;
}

static int paste_selection(AppState *app)
{
    const AppClipboard *clipboard = (const AppClipboard *)app->clipboard;
    AppUndo *staged;
    SheetRange selected, destination;
    const SheetCell *cell;
    unsigned short rows, cols, row_repeat, col_repeat, rr, cc, slot, outside = 0;
    unsigned short row, col;
    unsigned long required;
    int result;
    if (!clipboard) return SHEET_UNSUPPORTED;
    selected = app_selection(app);
    rows = (unsigned short)(clipboard->range.row1 - clipboard->range.row0 + 1);
    cols = (unsigned short)(clipboard->range.col1 - clipboard->range.col0 + 1);
    result = sheet_paste_shape(&selected, rows, cols, &row_repeat, &col_repeat);
    if (result != SHEET_OK) return result;
    destination = selected;
    if (selected.row0 == selected.row1 && selected.col0 == selected.col1) {
        result = sheet_paste_extent(&selected, rows, cols, &destination);
        if (result != SHEET_OK) return result;
    }
    for (slot = 0; slot < SHEET_MAX_CELLS; ++slot) {
        cell = sheet_cell_at(&app->sheet, slot);
        if (cell && !contains(&destination, cell->row, cell->col)) ++outside;
    }
    required = (unsigned long)clipboard->count * row_repeat * col_repeat + outside;
    if (required > SHEET_MAX_CELLS) return SHEET_FULL;
    staged = new_snapshot(app); if (!staged) return SHEET_FULL;
    result = sheet_clear_range(&staged->sheet, &destination);
    if (clipboard->count) for (rr = 0; rr < row_repeat && result == SHEET_OK; ++rr)
        for (cc = 0; cc < col_repeat && result == SHEET_OK; ++cc)
            for (slot = 0; slot < clipboard->count; ++slot) {
                cell = &clipboard_cells(clipboard)[slot];
                row = (unsigned short)(destination.row0 + rr * rows + cell->row - clipboard->range.row0);
                col = (unsigned short)(destination.col0 + cc * cols + cell->col - clipboard->range.col0);
                result = sheet_copy_cell(&staged->sheet, row, col, cell, 1);
                if (result != SHEET_OK) break;
            }
    if (result == SHEET_OK) result = rebuild_extras(staged, app, clipboard, &destination);
    if (result != SHEET_OK) { release(app, staged); return result; }
    install(app, staged, "Zellen eingef\237gt; relative Bez\237ge wurden angepasst.");
    return SHEET_OK;
}

static int format_selection(AppState *app, unsigned short command)
{
    SheetRange range = app_selection(app);
    AppUndo *staged;
    const SheetCell *cell;
    SheetAppearance appearance;
    unsigned short slot;
    unsigned char flag = 0, all_set = 1, format = SHEET_FMT_GENERAL;
    int result = SHEET_OK, any = 0;
    if (command == 33) flag = SHEET_STYLE_BOLD;
    if (command == 34) flag = SHEET_STYLE_ITALIC;
    if (command == 35) flag = SHEET_STYLE_UNDERLINE;
    for (slot = 0; slot < SHEET_MAX_CELLS; ++slot) {
        cell = sheet_cell_at(&app->sheet, slot);
        if (!cell || !contains(&range, cell->row, cell->col)) continue;
        any = 1; if (!(cell->appearance.flags & flag)) all_set = 0;
    }
    if (!any) { app_status(app, "Zum Formatieren belegte Zellen markieren."); return SHEET_OK; }
    staged = new_snapshot(app); if (!staged) return SHEET_FULL;
    if (command >= 20 && command <= 24) {
        if (command == 21) format = SHEET_FMT_FIXED;
        if (command == 22) format = SHEET_FMT_PERCENT;
        if (command == 23) format = SHEET_FMT_CURRENCY;
        if (command == 24) format = SHEET_FMT_SCIENTIFIC;
        result = sheet_format_range(&staged->sheet, &range, format, command == 20 ? 0 : 2);
    } else for (slot = 0; slot < SHEET_MAX_CELLS; ++slot) {
        cell = sheet_cell_at(&staged->sheet, slot);
        if (!cell || !contains(&range, cell->row, cell->col)) continue;
        appearance = cell->appearance;
        if (command >= 30 && command <= 32) appearance.alignment = (unsigned char)(command - 29);
        else if (all_set) appearance.flags &= (unsigned char)~flag;
        else appearance.flags |= flag;
        result = sheet_set_appearance(&staged->sheet, cell->row, cell->col, &appearance);
        if (result != SHEET_OK) break;
    }
    if (result != SHEET_OK) { release(app, staged); return result; }
    install(app, staged, "Format zugewiesen."); return SHEET_OK;
}

static int clear_selection(AppState *app)
{
    AppUndo *staged = new_snapshot(app);
    SheetRange range = app_selection(app);
    int result;
    if (!staged) return SHEET_FULL;
    result = sheet_clear_range(&staged->sheet, &range);
    if (result != SHEET_OK) { release(app, staged); return result; }
    install(app, staged, "Markierte Zellen gel\232scht."); return SHEET_OK;
}

static int undo(AppState *app)
{
    AppUndo *snapshot = (AppUndo *)app->undo;
    if (!snapshot) return SHEET_UNSUPPORTED;
    memcpy(&app->sheet, &snapshot->sheet, sizeof(Sheet));
    memcpy(&app->extras, &snapshot->extras, sizeof(Wq1Extras));
    memcpy(&app->layout, &snapshot->layout, sizeof(Wq1Layout));
    app->graph = snapshot->graph;
    app->font_id = snapshot->font_id; app->point_size = snapshot->point_size;
    app->borders = snapshot->borders; app->fit_graph = snapshot->fit_graph;
    app->undo = 0; release(app, snapshot);
    app->editing = 0; app->chart_view = 0;
    sheet_recalc(&app->sheet); app_changed(app);
    app_status(app, "Letzte \200nderung zur\237ckgenommen."); app_redraw(app); return SHEET_OK;
}

static void select_all(AppState *app)
{
    const SheetCell *cell;
    unsigned short slot, row = 0, col = 0;
    for (slot = 0; slot < SHEET_MAX_CELLS; ++slot) {
        cell = sheet_cell_at(&app->sheet, slot);
        if (!cell) continue;
        if (cell->row > row) row = cell->row;
        if (cell->col > col) col = cell->col;
    }
    app->anchor_row = app->anchor_col = 0; app->row = row; app->col = col;
    app_status(app, "Alle benutzten Zellen markiert."); app_redraw(app);
}

int app_command(AppState *app, unsigned short command)
{
    int result = SHEET_OK;
    if (!app_input_enabled(app)) {
        if (command == 3) return SHEET_OK; /* native bridge copies EPS graphics */
        app_status(app, "EPS-Diagramme sind schreibgesch\237tzt; zum \206bertragen Kopieren benutzen.");
        app_redraw(app); return SHEET_UNSUPPORTED;
    }
    if (command == 6 && app->editing) {
        app->editing = 0; app_status(app, "Eingabe verworfen."); app_redraw(app); return SHEET_OK;
    }
    result = app_commit(app); if (result != SHEET_OK) return result;
    if (command == 4 && app->chart_view) {
        app_status(app, "Diagramm kopiert. Zum Ausschneiden von Zellen zur Tabelle zur\237ckkehren.");
        app_redraw(app); return SHEET_OK;
    }
    if (command == 3 && app->chart_view) {
        app_status(app, "Diagramm kopiert; die kopierten Zellen bleiben unver\212ndert.");
        app_redraw(app); return SHEET_OK;
    }
    if (command == 1) app_key(app, APP_KEY_EDIT, 0);
    else if (command == 2) result = clear_selection(app);
    else if (command == 3 || command == 4) {
        result = copy_selection(app);
        if (result == SHEET_OK && command == 4) result = clear_selection(app);
        else if (result == SHEET_OK) app_status(app, "Zellen kopiert.");
    } else if (command == 5) result = paste_selection(app);
    else if (command == 6) result = undo(app);
    else if (command == 7) select_all(app);
    else if (command >= 10 && command <= 16) return app_graph(app, (unsigned short)(command - 10));
    else if ((command >= 20 && command <= 24) || (command >= 30 && command <= 35))
        result = format_selection(app, command);
    else result = SHEET_UNSUPPORTED;
    if (result != SHEET_OK) {
        if (result == SHEET_FULL) app_status(app, "Zell- oder Speichergrenze erreicht; nichts wurde ge\212ndert.");
        else if (result == SHEET_BAD_ADDRESS) app_status(app, "Einf\237gebereich passt nicht, oder ein Bezug l\212ge au\247erhalb der Tabelle.");
        else if (command == 5) app_status(app, "Importierte Formel nicht anpassbar, oder es sind keine Zellen kopiert.");
        else if (command == 6) app_status(app, "Es gibt nichts r\237ckg\212ngig zu machen.");
        else app_status(app, "Befehl konnte nicht ausgef\237hrt werden.");
    }
    app_redraw(app); return result;
}
