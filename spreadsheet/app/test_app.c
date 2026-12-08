#include "app.h"
#include "locale_de.h"
#include "info_de.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define STREAM_CAPACITY 60000UL

typedef struct MemoryStream {
    unsigned char bytes[60000];
    unsigned long size, position, write_limit;
} MemoryStream;

typedef struct Harness {
    unsigned long invalidations, changes, allocations, releases;
    unsigned long fills, lines, texts;
    unsigned short allocated_size[32], live;
    void *allocated[32];
    int fail_allocation, saw_chart_label, saw_formula_value;
} Harness;

static AppState app;
static Harness host;
static Sheet snapshot_sheet;
static Wq1Extras snapshot_extras;
static SheetChartSettings snapshot_graph;
static MemoryStream native_file, quattro_file, scratch;
static unsigned long checks, failures;

static void check(int ok, const char *description, int line)
{
    ++checks;
    if (!ok) { ++failures; fprintf(stderr, "line %d: %s\n", line, description); }
}

#define CHECK(test) check((test), #test, __LINE__)

static void invalidate(void *context)
{ ++((Harness *)context)->invalidations; }
static void changed(void *context)
{ ++((Harness *)context)->changes; }
static void *allocate(void *context, unsigned short size)
{
    Harness *h;
    void *block;
    unsigned short slot;
    h = (Harness *)context;
    if (h->fail_allocation) return 0;
    for (slot = 0; slot < 32 && h->allocated[slot]; ++slot) {}
    CHECK(slot < 32); if (slot == 32) return 0;
    block = malloc(size);
    CHECK(block != 0);
    if (block) {
        memset(block, 0xCC, size);
        h->allocated[slot] = block; h->allocated_size[slot] = size;
        ++h->allocations; ++h->live;
    }
    return block;
}
static void release(void *context, void *block)
{
    Harness *h;
    unsigned short slot;
    h = (Harness *)context;
    for (slot = 0; slot < 32 && h->allocated[slot] != block; ++slot) {}
    CHECK(slot < 32); if (slot == 32) return;
    memset(block, 0xA5, h->allocated_size[slot]);
    free(block);
    h->allocated[slot] = 0; h->allocated_size[slot] = 0; ++h->releases; --h->live;
}

static int read_memory(void *context, unsigned char *bytes, unsigned short count)
{
    MemoryStream *s;
    s = (MemoryStream *)context;
    if (s->position > s->size || (unsigned long)count > s->size - s->position) return 1;
    if (count) memcpy(bytes, s->bytes + s->position, count);
    s->position += count;
    return 0;
}

static int write_memory(void *context, const unsigned char *bytes, unsigned short count)
{
    MemoryStream *s;
    s = (MemoryStream *)context;
    if (s->position > STREAM_CAPACITY || (unsigned long)count > STREAM_CAPACITY - s->position ||
        (s->write_limit && s->position + count > s->write_limit)) return 1;
    if (count) memcpy(s->bytes + s->position, bytes, count);
    s->position += count;
    if (s->size < s->position) s->size = s->position;
    return 0;
}

static void clear_stream(MemoryStream *s)
{ s->position = s->size = s->write_limit = 0; }

static void paint_line(void *context, int x0, int y0, int x1, int y1, unsigned short color)
{
    Harness *h;
    h = (Harness *)context;
    ++h->lines;
    CHECK(color < 16);
    CHECK(x0 > -4000 && y0 > -4000 && x1 < 4000 && y1 < 4000);
}

static void paint_fill(void *context, int left, int top, int right, int bottom, unsigned short color)
{
    Harness *h;
    h = (Harness *)context;
    ++h->fills;
    CHECK(color < 16 && left <= right && top <= bottom);
}

static void paint_text(void *context, int x, int y, const char *text, unsigned short color)
{
    Harness *h;
    h = (Harness *)context;
    ++h->texts;
    CHECK(text != 0 && color < 16 && x > -4000 && y > -4000);
    if (!strcmp(text, "Jan") || !strcmp(text, "Sales")) h->saw_chart_label = 1;
    if (!strcmp(text, "32")) h->saw_formula_value = 1;
}

static ChartPainter painter(void)
{
    ChartPainter p;
    memset(&p, 0, sizeof(p));
    p.context = &host; p.line = paint_line; p.fill = paint_fill; p.text = paint_text;
    return p;
}

static void initialize(void)
{
    AppHost callbacks;
    memset(&host, 0, sizeof(host));
    callbacks.context = &host; callbacks.invalidate = invalidate; callbacks.changed = changed;
    callbacks.allocate = allocate; callbacks.release = release;
    app_init(&app, &callbacks);
    app_resize(&app, 640, 400);
}

static void click_cell(unsigned short row, unsigned short col, unsigned short action)
{
    app_pointer(&app, 40 + (int)col * 80, 48 + (int)row * 18, action, 0);
}

static void enter_cell(unsigned short row, unsigned short col, const char *text)
{
    click_cell(row, col, 0);
    app_pointer(&app, 0, 0, 2, 0);
    while (*text) app_character(&app, (unsigned char)*text++);
    app_key(&app, APP_KEY_ENTER, 0);
}

