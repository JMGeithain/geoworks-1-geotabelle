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
