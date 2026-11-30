/* GeoTabelle: German example workbook BEISPIEL.GSS (text in GEOS charset). */
#include "../app/app.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static AppState app;
static void *allocate(void *c,unsigned short n) { (void)c; return malloc(n); }
static void release(void *c,void *p) { (void)c; free(p); }
static int write_file(void *f,const unsigned char *p,unsigned short n)
{ return fwrite(p,1,n,(FILE*)f)!=n; }
int main(int argc,char **argv)
{
    AppHost host;
    SheetAppearance style;
    unsigned short row,col;
    FILE *file;
    int result;
    static const char *values[9][5]={
        {"Monat","Umsatz","Kosten","Gewinn","Marge"},
        {"Januar","1200","800","=B2-C2","=D2/B2"},
        {"Februar","1600","1000","=B3-C3","=D3/B3"},
        {"M\212rz","1900","1100","=B4-C4","=D4/B4"},
        {"April","1700","950","=B5-C5","=D5/B5"},
        {"Mai","2200","1200","=B6-C6","=D6/B6"},
        {"Juni","2400","1300","=B7-C7","=D7/B7"},
        {"Summe","=SUM(B2:B7)","=SUM(C2:C7)","=SUM(D2:D7)","=D8/B8"},
        {"Mittelwert","=AVERAGE(B2:B7)","=AVERAGE(C2:C7)","=AVERAGE(D2:D7)","=AVERAGE(E2:E7)"}
    };
    memset(&host,0,sizeof(host)); host.allocate=allocate; host.release=release;
    app_init(&app,&host); app.font_id=0x1200; app.point_size=12;
    for(row=0;row<9;++row) for(col=0;col<5;++col) {
        if(sheet_set(&app.sheet,row,col,values[row][col])) return 1;
        sheet_default_appearance(&style); style.font_id=0x1200; style.point_size=12;
        if(!row) { style.flags=1; style.foreground=15; style.background=1; style.alignment=2; }
        else if(row>=7) { style.flags=row==7?1:2; style.background=row==7?7:15; if(col==3) style.foreground=2; }
        else if(col==3) { style.foreground=2; style.flags=1; }
        else if(col==4) style.foreground=4;
        if(sheet_set_appearance(&app.sheet,row,col,&style)) return 1;
        if(row && col) sheet_set_format(&app.sheet,row,col,
            (unsigned char)(col==4?SHEET_FMT_PERCENT:SHEET_FMT_CURRENCY),(unsigned char)(col==4?1:(row==8?2:0)));
    }
    app.layout.widths[0]=11; app.layout.widths[4]=10;
    app.graph.enabled=1; app.graph.kind=CHART_COLUMN;
    app.graph.range.row0=app.graph.range.col0=0;
    app.graph.range.row1=6; app.graph.range.col1=3;
    file=fopen(argc>1?argv[1]:"BEISPIEL.GSS","wb"); if(!file) return 1;
    result=app_save_stream(&app,write_file,file,APP_FORMAT_NATIVE);
    if(fclose(file)) result=1;
    app_dispose(&app);
    printf("BEISPIEL native v2 workbook: %s\n",result?"FAILED":"created");
    return result?1:0;
}