static void expect_number(unsigned short row, unsigned short col, double expected)
{
    SheetValue v;
    double difference;
    v = sheet_value(&app.sheet, row, col);
    difference = v.number - expected;
    if (difference < 0.0) difference = -difference;
    CHECK(v.kind == SHEET_VALUE_NUMBER && difference < 1.0e-9);
}

static void test_editing(void)
{
    ChartPainter p;
    unsigned long changed_before;
    unsigned short count;
    const SheetCell *cell;
    SheetValue v;
    initialize();
    CHECK(sizeof(AppState) < 65536UL);
    CHECK(app.row == 0 && app.col == 0 && !app.sheet.modified);
    enter_cell(0, 0, "10"); enter_cell(0, 1, "20");
    enter_cell(0, 2, "=SUM(A1:B1)"); expect_number(0, 2, 30.0);
    CHECK(host.changes == 3 && host.invalidations > host.changes);
    click_cell(0, 0, 3);
    CHECK(app.editing && !strcmp(app.edit, "10"));
    app_key(&app, APP_KEY_BACKSPACE, 0); app_key(&app, APP_KEY_BACKSPACE, 0);
    app_character(&app, '1'); app_character(&app, '2'); app_key(&app, APP_KEY_ENTER, 0);
    expect_number(0, 0, 12.0); expect_number(0, 2, 32.0);
    changed_before = host.changes;
    click_cell(0, 1, 0); app_character(&app, '9'); app_character(&app, '9');
    app_key(&app, APP_KEY_ESCAPE, 0); expect_number(0, 1, 20.0);
    CHECK(host.changes == changed_before && !app.editing);
    CHECK(sheet_set_text(&app.sheet, 2, 0, "00123") == SHEET_OK);
    click_cell(2, 0, 0); app_key(&app, APP_KEY_EDIT, 0); app_key(&app, APP_KEY_ENTER, 0);
    cell = sheet_get(&app.sheet, 2, 0);
    CHECK(cell && cell->kind == SHEET_CELL_TEXT && !strcmp(cell->text, "00123"));
    click_cell(2, 0, 0); app_key(&app, APP_KEY_EDIT, 0);
    app_character(&app, '4'); app_key(&app, APP_KEY_ENTER, 0);
    cell = sheet_get(&app.sheet, 2, 0);
    CHECK(cell && cell->kind == SHEET_CELL_TEXT && !strcmp(cell->text, "001234"));
    CHECK(sheet_set_text(&app.sheet, 3, 0, "=literal text") == SHEET_OK);
    click_cell(3, 0, 3); app_key(&app, APP_KEY_ENTER, 0);
    CHECK(sheet_get(&app.sheet, 3, 0)->kind == SHEET_CELL_TEXT);
    CHECK(sheet_set_external(&app.sheet, 4, 0, "=UNSUPPORTED_WQ1()", 17.0) == SHEET_OK);
    click_cell(4, 0, 3); changed_before = host.changes;
    app_key(&app, APP_KEY_ENTER, 0); v = sheet_value(&app.sheet, 4, 0);
    CHECK(sheet_get(&app.sheet, 4, 0)->kind == SHEET_CELL_EXTERNAL && v.warning && v.number == 17.0);
    CHECK(host.changes == changed_before);
    click_cell(0, 0, 0);
    p = painter(); app_paint(&app, &p);
    CHECK(host.fills && host.lines && host.texts && host.saw_formula_value);
    count = app.sheet.count;
    app_pointer(&app, 1, 1, 0, 0); CHECK(app.sheet.count == count);
    app_key(&app, APP_KEY_HOME, 0); app_key(&app, APP_KEY_LEFT, 0); app_key(&app, APP_KEY_UP, 0);
    CHECK(!app.row && !app.col);
    app_key(&app, APP_KEY_PAGE_DOWN, 0); CHECK(app.row > 0 && app.top_row > 0);
    app_key(&app, APP_KEY_HOME, 0); CHECK(!app.row && !app.col && !app.top_row && !app.left_col);
}

static void prepare_chart(void)
{
    app_new(&app);
    enter_cell(0, 0, "Month"); enter_cell(0, 1, "Sales"); enter_cell(0, 2, "Cost");
    enter_cell(1, 0, "Jan"); enter_cell(1, 1, "10"); enter_cell(1, 2, "6");
    enter_cell(2, 0, "Feb"); enter_cell(2, 1, "20"); enter_cell(2, 2, "9");
    enter_cell(3, 0, "Mar"); enter_cell(3, 1, "=B2+B3"); enter_cell(3, 2, "12");
    click_cell(0, 0, 0); click_cell(3, 2, 1); app_pointer(&app, 0, 0, 2, 0);
}

