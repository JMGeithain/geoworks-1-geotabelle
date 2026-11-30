#include "app.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct Stream { unsigned char bytes[60000]; unsigned long size,pos; } Stream;
static AppState a,b;
static Stream stream,legacy;
static int checks,failures,live,writes;
#define CHECK(x) do { ++checks; if(!(x)) { ++failures; fprintf(stderr,"line%d: %s\n",__LINE__,#x); } } while(0)
static void *alloc(void *c,unsigned short n) { void *p; (void)c; p=malloc(n); if(p) ++live; return p; }
static void release(void *c,void *p) { (void)c; if(p) { --live; free(p); } }
static int readmem(void *c,unsigned char *p,unsigned short n)
{ Stream*s=(Stream*)c; if(s->pos+n>s->size) return 1; memcpy(p,s->bytes+s->pos,n); s->pos+=n; return 0; }
static int writemem(void*c,const unsigned char*p,unsigned short n)
{ Stream*s=(Stream*)c; ++writes; if(s->pos+n>sizeof(s->bytes)) return 1; memcpy(s->bytes+s->pos,p,n); s->pos+=n; if(s->pos>s->size) s->size=s->pos; return 0; }
static int readfile(void*c,unsigned char*p,unsigned short n) { return fread(p,1,n,(FILE*)c)!=n; }
int main(void)
{
    AppHost host;
    const SheetCell *cell;
    SheetAppearance style;
    Wq1Layout layout;
    SheetChartSettings graph;
    FILE *f;
    unsigned long saved_size;
    memset(&host,0,sizeof(host)); host.allocate=alloc; host.release=release;
    app_init(&a,&host); app_init(&b,&host);
    CHECK(sheet_set(&a.sheet,0,0,"Month")==0);
    CHECK(sheet_set(&a.sheet,0,1,"Sales")==0);
    CHECK(sheet_set(&a.sheet,1,0,"Jan")==0);
    CHECK(sheet_set(&a.sheet,1,1,"125.5")==0);
    CHECK(sheet_set(&a.sheet,2,0,"Feb")==0);
    CHECK(sheet_set(&a.sheet,2,1,"=B2*2")==0);
    sheet_default_appearance(&style); style.font_id=0x1200; style.point_size=18;
    style.flags=5; style.alignment=2; style.foreground=4; style.background=14; style.border=15;
    CHECK(sheet_set_appearance(&a.sheet,1,1,&style)==0);
    a.layout.widths[0]=16; a.layout.widths[1]=12; a.layout.hidden[1]=1;
    a.font_id=0x1200; a.point_size=18; a.borders=0;
    CHECK(app_set_range(&a,"A1:B3")==0);
    CHECK(app_graph(&a,CHART_STACKED_COLUMN)==0);
    app_set_page(&a,612,792,36,36,36,36);
    CHECK(app_set_range(&a,"A1:K60")==0);
    CHECK(app_copy_width(&a)==540 && app_copy_height(&a)==720);
    CHECK(app_save_stream(&a,writemem,&stream,APP_FORMAT_NATIVE)==0);
    CHECK(stream.bytes[8]==2);
    stream.pos=0;
    CHECK(app_load_stream(&b,readmem,&stream)==0);
    cell=sheet_get(&b.sheet,1,1);
    CHECK(cell && memcmp(&cell->appearance,&style,sizeof(style))==0);
    CHECK(b.layout.widths[0]==16 && b.layout.widths[1]==12 && b.layout.hidden[1]==1);
    CHECK(b.font_id==0x1200 && b.point_size==18 && b.borders==0);
    CHECK(b.graph.kind==CHART_STACKED_COLUMN && b.graph.enabled);
    CHECK(b.graph.page_width==612 && b.graph.margin_top==36);
    CHECK(b.graph.page_height==792 && b.graph.margin_right==36);
    CHECK(sheet_get(&b.sheet,2,1) && sheet_get(&b.sheet,2,1)->number==251.0);
    a.graph.kind=CHART_COLUMN; /* An authentic v1 chart-kind subset. */
    CHECK(native_sheet_save(writemem,&legacy,&a.sheet,&a.extras,&a.graph)==0);
    legacy.pos=0; memset(&graph,0,sizeof(graph));
    CHECK(native_sheet_load_ex(readmem,&legacy,&b.sheet,&b.extras,&graph,&layout)==0);
    CHECK(layout.default_width==9 && layout.widths[0]==0 && graph.point_size==0);
    stream.bytes[638+20]=4; stream.pos=0;
    CHECK(app_load_stream(&b,readmem,&stream)!=0);
    CHECK(sheet_get(&b.sheet,2,1) && !strcmp(sheet_get(&b.sheet,2,1)->text,"=B2*2"));
    stream.bytes[638+20]=0;
    saved_size=stream.size; stream.pos=0; stream.size=30;
    CHECK(app_load_stream(&b,readmem,&stream)!=0);
    CHECK(sheet_get(&b.sheet,2,1) && !strcmp(sheet_get(&b.sheet,2,1)->text,"=B2*2"));
    stream.size=saved_size;
    f=fopen("pm-backport/target-original/GWSVGA/DOCUMENT/QUATTRO/BUDGET.EPS","rb");
    CHECK(f!=0);
    if(f) {
        CHECK(app_load_stream(&b,readfile,f)==0); fclose(f);
        CHECK(b.eps!=0 && b.eps->commands>0 && b.eps_work!=0);
        CHECK(!app_input_enabled(&b)); writes=0;
        CHECK(app_prepare_save(&b,APP_FORMAT_NATIVE)==WQ1_UNSUPPORTED);
        CHECK(app_save_stream(&b,writemem,&stream,APP_FORMAT_NATIVE)==WQ1_UNSUPPORTED && writes==0);
        app_character(&b,'7'); CHECK(!b.editing && !b.sheet.count);
        CHECK(app_command(&b,2)!=0 && !b.sheet.count);
        app_new(&b); CHECK(!b.eps && app_input_enabled(&b));
    }
    app_dispose(&a); app_dispose(&b); CHECK(live==0);
    printf("%d checks, %d failures\n",checks,failures);
    return failures?1:0;
}
