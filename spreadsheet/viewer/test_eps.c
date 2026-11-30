#include "eps.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static EpsDocument document;
static EpsWork work;
static EpsReport report;
static unsigned int checks;
static unsigned long lines, fills, labels;
static unsigned short font_size = 12;
static unsigned short native_font_id, native_style;
static int enforce_clip;
static FILE *svg;
static void check(int yes, const char *name)
{ ++checks; if (!yes) { fprintf(stderr,"FAIL %s\n",name); exit(1); } }
static int file_read(void *stream, unsigned char *bytes, unsigned short count)
{ return fread(bytes,1,count,(FILE *)stream)!=count; }
static const char *color(unsigned short n)
{
    static const char *colors[16]={"#000000","#0000aa","#00aa00","#00aaaa","#aa0000","#aa00aa","#aa5500","#aaaaaa","#555555","#5555ff","#55ff55","#55ffff","#ff5555","#ff55ff","#ffff55","#ffffff"};
    return colors[n&15];
}
static void line(void *context,int x0,int y0,int x1,int y1,unsigned short c)
{
    (void)context;++lines;
    if(enforce_clip) check(x0>=0 && x0<200 && y0>=0 && y0<200 && x1>=0 && x1<200 && y1>=0 && y1<200,"stroke clipped to viewport");
    if(svg) fprintf(svg,"<path d=\"M%d %dL%d %d\" fill=\"none\" stroke=\"%s\"/>\n",x0,y0,x1,y1,color(c));
}
static void fill(void *context,int left,int top,int right,int bottom,unsigned short c)
{
    (void)context;++fills;
    check(left<=right && top<=bottom,"ordered fill rectangle");
    if(enforce_clip) check(left>=0 && top>=0 && right<200 && bottom<200,"fill clipped to viewport");
    if(svg) fprintf(svg,"<rect x=\"%d\" y=\"%d\" width=\"%d\" height=\"%d\" fill=\"%s\"/>\n",left,top,right-left+1,bottom-top+1,color(c));
}
static void text(void *context,int x,int y,const char *s,unsigned short c)
{
    (void)context;++labels;
    if(svg) {
        fprintf(svg,"<text x=\"%d\" y=\"%d\" font-family=\"Arial,sans-serif\" font-size=\"%u\" fill=\"%s\">",x,y+font_size*3/4,font_size,color(c));
        while(*s) {if(*s=='&') fputs("&amp;",svg);else if(*s=='<') fputs("&lt;",svg);else if(*s=='>') fputs("&gt;",svg);else fputc(*s,svg);++s;}
        fputs("</text>\n",svg);
    }
}
static void font(void *context,unsigned short id,unsigned short size,unsigned short attributes)
{ (void)context;(void)id;(void)attributes;font_size=size; }
static int measure(void *context,const char *s)
{ (void)context;return (int)(strlen(s)*font_size*0.52); }
static void native_font(void *context,unsigned short id,unsigned short size,unsigned short attributes)
{ (void)context;native_font_id=id;native_style=attributes;font_size=size; }
static int load_file(const char *path)
{
    FILE *file=fopen(path,"rb");int status;
    if(!file) {perror(path);return EPS_IO_ERROR;}
    status=eps_load(file_read,file,&document,&report,&work);fclose(file);return status;
}
typedef struct Memory { const unsigned char *data; unsigned short count,position; } Memory;
static int memory_read(void *context,unsigned char *bytes,unsigned short count)
{
    Memory *memory=(Memory *)context;
    if(count>memory->count-memory->position) return 1;
    memcpy(bytes,memory->data+memory->position,count);memory->position=(unsigned short)(memory->position+count);return 0;
}
static int load_string(const char *s)
{
    Memory memory;memory.data=(const unsigned char *)s;memory.count=(unsigned short)strlen(s);memory.position=0;
    return eps_load(memory_read,&memory,&document,&report,&work);
}
static void synthetic(void)
{
    ChartPainter base;EpsPainter painter;unsigned short style,i;
    static char capacity[16000];
    static const char *header="%!PS-Adobe-2.0\n%%Creator: BGI\n%%BoundingBox: 0 0 100 100\n%%EndProlog\n";
    static const char *valid="%!PS-Adobe-2.0 EPSF-1.2\n%%Creator: BGI\n%%BoundingBox: 0 0 100 100\n%%EndProlog\n/bgiMono false def /bgiRes 0 def 1 4 CO 1 FP OP 10 10 MT 90 10 LT 90 90 LT 10 90 LT 2 CL 20 20 MT 0 12 12 DF 15 ST (A\\(B\\)\\045)0 0 0 2 SH showpage restore\n";
    static const char *unsupported="%!PS-Adobe-2.0\n%%Creator: BGI\n%%BoundingBox: 0 0 100 100\n%%EndProlog\n1 2 3 4 curveto showpage restore\n";
    static const char *dash="%!PS-Adobe-2.0\n%%Creator: BGI\n%%BoundingBox: 0 0 100 100\n%%EndProlog\n[2 3]0 SD showpage restore\n";
    static const char *bad_stack="%!PS-Adobe-2.0\n%%Creator: BGI\n%%BoundingBox: 0 0 100 100\n%%EndProlog\n10 MT showpage restore\n";
    static const char *truncated="%!PS-Adobe-2.0\n%%Creator: BGI\n%%BoundingBox: 0 0 100 100\n%%EndProlog\n(text";
    static const char *features="%!PS-Adobe-2.0\n%%Creator: BGI\n%%BoundingBox: 0 0 100 100\n%%EndProlog\n/bgiMono false def /bgiRes 0 def /bgiOrient 0 def 1 FP 2 4 CO []0 SD 3 LW 10 10 90 90 SC 2 3 TR NP 0 0 MT 50 0 LT 50 50 LT CP DO OP 50 50 10 20 0 180 DOARC 2 CL 40 40 5 10 FE 20 20 80 80 DB 100 100 500 500 TB -30 50 130 50 DL 0 0 2000 2000 TW 0.5 SG 1 FP OP 20 20 MT 30 20 LT 30 30 LT 3 CL 20 20 MT 4 12 10 DF 15 ST (Styled)0 0 1 2 SH showpage restore\n";
    static const char *rotation="%!PS-Adobe-2.0\n%%Creator: BGI\n%%BoundingBox: 0 0 100 100\n%%EndProlog\n0 0 MT 15 ST (R)0 1 0 0 SH showpage restore\n";
    static const char *pattern="%!PS-Adobe-2.0\n%%Creator: BGI\n%%BoundingBox: 0 0 100 100\n%%EndProlog\n/bgiRes 1 def 2 FP OP showpage restore\n";
    memset(&base,0,sizeof(base));base.line=line;base.fill=fill;base.text=text;base.font=native_font;
    painter.base=&base;painter.font=0;painter.measure=measure;
    check(load_string(valid)==EPS_OK,"valid vector body");
    check(document.commands==2 && report.paths==1 && report.labels==1,"path and text commands");
    check(!strcmp(document.text,"A(B)%"),"PostScript escaped string and octal");
    check(document.command[0].color==1 && document.command[0].fill_color==4,"BGI palette and colored outline");
    check(eps_draw(&document,0,0,200,200,&painter,&report,&work)==EPS_OK,"native font fallback renders");
    check(native_font_id==0x1200 && native_style==0,"BGI Helvetica maps to native Sans");
    base.font=0;painter.measure=0;report.warnings=0;
    check(eps_draw(&document,0,0,200,200,&painter,&report,&work)==EPS_OK && (report.warnings&EPS_WARN_FONT_METRICS),"unstyled painter reports font approximation");
    base.font=native_font;painter.measure=measure;
    check(eps_geos_font(10,&style)==0x1a00 && style==3,"Courier boldoblique maps Mono bolditalic");
    check(eps_geos_font(31,&style)==0x1000 && style==2,"Times italic maps Roman italic");
    check(load_string(unsupported)==EPS_UNSUPPORTED && !strcmp(report.operator_name,"curveto"),"unsupported operator is explicit");
    check(load_string(dash)==EPS_UNSUPPORTED && !strcmp(report.operator_name,"SD"),"unsupported dash is explicit");
    check(load_string(bad_stack)==EPS_BAD_FILE,"operand underflow");
    check(load_string(truncated)==EPS_IO_ERROR,"truncated string");
    check(load_string(rotation)==EPS_UNSUPPORTED && !strcmp(report.operator_name,"SH"),"rotated text rejected explicitly");
    check(load_string(pattern)==EPS_UNSUPPORTED && !strcmp(report.operator_name,"OP"),"monochrome fill pattern rejected explicitly");
    check(load_string("%!PS-Adobe-2.0\n%%Creator: Other\n%%BoundingBox: 0 0 100 100\n%%EndProlog\nshowpage restore\n")==EPS_BAD_FILE,"foreign PostScript rejected");
    check(load_string("%!PS-Adobe-2.0\n%%Creator: BGI\n%%BoundingBox: 100 0 0 100\n%%EndProlog\nshowpage restore\n")==EPS_BAD_FILE,"reversed BoundingBox rejected");
    check(load_string("%!PS-Adobe-2.0\n%%Creator: BGI\n%%BoundingBox: 0 0 100 100\n%%EndProlog\n2000 0 MT showpage restore\n")==EPS_LIMIT,"coordinate capacity rejected");
    check(load_string("%!PS-Adobe-2.0\n%%Creator: BGI\n%%BoundingBox: 0 0 100 100\n%%EndProlog\n0 0 20 20 0 -21720 SA showpage restore\n")==EPS_UNSUPPORTED,"oversized arc rejected");
    check(load_string(features)==EPS_OK,"all supported geometry and style operators");
    enforce_clip=1;check(eps_draw(&document,0,0,200,200,&painter,&report,&work)==EPS_OK,"geometry clip and style rendering");enforce_clip=0;
    check(native_font_id==0x1a00 && native_style==7,"native Mono bolditalic underline");
    check(eps_draw(&document,0,0,0,200,&painter,&report,&work)==EPS_BAD_ARGUMENT,"invalid viewport rejected");
    document.command[0].count=EPS_PATH_MAX+1;
    check(eps_draw(&document,0,0,200,200,&painter,&report,&work)==EPS_BAD_ARGUMENT,"corrupt command rejected");
    strcpy(capacity,header);
    for(i=0;i<EPS_MAX_COMMANDS+1;++i) strcat(capacity,"0 0 1 1 DL ");
    strcat(capacity,"showpage restore\n");
    check(load_string(capacity)==EPS_LIMIT,"command capacity rejected");
    strcpy(capacity,header);strcat(capacity,"OP 0 0 MT ");
    for(i=0;i<EPS_PATH_MAX;++i) strcat(capacity,"1 1 LT ");
    strcat(capacity,"2 CL showpage restore\n");
    check(load_string(capacity)==EPS_LIMIT,"path capacity rejected");
    strcpy(capacity,header);strcat(capacity,"(");
    for(i=0;i<EPS_STRING_MAX+1;++i) strcat(capacity,"x");
    strcat(capacity,")0 0 0 0 SH showpage restore\n");
    check(load_string(capacity)==EPS_LIMIT,"string capacity rejected");
}
int main(int argc,char **argv)
{
    ChartPainter base;EpsPainter painter;int i,status;char path[512];
    memset(&base,0,sizeof(base));base.line=line;base.fill=fill;base.text=text;
    painter.base=&base;painter.font=font;painter.measure=measure;
    synthetic();
    for(i=1;i<argc;++i) {
        status=load_file(argv[i]);
        if(status) {fprintf(stderr,"%s: status%d %s at %lu line%lu operator%s\n",argv[i],status,eps_status_text(status),report.position,report.line,report.operator_name);return 1;}
        printf("%s commands=%u points=%u text_bytes=%u paths=%u labels=%u arcs=%u operators=%u warnings=%u\n",argv[i],document.commands,document.points,document.text_used,report.paths,report.labels,report.arcs,report.operators,report.warnings);
        sprintf(path,"spreadsheet/viewer/tests/render%d.svg",i);
        svg=fopen(path,"wb");if(!svg) {perror(path);return 1;}
        fputs("<svg xmlns=\"http://www.w3.org/2000/svg\" width=\"920\" height=\"690\" viewBox=\"0 0 920 690\">\n",svg);
        lines=fills=labels=0;
        check(eps_draw(&document,0,0,920,690,&painter,&report,&work)==EPS_OK,"real EPS renders");
        fputs("</svg>\n",svg);fclose(svg);svg=0;
        check(lines>0 && fills>1 && labels==report.labels,"rendered geometry and all text");
        printf("render lines=%lu scanline_fills=%lu labels=%lu warnings=%u\n",lines,fills,labels,report.warnings);
    }
    printf("PASS %u checks; sizeof(EpsDocument)=%lu sizeof(EpsWork)=%lu\n",checks,(unsigned long)sizeof(document),(unsigned long)sizeof(work));return 0;
}