static void test_charts_and_native_save(void)
{
    ChartPainter p;
    SheetChartSettings previous;
    unsigned long before;
    prepare_chart();
    CHECK(app.anchor_row == 0 && app.anchor_col == 0 && app.row == 3 && app.col == 2 && !app.dragging);
    CHECK(!app_graph(&app, CHART_COLUMN));
    CHECK(app.chart_view && app.graph.enabled && app.chart.series == 2 && app.chart.count == 3);
    CHECK(!strcmp(app.chart.names[0], "Sales") && !strcmp(app.chart.labels[0], "Jan"));
    CHECK(app.chart.valid[0][2] && app.chart.values[0][2] == 30.0);
    p = painter(); app_paint(&app, &p); CHECK(host.saw_chart_label);
    previous = app.graph; before = host.changes;
    CHECK(app_graph(&app, 99) != 0);
    CHECK(!memcmp(&previous, &app.graph, sizeof(previous)) && before == host.changes);
    app_grid(&app); CHECK(!app.chart_view && app.graph.enabled);
    clear_stream(&native_file);
    CHECK(app_save_stream(&app, write_memory, &native_file, APP_FORMAT_NATIVE) == WQ1_OK);
    CHECK(!app.sheet.modified && native_file.size > 26 && !memcmp(native_file.bytes, "GSSHEET1", 8));
    app_new(&app); CHECK(!app.sheet.count && !app.graph.enabled);
    app.dragging = 1; native_file.position = 0;
    CHECK(app_load_stream(&app, read_memory, &native_file) == WQ1_OK);
    CHECK(!app.dragging && !app.editing && !app.chart_view && !app.sheet.modified);
    CHECK(app.graph.enabled && app.graph.kind == CHART_COLUMN && app.graph.range.row1 == 3 && app.graph.range.col1 == 2);
    expect_number(3, 1, 30.0);
    CHECK(host.allocations == host.releases && !host.live);
    CHECK(sheet_set_format(&app.sheet, 1, 1, SHEET_FMT_CURRENCY, 2) == SHEET_OK);
    app.row = 0; app.col = 0; app.anchor_row = 3; app.anchor_col = 2;
    CHECK(!app_graph(&app, CHART_LINE));
    clear_stream(&native_file);
    CHECK(!app_save_stream(&app, write_memory, &native_file, APP_FORMAT_NATIVE));
    app_new(&app); native_file.position = 0;
    CHECK(!app_load_stream(&app, read_memory, &native_file));
    CHECK(app.graph.kind == CHART_LINE && sheet_get(&app.sheet, 1, 1)->format == SHEET_FMT_CURRENCY);
}

static void snapshot(void)
{
    snapshot_sheet = app.sheet; snapshot_extras = app.extras; snapshot_graph = app.graph;
}

static void unchanged(void)
{
    CHECK(!memcmp(&snapshot_sheet, &app.sheet, sizeof(snapshot_sheet)));
    CHECK(!memcmp(&snapshot_extras, &app.extras, sizeof(snapshot_extras)));
    CHECK(!memcmp(&snapshot_graph, &app.graph, sizeof(snapshot_graph)));
}

static void test_transactional_failures(void)
{
    unsigned long length, changes_before, i;
    int result;
    snapshot(); changes_before = host.changes;
    length = native_file.size;
    memcpy(scratch.bytes, native_file.bytes, (size_t)length);
    for (i = 0; i < length; ++i) {
        scratch.position = 0; scratch.size = i;
        result = app_load_stream(&app, read_memory, &scratch);
        CHECK(result != WQ1_OK); unchanged();
    }
    CHECK(host.allocations == host.releases && host.changes == changes_before);
    scratch.size = length; scratch.position = 0;
    scratch.bytes[10] = scratch.bytes[11] = 0xFF;
    CHECK(app_load_stream(&app, read_memory, &scratch) == WQ1_LIMIT); unchanged();
    memcpy(scratch.bytes, native_file.bytes, (size_t)length); scratch.position = 0;
    scratch.bytes[13] = 9;
    CHECK(app_load_stream(&app, read_memory, &scratch) == WQ1_BAD_FILE); unchanged();
    memcpy(scratch.bytes, native_file.bytes, (size_t)length); scratch.position = 0;
    if (scratch.bytes[8] == 2) {
        /* Version2 layout default width must not be zero. */
        scratch.bytes[618] = scratch.bytes[619] = 0;
    } else scratch.bytes[30] = 0; /* Version1 first-cell kind is invalid. */
    CHECK(app_load_stream(&app, read_memory, &scratch) == WQ1_BAD_FILE); unchanged();
    host.fail_allocation = 1; native_file.position = 0;
    CHECK(app_load_stream(&app, read_memory, &native_file) == WQ1_LIMIT); unchanged();
    host.fail_allocation = 0;
    app.sheet.modified = 1;
    clear_stream(&scratch); scratch.write_limit = 40;
    CHECK(app_save_stream(&app, write_memory, &scratch, APP_FORMAT_NATIVE) == WQ1_IO_ERROR);
    CHECK(app.sheet.modified && strstr(app.status, "Sichern fehlgeschlagen") != 0);
}

