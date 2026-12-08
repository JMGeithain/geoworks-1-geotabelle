/* Included by app.c: the display and graphics clipboard share this renderer. */
/* Copy text and insert a caret marker for the cell editor. */
static void edit_text(const AppState *a, char *out, unsigned short capacity)
{
    unsigned short i, n;
    n = 0;
    for (i = 0; i <= a->edit_length && n + 1 < capacity; ++i) {
        if (i == a->edit_cursor && a->edit_existing) out[n++] = '|';
        if (i == a->edit_length || n + 1 >= capacity) break;
        out[n++] = a->edit[i];
    }
    out[n] = 0;
}
static void paint_cell(AppState *a, const ChartPainter *p,
                       unsigned short row, unsigned short col,
                       int x, int y, int width, int height, int highlight)
{
    const SheetCell *cell;
    SheetAppearance style;
    char value[128];
    unsigned short points, font, alignment, color, capacity;
    int tx, text_width, selected;
    SheetRange range;
    cell = sheet_get(&a->sheet, row, col);
    sheet_default_appearance(&style);
    if (cell) style = cell->appearance;
    range = app_selection(a);
    selected = highlight && row >= range.row0 && row <= range.row1 &&
               col >= range.col0 && col <= range.col1;
    color = selected ? 14 : style.background;
    p->fill(p->context, x, y, x + width - 1, y + height - 1, color);
    points = style.point_size ? style.point_size : a->point_size;
    font = style.font_id ? style.font_id : a->font_id;
    if (p->font) p->font(p->context, font, points, style.flags);
    if (highlight && a->editing && row == a->row && col == a->col)
        edit_text(a, value, sizeof(value));
    else de_format_cell(&a->sheet, row, col, value, sizeof(value));
    value[sizeof(value) - 1] = 0;
    capacity = (unsigned short)((width - 6) / (points / 2 + 1));
    if (capacity < sizeof(value)) value[capacity] = 0;
    alignment = style.alignment;
    if (!alignment && cell && cell->kind != SHEET_CELL_TEXT) alignment = 3;
    text_width = (int)strlen(value) * (points / 2 + 1);
    tx = x + 3;
    if (alignment == 2) tx = x + (width - text_width) / 2;
    else if (alignment == 3) tx = x + width - text_width - 3;
    p->text(p->context, tx, y + 3, value, selected ? 0 : style.foreground);
    if (a->borders) {
        p->line(p->context, x, y + height - 1, x + width - 1, y + height - 1, 8);
        p->line(p->context, x + width - 1, y, x + width - 1, y + height - 1, 8);
    }
    if (style.border & SHEET_BORDER_LEFT) p->line(p->context,x,y,x,y+height-1,0);
    if (style.border & SHEET_BORDER_TOP) p->line(p->context,x,y,x+width-1,y,0);
    if (style.border & SHEET_BORDER_RIGHT) p->line(p->context,x+width-1,y,x+width-1,y+height-1,0);
    if (style.border & SHEET_BORDER_BOTTOM) p->line(p->context,x,y+height-1,x+width-1,y+height-1,0);
    if (highlight && row == a->row && col == a->col) {
        p->line(p->context, x, y, x + width - 1, y, 0);
        p->line(p->context, x, y, x, y + height - 1, 0);
        p->line(p->context, x + width - 1, y, x + width - 1, y + height - 1, 0);
        p->line(p->context, x, y + height - 1, x + width - 1, y + height - 1, 0);
    }
}

static void paint_eps(AppState *a, const ChartPainter *p, int width, int height)
{
    EpsPainter ep;
    ep.base = p; ep.font = 0; ep.measure = 0;
    eps_draw(a->eps, 0, 0, width, height, &ep, 0, a->eps_work);
}