static void test_quattro_to_native(void)
{
    unsigned long length, i;
    int result;
    app_grid(&app);
    clear_stream(&quattro_file);
    CHECK(app_save_stream(&app, write_memory, &quattro_file, APP_FORMAT_WQ1) == WQ1_OK);
    CHECK(app.sheet.modified);
    CHECK(quattro_file.size > 8 && quattro_file.bytes[4] == 0x20 && quattro_file.bytes[5] == 0x51);
    app_new(&app); quattro_file.position = 0;
    CHECK(app_load_stream(&app, read_memory, &quattro_file) == WQ1_OK);
    CHECK(!app.graph.enabled && !app.sheet.modified && app.sheet.count == 12);
    expect_number(3, 1, 30.0);
    CHECK(sheet_get(&app.sheet, 0, 0)->kind == SHEET_CELL_TEXT);
    snapshot();
    length = quattro_file.size;
    memcpy(scratch.bytes, quattro_file.bytes, (size_t)length);
    for (i = 0; i < length; ++i) {
        scratch.size = i; scratch.position = 0;
        result = app_load_stream(&app, read_memory, &scratch);
        CHECK(result != WQ1_OK); unchanged();
    }
    CHECK(host.allocations == host.releases && !host.live);
    app.row = 3; app.col = 2; app.anchor_row = app.anchor_col = 0;
    CHECK(!app_graph(&app, CHART_LINE));
    clear_stream(&native_file);
    CHECK(!app_save_stream(&app, write_memory, &native_file, APP_FORMAT_NATIVE));
    app_new(&app); native_file.position = 0;
    CHECK(!app_load_stream(&app, read_memory, &native_file));
    CHECK(app.graph.enabled && app.graph.kind == CHART_LINE);
    expect_number(3, 1, 30.0);
}

static void test_loaded_text_caches(void)
{
    SheetValue v;
    const SheetCell *cell;
    char out[128];
    app_new(&app);
    CHECK(sheet_set_text(&app.sheet, 0, 0, "owned text") == SHEET_OK);
    CHECK(sheet_set(&app.sheet, 0, 1, "=IF(1,A1,\"unused\")") == SHEET_OK);
    CHECK(sheet_set(&app.sheet, 0, 2, "=\"literal \"\"quote\"\"\"") == SHEET_OK);
    CHECK(sheet_set_external(&app.sheet, 1, 0, "=UNSUPPORTED_WQ1()", 12.0) == SHEET_OK);
    clear_stream(&native_file);
    CHECK(!app_save_stream(&app, write_memory, &native_file, APP_FORMAT_NATIVE));
    app_new(&app); native_file.position = 0;
    CHECK(!app_load_stream(&app, read_memory, &native_file));
    CHECK(!host.live && host.allocations == host.releases);
    v = sheet_value(&app.sheet, 0, 1); cell = sheet_get(&app.sheet, 0, 0);
    CHECK(v.kind == SHEET_VALUE_TEXT && v.text == cell->text && v.length == 10);
    sheet_format(&app.sheet, 0, 1, out, sizeof(out)); CHECK(!strcmp(out, "owned text"));
    sheet_format(&app.sheet, 0, 2, out, sizeof(out)); CHECK(!strcmp(out, "literal \"quote\""));
    v = sheet_value(&app.sheet, 1, 0);
    CHECK(v.kind == SHEET_VALUE_NUMBER && v.number == 12.0 && v.warning && sheet_get(&app.sheet, 1, 0)->kind == SHEET_CELL_EXTERNAL);
    CHECK(sheet_set_text(&app.sheet, 0, 0, "changed owner") == SHEET_OK);
    sheet_format(&app.sheet, 0, 1, out, sizeof(out)); CHECK(!strcmp(out, "changed owner"));
}

static void test_save_preflight(void)
{
    unsigned long old_size;
    app_new(&app);
    enter_cell(0, 0, "5");
    app_character(&app, '7');
    CHECK(app.editing && app.sheet.modified);
    CHECK(app_prepare_save(&app, APP_FORMAT_NATIVE) == WQ1_OK);
    CHECK(!app.editing && app.sheet.modified);
    expect_number(1, 0, 7.0);
    CHECK(app_prepare_save(&app, APP_FORMAT_WQ1) == WQ1_OK);
    CHECK(app.sheet.modified);
    old_size = native_file.size;
    CHECK(sheet_set(&app.sheet, 0, 1, "=\"text result\"") == SHEET_OK);
    CHECK(app_prepare_save(&app, APP_FORMAT_WQ1) != WQ1_OK);
    CHECK(app.sheet.modified && native_file.size == old_size);
    CHECK(strstr(app.status, "Datei bleibt unver") != 0);
    CHECK(app_prepare_save(&app, APP_FORMAT_NATIVE) == WQ1_OK);
    CHECK(app.sheet.modified);
}

static void choose(unsigned short row0, unsigned short col0,
                   unsigned short row1, unsigned short col1)
{
    app.anchor_row = row0; app.anchor_col = col0; app.row = row1; app.col = col1;
}

static void test_commands(void)
{
    SheetAppearance appearance;
    const SheetCell *cell;
    void *previous_undo;
    unsigned short old_font, old_points, old_width;
    unsigned char old_borders, old_fit;
    static const unsigned char opaque[] = {
        15,0,15,0,15,0,0,0,0,0,0,0,0,0xe0,0x3f,39,3
    }; /* valid WQ1 RPN SIN(0.5), not implemented by the sheet evaluator */
    app_new(&app);
    CHECK(!sheet_set_number(&app.sheet, 0, 0, 10));
    CHECK(!sheet_set_number(&app.sheet, 0, 1, 20));
    CHECK(!sheet_set(&app.sheet, 0, 2, "=A1+$B$1"));
    sheet_default_appearance(&appearance); appearance.alignment = 2;
    appearance.flags = SHEET_STYLE_BOLD; appearance.foreground = 4;
    CHECK(!sheet_set_appearance(&app.sheet, 0, 2, &appearance));
    choose(0, 0, 0, 2); CHECK(!app_command(&app, 3)); CHECK(app.clipboard != 0);
    choose(1, 0, 1, 0); CHECK(!app_command(&app, 5));
    expect_number(1, 2, 30);
    cell = sheet_get(&app.sheet, 1, 2);
    CHECK(cell && !strcmp(cell->text, "=A2+$B$1") && cell->appearance.alignment == 2 &&
          cell->appearance.flags == SHEET_STYLE_BOLD && cell->appearance.foreground == 4);
    CHECK(!sheet_set_number(&app.sheet, 1, 0, 12)); expect_number(1, 2, 32);
    CHECK(!app_command(&app, 6));
    CHECK(app.sheet.count == 3 && !sheet_get(&app.sheet, 1, 0) && app.undo == 0);
    choose(2, 0, 3, 5); CHECK(!app_command(&app, 5));
    CHECK(app.sheet.count == 15); expect_number(3, 5, 30);
    CHECK(!strcmp(sheet_get(&app.sheet, 3, 5)->text, "=D4+$B$1"));
    previous_undo = app.undo; snapshot();
    choose(4, 0, 5, 1); CHECK(app_command(&app, 5) == SHEET_BAD_ADDRESS);
    unchanged(); CHECK(app.undo == previous_undo);
    choose(8191, 255, 8191, 255); CHECK(app_command(&app, 5) == SHEET_BAD_ADDRESS);
    unchanged(); CHECK(app.undo == previous_undo);
    choose(6, 0, 6, 0); host.fail_allocation = 1;
    CHECK(app_command(&app, 5) == SHEET_FULL); host.fail_allocation = 0;
    unchanged(); CHECK(app.undo == previous_undo);
    choose(0, 0, 0, 2); CHECK(!app_command(&app, 33));
    CHECK(sheet_get(&app.sheet, 0, 0)->appearance.flags & SHEET_STYLE_BOLD);
    CHECK(sheet_get(&app.sheet, 0, 2)->appearance.flags & SHEET_STYLE_BOLD);
    CHECK(!app_command(&app, 33));
    CHECK(!(sheet_get(&app.sheet, 0, 0)->appearance.flags & SHEET_STYLE_BOLD));
    CHECK(!app_command(&app, 31));
    CHECK(sheet_get(&app.sheet, 0, 1)->appearance.alignment == 2);
    CHECK(!app_command(&app, 23));
    CHECK(sheet_get(&app.sheet, 0, 1)->format == SHEET_FMT_CURRENCY);
    CHECK(!app_command(&app, 24));
    CHECK(sheet_get(&app.sheet, 0, 1)->format == SHEET_FMT_SCIENTIFIC);
    CHECK(!app_command(&app, 4)); CHECK(!sheet_get(&app.sheet, 0, 0));
    CHECK(!app_command(&app, 6)); CHECK(sheet_get(&app.sheet, 0, 0) != 0);
    CHECK(!app_command(&app, 7));
    CHECK(app.anchor_row == 0 && app.anchor_col == 0 && app.row == 3 && app.col == 5);

    app_new(&app);
    CHECK(!sheet_set(&app.sheet, 0, 2, "=A1"));
    choose(0, 2, 0, 2); CHECK(!app_command(&app, 3));
    choose(0, 0, 0, 0); snapshot();
    CHECK(app_command(&app, 5) == SHEET_BAD_ADDRESS); unchanged();

    app_new(&app);
    CHECK(!sheet_set_external(&app.sheet, 0, 0, "Unsupported WQ1 formula (cached)", 0.479425538604203));
    app.extras.count = 1; app.extras.used = sizeof(opaque);
    app.extras.raw[0].row = app.extras.raw[0].col = app.extras.raw[0].offset = 0;
    app.extras.raw[0].length = sizeof(opaque); memcpy(app.extras.bytes, opaque, sizeof(opaque));
    choose(0, 0, 0, 0); CHECK(!app_command(&app, 3));
    CHECK(!app_snapshot(&app)); previous_undo = app.undo; snapshot();
    choose(0, 1, 0, 1); CHECK(app_command(&app, 5) == SHEET_UNSUPPORTED);
    unchanged(); CHECK(app.undo == previous_undo);
    CHECK(!sheet_set_number(&app.sheet, 0, 0, 9));
    choose(0, 0, 0, 0); CHECK(!app_command(&app, 5));
    CHECK(sheet_get(&app.sheet, 0, 0)->kind == SHEET_CELL_EXTERNAL &&
          app.extras.count == 1 && app.extras.used == sizeof(opaque) &&
          !memcmp(app.extras.bytes, opaque, sizeof(opaque)));
    CHECK(!app_command(&app, 6)); expect_number(0, 0, 9);

    old_font = app.font_id; old_points = app.point_size;
    old_borders = app.borders; old_fit = app.fit_graph;
    CHECK(!app_snapshot(&app));
    app.font_id = 0x1200; app.point_size = 18; app.borders = 0; app.fit_graph = 0;
    CHECK(!app_command(&app, 6));
    CHECK(app.font_id == old_font && app.point_size == old_points &&
          app.borders == old_borders && app.fit_graph == old_fit);
    old_width = app.layout.widths[0];
    app_set_column_width(&app, 22); CHECK(app.layout.widths[0] == 22);
    CHECK(!app_command(&app, 6)); CHECK(app.layout.widths[0] == old_width);
    choose(0, 0, 0, 0); CHECK(!app_command(&app, 1)); CHECK(app.editing);
    app_character(&app, '7'); CHECK(!app_command(&app, 6));
    CHECK(!app.editing); expect_number(0, 0, 9);

    app.chart_view = 1; app.graph.enabled = 1; snapshot();
    previous_undo = app.undo;
    CHECK(!app_command(&app, 4)); unchanged(); expect_number(0, 0, 9);
    CHECK(app.graph.enabled && app.chart_view && app.undo == previous_undo);
    CHECK(!strncmp(app.status, "Diagramm kopiert. Zum Ausschneiden", 34));
    app.chart_view = 0;

    app.eps = (EpsDocument *)allocate(&host, (unsigned short)sizeof(EpsDocument));
    CHECK(app.eps != 0); snapshot();
    CHECK(app_command(&app, 2) == SHEET_UNSUPPORTED); unchanged();
    CHECK(!app_command(&app, 3)); unchanged();
}