void app_paint_selection(AppState *a, const ChartPainter *p)
{
    SheetRange range;
    unsigned short row, col;
    int x, y, width, height, total_width, total_height;
    if (!p || !p->fill || !p->line || !p->text) return;
    if (a->eps) { paint_eps(a, p, app_copy_width(a), app_copy_height(a)); return; }
    if (a->chart_view) {
        if (!chart_from_sheet(&a->sheet, &a->graph.range, &a->chart))
            chart_draw(&a->chart,a->graph.kind,0,0,app_copy_width(a),app_copy_height(a),p);
        return;
    }
    range = app_selection(a); height = row_height(a);
    total_width = app_copy_width(a); total_height = app_copy_height(a);
    p->fill(p->context, 0, 0, total_width-1, total_height-1, 15);
    for (row=range.row0,y=0;row<=range.row1 && y+height<=total_height;++row,y+=height) {
        for (col=range.col0,x=0;col<=range.col1 && x<total_width;++col) {
            width=column_width(a,col); if (!width) continue;
            if (width>total_width-x) width=total_width-x;
            if(width>=7) paint_cell(a,p,row,col,x,y,width,height,0);
            x+=width;
        }
    }
    if (p->font) p->font(p->context,a->font_id,a->point_size,0);
}

void app_paint(AppState *a, const ChartPainter *p)
{
    unsigned short row,col,rows,rr;
    int x,y,width,height,bottom;
    char address[16],formula[160];
    const SheetCell *cell;
    if (!p || !p->fill || !p->line || !p->text) return;
    if (p->font) p->font(p->context,a->font_id,10,0);
    p->fill(p->context,0,0,a->width-1,a->height-1,15);
    if (a->eps) paint_eps(a,p,a->width,a->height-STATUS_HEIGHT);
    else if (a->chart_view) {
        if (!chart_from_sheet(&a->sheet,&a->graph.range,&a->chart))
            chart_draw(&a->chart,a->graph.kind,0,0,a->width,a->height-STATUS_HEIGHT,p);
    } else {
        p->fill(p->context,0,0,a->width-1,FORMULA_HEIGHT+COLUMN_HEADER-1,7);
        p->fill(p->context,0,FORMULA_HEIGHT,ROW_HEADER-1,a->height-STATUS_HEIGHT-1,7);
        sheet_address(a->row,a->col,address,sizeof(address));
        strcpy(formula,address); strcat(formula,": ");
        cell=sheet_get(&a->sheet,a->row,a->col);
        if(a->editing) edit_text(a,formula+strlen(formula),(unsigned short)(sizeof(formula)-strlen(formula)));
        else if(cell) de_display(cell->text,cell->kind,formula+strlen(formula),(unsigned short)(sizeof(formula)-strlen(formula)));
        p->text(p->context,3,5,formula,0);
        height=row_height(a); rows=visible_rows(a); bottom=a->height-STATUS_HEIGHT;
        for(col=a->left_col,x=ROW_HEADER;col<SHEET_MAX_COLS && x<a->width;++col) {
            width=column_width(a,col); if(!width) continue;
            sheet_address(0,col,address,sizeof(address)); address[strlen(address)-1]=0;
            p->text(p->context,x+5,FORMULA_HEIGHT+4,address,0); x+=width;
        }
        for(rr=0;rr<rows && a->top_row+rr<SHEET_MAX_ROWS;++rr) {
            row=(unsigned short)(a->top_row+rr); y=FORMULA_HEIGHT+COLUMN_HEADER+rr*height;
            if(y+height>bottom) break;
            if(p->font) p->font(p->context,a->font_id,10,0);
            chart_number((double)row+1,address,sizeof(address));
            p->text(p->context,2,y+3,address,0);
            for(col=a->left_col,x=ROW_HEADER;col<SHEET_MAX_COLS && x<a->width;++col) {
                width=column_width(a,col); if(!width) continue;
                if(width>a->width-x) width=a->width-x;
                if(width>=7) paint_cell(a,p,row,col,x,y,width,height,1);
                x+=width;
            }
        }
    }
    if(p->font) p->font(p->context,a->font_id,10,0);
    p->fill(p->context,0,a->height-STATUS_HEIGHT,a->width-1,a->height-1,7);
    p->text(p->context,3,a->height-STATUS_HEIGHT+3,a->status,0);
}

/* GeoTabelle 1.3: printing. A multi-cell selection prints that range, else
 * the used part of the sheet; a chart or EPS view prints one page. Pages run
 * down first, then across, as in Quattro Pro. */