static unsigned short allocation_size(const void *block)
{
    unsigned short slot;
    for (slot = 0; slot < 32; ++slot)
        if (host.allocated[slot] == block) return host.allocated_size[slot];
    CHECK(0); return 0;
}

static void test_compact_clipboard(void)
{
    static const unsigned char opaque[] = {
        15,0,15,0,15,0,0,0,0,0,0,0,0,0xe0,0x3f,39,3
    };
    void *previous;
    unsigned short simple_size, blank_size;
    unsigned long allocations, changes;
    const SheetCell *cell;

    app_new(&app);
    CHECK(!sheet_set_number(&app.sheet, 0, 0, 42));
    CHECK(!sheet_set_text(&app.sheet, 100, 100, "Outside the copied range"));
    choose(0, 0, 0, 0); allocations = host.allocations;
    CHECK(!app_command(&app, 3));
    CHECK(host.allocations == allocations + 1);
    simple_size = allocation_size(app.clipboard);
    CHECK(simple_size >= sizeof(SheetCell) && simple_size < 512);
    previous = app.clipboard; changes = host.changes;
    host.fail_allocation = 1; choose(100, 100, 100, 100);
    CHECK(app_command(&app, 3) == SHEET_FULL); host.fail_allocation = 0;
    CHECK(app.clipboard == previous && host.changes == changes);
    choose(1, 0, 1, 0); CHECK(!app_command(&app, 5)); expect_number(1, 0, 42);

    /* Graph transfer must not allocate a cell snapshot or replace a prior
     * cell clipboard, even when native ordinary-heap allocation is failing.
     */
    app.chart_view = 1; previous = app.clipboard; allocations = host.allocations;
    changes = host.changes; host.fail_allocation = 1;
    CHECK(!app_command(&app, 3)); host.fail_allocation = 0;
    CHECK(app.clipboard == previous && host.allocations == allocations &&
          host.changes == changes && app.chart_view);
    app.chart_view = 0;

    /* An empty rectangular scrap still has dimensions and clears the entire
     * expanded paste destination, while consuming only a small header.
     */
    choose(4, 0, 5, 1); CHECK(!app_command(&app, 3));
    blank_size = allocation_size(app.clipboard);
    CHECK(blank_size < 64 && simple_size == blank_size + sizeof(SheetCell));
    CHECK(!sheet_set_number(&app.sheet, 7, 2, 1));
    CHECK(!sheet_set_number(&app.sheet, 7, 3, 2));
    CHECK(!sheet_set_number(&app.sheet, 8, 2, 3));
    CHECK(!sheet_set_number(&app.sheet, 8, 3, 4));
    choose(7, 2, 7, 2); CHECK(!app_command(&app, 5));
    CHECK(!sheet_get(&app.sheet, 7, 2) && !sheet_get(&app.sheet, 7, 3) &&
          !sheet_get(&app.sheet, 8, 2) && !sheet_get(&app.sheet, 8, 3));
    CHECK(!app_command(&app, 6)); expect_number(8, 3, 4);

    /* Physical cell-slot holes must not truncate the compact occupied list;
     * blank positions within that list's rectangle overwrite old cells.
     */
    app_new(&app);
    CHECK(!sheet_set_number(&app.sheet, 0, 1, 99));
    CHECK(!sheet_set_text(&app.sheet, 0, 0, "Label"));
    CHECK(!sheet_set(&app.sheet, 0, 2, "=B2+$A$9"));
    CHECK(!sheet_set(&app.sheet, 0, 1, ""));
    choose(0, 0, 0, 2); CHECK(!app_command(&app, 3));
    CHECK(allocation_size(app.clipboard) == blank_size + 2 * sizeof(SheetCell));
    CHECK(!sheet_set_number(&app.sheet, 2, 2, 77));
    choose(2, 1, 2, 1); CHECK(!app_command(&app, 5));
    cell = sheet_get(&app.sheet, 2, 1);
    CHECK(cell && cell->kind == SHEET_CELL_TEXT && !strcmp(cell->text, "Label"));
    CHECK(!sheet_get(&app.sheet, 2, 2));
    cell = sheet_get(&app.sheet, 2, 3);
    CHECK(cell && !strcmp(cell->text, "=C4+$A$9"));

    /* Only selected opaque tokens are owned by the clipboard. Large outside
     * token pools neither inflate this allocation nor get restored by paste.
     */
    app_new(&app);
    CHECK(!sheet_set_external(&app.sheet, 0, 0, "Selected cached formula", 0.479425538604203));
    CHECK(!sheet_set_external(&app.sheet, 10, 10, "Outside cached formula", 12));
    app.extras.count = 2; app.extras.used = 3017;
    app.extras.raw[0].row = app.extras.raw[0].col = 0;
    app.extras.raw[0].offset = 3000; app.extras.raw[0].length = sizeof(opaque);
    app.extras.raw[1].row = app.extras.raw[1].col = 10;
    app.extras.raw[1].offset = 0; app.extras.raw[1].length = 1000;
    memset(app.extras.bytes, 0x55, sizeof(app.extras.bytes));
    memcpy(app.extras.bytes + 3000, opaque, sizeof(opaque));
    choose(0, 0, 0, 0); CHECK(!app_command(&app, 3));
    CHECK(allocation_size(app.clipboard) == simple_size + sizeof(Wq1RawFormula) + sizeof(opaque));
    CHECK(allocation_size(app.clipboard) < 512);
    previous = app.clipboard; allocations = host.allocations;
    app.extras.raw[0].offset = 4090;
    CHECK(app_command(&app, 3) == SHEET_UNSUPPORTED);
    CHECK(app.clipboard == previous && host.allocations == allocations);
    app.extras.raw[0].offset = 3000;
    choose(0, 1, 0, 1); snapshot();
    CHECK(app_command(&app, 5) == SHEET_UNSUPPORTED); unchanged();
    CHECK(app.clipboard == previous);
    CHECK(!sheet_set_number(&app.sheet, 0, 0, 9));
    memset(app.extras.bytes, 0xCC, sizeof(app.extras.bytes));
    choose(0, 0, 0, 0); CHECK(!app_command(&app, 5));
    CHECK(sheet_get(&app.sheet, 0, 0)->kind == SHEET_CELL_EXTERNAL);
    CHECK(app.extras.count == 2 && app.extras.used == sizeof(opaque) + 1000);
    CHECK(app.extras.raw[0].row == 0 && app.extras.raw[0].col == 0 &&
          app.extras.raw[0].offset == 0 && app.extras.raw[0].length == sizeof(opaque));
    CHECK(!memcmp(app.extras.bytes, opaque, sizeof(opaque)));
    CHECK(app.extras.raw[1].row == 10 && app.extras.raw[1].col == 10 &&
          app.extras.bytes[app.extras.raw[1].offset] == 0xCC);
    expect_number(0, 0, 0.479425538604203);

    /* Unsupported/malformed raw tokens outside an ordinary selection do not
     * prevent copying a number or cause the outside pool to be retained.
     */
    CHECK(!sheet_set_number(&app.sheet, 0, 1, 7));
    app.extras.count = WQ1_RAW_MAX + 1;
    choose(0, 1, 0, 1); CHECK(!app_command(&app, 3));
    CHECK(allocation_size(app.clipboard) == simple_size);
}

static void type_text(const char *text)
{ while (*text) app_character(&app, (unsigned char)*text++); }

/* GeoTabelle: German numbers, formulas, and caret editing. */
static void test_german(void)
{
    ChartPainter p;
    const SheetCell *cell;
    char shown[64];
    initialize();
    enter_cell(0, 0, "1,5"); expect_number(0, 0, 1.5);
    enter_cell(1, 0, "1.234,5"); expect_number(1, 0, 1234.5);
    enter_cell(2, 0, "12,5%"); expect_number(2, 0, 0.125);
    cell = sheet_get(&app.sheet, 2, 0);
    CHECK(cell && cell->format == SHEET_FMT_PERCENT && cell->decimals == 1);
    de_format_cell(&app.sheet, 2, 0, shown, sizeof(shown)); CHECK(!strcmp(shown, "12,5%"));
    enter_cell(3, 0, "1.200 EUR"); expect_number(3, 0, 1200.0);
    de_format_cell(&app.sheet, 3, 0, shown, sizeof(shown)); CHECK(!strcmp(shown, "1.200,00 \333"));
    enter_cell(4, 0, "=SUMME(A1:A2;10)*2"); expect_number(4, 0, 2492.0);
    cell = sheet_get(&app.sheet, 4, 0);
    CHECK(cell && !strcmp(cell->text, "=SUM(A1:A2,10)*2"));
    enter_cell(5, 0, "=WENN(A1>1;RUNDEN(A1*1,19;2);0)"); expect_number(5, 0, 1.79);
    enter_cell(6, 0, "=1/0");
    de_format_cell(&app.sheet, 6, 0, shown, sizeof(shown)); CHECK(!strcmp(shown, "#DIV/0!"));
    enter_cell(7, 0, "30.11.2026");
    cell = sheet_get(&app.sheet, 7, 0); CHECK(cell && cell->kind == SHEET_CELL_TEXT);
    /* Edit mode: formula shown in German, caret moves inside the text. */
    click_cell(4, 0, 3);
    CHECK(app.editing && !strcmp(app.edit, "=SUMME(A1:A2;10)*2"));
    CHECK(app.edit_cursor == app.edit_length);
    app_key(&app, APP_KEY_LEFT, 0); app_key(&app, APP_KEY_LEFT, 0); app_key(&app, APP_KEY_RIGHT, 0);
    CHECK(app.editing && app.edit_cursor + 1 == app.edit_length);
    app_key(&app, APP_KEY_BACKSPACE, 0); type_text("+");
    CHECK(!strcmp(app.edit, "=SUMME(A1:A2;10)+2"));
    app_key(&app, APP_KEY_HOME, 0); CHECK(app.edit_cursor == 0);
    app_key(&app, APP_KEY_END, 0); CHECK(app.edit_cursor == app.edit_length);
    app_key(&app, APP_KEY_HOME, 0); app_key(&app, APP_KEY_DELETE, 0); type_text("=");
    CHECK(!strcmp(app.edit, "=SUMME(A1:A2;10)+2"));
    app_key(&app, APP_KEY_ENTER, 0); expect_number(4, 0, 1248.0);
    CHECK(app.row == 5 && !app.editing);
    /* Fresh input: arrow keys accept and move. */
    click_cell(0, 2, 0); app_pointer(&app, 0, 0, 2, 0);
    type_text("7"); app_key(&app, APP_KEY_RIGHT, 0);
    expect_number(0, 2, 7.0); CHECK(!app.editing && app.col == 3);
    app_key(&app, APP_KEY_END, 0); CHECK(app.row == 7 && app.col == 2);
    /* Painting the edited sheet with German values works. */
    p = painter(); app_paint(&app, &p);
    CHECK(host.texts > 0);
    /* Info dialog: eight centred lines inside the dialog view. */
    host.texts = 0;
    app_paint_info(&p, INFO_WIDTH, INFO_HEIGHT);
    CHECK(host.texts == 8);
}