static SheetRange print_range(AppState *a)
{
    SheetRange range;
    unsigned short i;
    range = app_selection(a);
    if (range.row0 != range.row1 || range.col0 != range.col1) return range;
    range.row0 = range.col0 = range.row1 = range.col1 = 0;
    for (i = 0; i < a->sheet.count; ++i) {
        const SheetCell *cell = &a->sheet.cells[i];
        if (cell->row > range.row1) range.row1 = cell->row;
        if (cell->col > range.col1) range.col1 = cell->col;
    }
    return range;
}

/* Number of column bands and the first column of band 'band'. */
static unsigned short print_bands(AppState *a, const SheetRange *range, int width,
                                  unsigned short band, unsigned short *first)
{
    unsigned short col, bands;
    int used, w;
    bands = 1; used = 0; if (first) *first = range->col0;
    for (col = range->col0; col <= range->col1; ++col) {
        w = column_width(a, col);
        if (!w) continue;
        if (used && used + w > width) {
            ++bands; used = 0;
            if (first && bands == band + 1) *first = col;
        }
        used += w;
        if (col == 0xffff) break;
    }
    return bands;
}

static unsigned short print_rows(AppState *a, int height)
{
    int rows = height / row_height(a);
    return (unsigned short)(rows < 1 ? 1 : rows);
}

unsigned short app_print_pages(AppState *a, unsigned short width, unsigned short height)
{
    SheetRange range;
    unsigned long rows, per_page, pages;
    if (width < 72 || height < 72) return 0;
    if (a->eps || a->chart_view) return 1;
    range = print_range(a);
    rows = (unsigned long)range.row1 - range.row0 + 1;
    per_page = print_rows(a, height);
    pages = ((rows + per_page - 1) / per_page) * print_bands(a, &range, width, 0, 0);
    return (unsigned short)(pages > 999 ? 999 : pages);
}

void app_print_page(AppState *a, const ChartPainter *p, unsigned short width,
                    unsigned short height, unsigned short page)
{
    SheetRange range;
    unsigned short row_bands, band, first, col, row, per_page, rows;
    int x, y, w, h, chart_height;
    if (!p || !p->fill || !p->line || !p->text || width < 72 || height < 72) return;
    if (a->eps) { paint_eps(a, p, width, height); return; }
    if (a->chart_view) {
        chart_height = (int)((unsigned long)width * 3 / 4);
        if (chart_height > (int)height) chart_height = height;
        if (!chart_from_sheet(&a->sheet, &a->graph.range, &a->chart))
            chart_draw(&a->chart, a->graph.kind, 0, 0, width, chart_height, p);
        if (p->font) p->font(p->context, a->font_id, a->point_size, 0);
        return;
    }
    range = print_range(a);
    per_page = print_rows(a, height);
    rows = (unsigned short)(range.row1 - range.row0 + 1);
    row_bands = (unsigned short)((rows + per_page - 1) / per_page);
    band = (unsigned short)(page / row_bands);
    print_bands(a, &range, width, band, &first);
    h = row_height(a);
    row = (unsigned short)(range.row0 + (page % row_bands) * per_page);
    for (y = 0; row <= range.row1 && y + h <= (int)height; ++row, y += h) {
        for (col = first, x = 0; col <= range.col1; ++col) {
            w = column_width(a, col);
            if (!w) continue;
            if (x && x + w > (int)width) break;
            if (w > (int)width - x) w = width - x;
            if (w >= 7) paint_cell(a, p, row, col, x, y, w, h, 0);
            x += w;
            if (col == 0xffff) break;
        }
        if (row == 0xffff) break;
    }
    if (p->font) p->font(p->context, a->font_id, a->point_size, 0);
}

void app_print_done(AppState *a, unsigned short pages)
{
    static const char done[] = "Gedruckt: ";
    char text[64];
    unsigned short n = 0, digits[5], count = 0;
    if (!pages) { app_status(a, "Nichts zu drucken."); app_redraw(a); return; }
    memcpy(text, done, sizeof(done) - 1); n = sizeof(done) - 1;
    do { digits[count++] = (unsigned short)(pages % 10); pages = (unsigned short)(pages / 10); } while (pages && count < 5);
    while (count) text[n++] = (char)('0' + digits[--count]);
    memcpy(text + n, " Seite(n) an den Drucker gegeben.", 34);
    app_status(a, text); app_redraw(a);
}