static void test_printing(void)
{
    ChartPainter p;
    unsigned short row;
    initialize();
    CHECK(app_print_pages(&app, 500, 700) == 1);
    for (row = 0; row < 60; ++row) CHECK(sheet_set_number(&app.sheet, row, 0, row) == SHEET_OK);
    CHECK(sheet_set_number(&app.sheet, 0, 19, 1.0) == SHEET_OK);
    CHECK(app_print_pages(&app, 500, 700) > 2);
    CHECK(app_print_pages(&app, 10, 700) == 0);
    p = painter(); host.fills = host.texts = 0;
    for (row = 0; row < app_print_pages(&app, 500, 700); ++row) app_print_page(&app, &p, 500, 700, row);
    CHECK(host.fills > 60 && host.texts >= 61);
    app_print_done(&app, 3);
    app_dispose(&app);
}

int main(void)
{
    test_printing();
    test_german();
    test_editing();
    test_charts_and_native_save();
    test_transactional_failures();
    test_quattro_to_native();
    test_loaded_text_caches();
    test_save_preflight();
    test_commands();
    test_compact_clipboard();
    app_dispose(&app);
    CHECK(host.allocations == host.releases && !host.live);
    printf("application integration: %lu checks; %lu failures; sizeof(AppState)=%lu; allocations=%lu/releases=%lu\n",
           checks, failures, (unsigned long)sizeof(AppState), host.allocations, host.releases);
    return failures ? EXIT_FAILURE : EXIT_SUCCESS;
}
