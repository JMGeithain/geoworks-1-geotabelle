#include "wq1.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>

static Sheet a,b;
static Wq1Extras xa,xb;
static Wq1Work work;
static Wq1Report report;
static unsigned int checks;
static void check(int yes,const char *name)
{ checks++;if(!yes) { fprintf(stderr,"FAIL %s\n",name);exit(1); } }
static int read_file(void *p,unsigned char *b,unsigned short n)
{ return fread(b,1,n,(FILE *)p)!=n; }
static int write_file(void *p,const unsigned char *b,unsigned short n)
{ return fwrite(b,1,n,(FILE *)p)!=n; }
static int load(const char *name,Sheet *s,Wq1Extras *x)
{
    FILE *f=fopen(name,"rb");int e;
    if(!f) { perror(name);return WQ1_IO_ERROR; }
    e=wq1_load(read_file,f,s,x,&report,&work);fclose(f);return e;
}
static int save(const char *name,Sheet *s,Wq1Extras *x)
{
    FILE *f=fopen(name,"wb");int e;
    if(!f) { perror(name);return WQ1_IO_ERROR; }
    e=wq1_save(write_file,f,s,x,&report,&work);fclose(f);return e;
}
static void same_cells(Sheet *s,Sheet *t)
{
    unsigned short i;const SheetCell *c,*d;SheetValue u,v;
    check(s->count==t->count,"roundtrip cell count");
    for(i=0;i<SHEET_MAX_CELLS;i++) {
        c=sheet_cell_at(s,i);if(!c) continue;d=sheet_get(t,c->row,c->col);
        check(d!=0,"roundtrip coordinate");
        check(c->kind==d->kind,"roundtrip cell kind");
        if(c->kind==SHEET_CELL_TEXT) check(!strcmp(c->text,d->text),"roundtrip literal text");
        else {
            u=sheet_value(s,c->row,c->col);v=sheet_value(t,c->row,c->col);
            check(u.kind==v.kind,"roundtrip value kind");
            if(u.kind==SHEET_VALUE_NUMBER) check(fabs(u.number-v.number)<1e-9*(1+fabs(u.number)),"roundtrip numeric value");
            if(u.kind==SHEET_VALUE_ERROR) check(u.error==v.error,"roundtrip error");
        }
    }
}
static void formula_tests(void)
{
    static const char *f[]={"=A1+B1*2","=SUM(A1:B2,3)","=IF(A1>0,$B$1,C3)",
        "=-2^2","=2^-2","=MAX(A1:B2,MIN(2,3))","=ROUND(SQRT(4),2)",
        "=AND(TRUE,NOT(FALSE))","=AVERAGE(A1:B2)","=MOD(7,3)","=1E-20+1.25",0};
    unsigned char data[WQ1_FORMULA_MAX+32];unsigned short n,i;char text[129];SheetValue x,y;
    for(i=0;f[i];i++) {
        sheet_init(&a);sheet_set_number(&a,0,0,4);sheet_set_number(&a,0,1,7);
        sheet_set_number(&a,1,0,2);sheet_set_number(&a,1,1,5);
        check(!sheet_set(&a,3,3,f[i]),"set formula");x=sheet_value(&a,3,3);
        check(wq1_formula_encode(f[i],3,3,data,sizeof(data),&n,&work)==0,"encode formula");
        check(wq1_formula_decode(data,n,3,3,text,sizeof(text),&work)==0,"decode formula");
        check(!sheet_set(&a,3,3,text),"set decoded formula");y=sheet_value(&a,3,3);
        if(x.kind!=y.kind || x.kind!=SHEET_VALUE_NUMBER || fabs(x.number-y.number)>1e-12*(1+fabs(x.number))) {
            fprintf(stderr,"formula %s -> %s: %u/%g -> %u/%g\n",f[i],text,x.kind,x.number,y.kind,y.number);exit(1);
        }
        checks++;
    }
}
static void generated_tests(void)
{
    char longlabel[128];unsigned short i;int e;
    sheet_init(&a);wq1_extras_init(&xa);sheet_set_number(&a,100,100,0);
    sheet_set_text(&a,0,0,"Month");sheet_set_text(&a,1,0,"Jan");sheet_set_text(&a,2,0,"Feb");
    sheet_set_number(&a,1,1,125.5);sheet_set_number(&a,2,1,175.25);
    sheet_set(&a,3,1,"=SUM(B2:B3)");sheet_set(&a,4,1,"=AVERAGE(B2:B3)");
    sheet_set(&a,5,1,"=IF(B4>250,B4*1.1,0)");
    sheet_set(&a,6,1,"=AND(TRUE,NOT(FALSE))");sheet_set(&a,7,1,"=-2^2");
    sheet_set(&a,8,1,"=2^-2");sheet_set(&a,9,1,"=INT(-2.25)");sheet_set(&a,10,1,"=MOD(-7,3)");
    sheet_set_format(&a,1,1,SHEET_FMT_CURRENCY,2);sheet_set_format(&a,2,1,SHEET_FMT_CURRENCY,2);
    sheet_set_text(&a,1,2,"00123");sheet_set_text(&a,2,2,"=literal");
    for(i=0;i<127;i++) longlabel[i]='x';
    longlabel[127]=0;
    sheet_set_text(&a,3,2,longlabel);
    /* Create a hole before occupied slots: export must not use count as bound. */
    sheet_set_number(&a,20,20,99);sheet_set(&a,100,100,"");
    e=save("spreadsheet/wq1/tests/output/DEMO.WQ1",&a,&xa);check(!e,"save new WQ1");
    e=load("spreadsheet/wq1/tests/output/DEMO.WQ1",&b,&xb);check(!e,"load new WQ1");same_cells(&a,&b);
    check(sheet_get(&b,20,20)!=0,"export after sparse slot hole");
    check(sheet_get(&b,1,2)->kind==SHEET_CELL_TEXT,"numeric label is not numeric");
    check(strlen(sheet_get(&b,3,2)->text)==127,"maximum literal text");
    sheet_set(&a,6,1,"=UNKNOWN(1)");
    check(save("spreadsheet/wq1/tests/output/REJECTED.WQ1",&a,&xa)==WQ1_UNSUPPORTED,"unsupported new formula rejected");
}
typedef struct MemoryInput { const unsigned char *bytes; unsigned short length,position; } MemoryInput;
static int memory_read(void *context,unsigned char *bytes,unsigned short count)
{
    MemoryInput *in=(MemoryInput *)context;
    if(count>in->length-in->position) return 1;
    memcpy(bytes,in->bytes+in->position,count);in->position=(unsigned short)(in->position+count);return 0;
}
static int memory_load(const unsigned char *bytes,unsigned short size)
{
    MemoryInput in;in.bytes=bytes;in.length=size;in.position=0;
    return wq1_load(memory_read,&in,&b,&xb,&report,&work);
}
static void malformed_tests(void)
{
    static const unsigned char empty[]={0,0,2,0,0x20,0x51,1,0,0,0};
    unsigned char bytes[128];unsigned short i,j;
    check(memory_load(empty,sizeof(empty))==WQ1_OK,"empty valid WQ1");
    for(i=0;i<sizeof(empty);i++) check(memory_load(empty,i)!=WQ1_OK,"truncation rejected");
    memcpy(bytes,empty,sizeof(empty));bytes[4]=0x21;
    check(memory_load(bytes,sizeof(empty))==WQ1_BAD_FILE,"WQ2 not mistaken for WQ1");
    memcpy(bytes,empty,6);bytes[6]=15;bytes[7]=0;bytes[8]=7;bytes[9]=0;
    memset(bytes+10,0,7);bytes[15]='\'';bytes[16]=100;
    check(memory_load(bytes,17)==WQ1_BAD_FILE,"label length overflow rejected");
    bytes[6]=16;bytes[8]=255;bytes[9]=255;
    check(memory_load(bytes,17)==WQ1_LIMIT,"giant formula record rejected");
    srand(12857);
    for(i=0;i<1500;i++) {
        unsigned short n=(unsigned short)(rand()%100);
        memcpy(bytes,empty,6);
        for(j=6;j<(unsigned short)(6+n);j++) bytes[j]=(unsigned char)rand();
        memory_load(bytes,(unsigned short)(6+n));
    }
    checks+=1500;
}
/* GeoTabelle: labels are DOS code page 437 in the file, GEOS set in memory. */
static void charset_tests(void)
{
    FILE *f;unsigned char buf[4096];size_t n,i;int found=0;
    sheet_init(&a);memset(&xa,0,sizeof(xa));
    sheet_set_text(&a,1,2,"f\237r das Jahr \212\232\237\247");
    check(save("/tmp/umlaut.wq1",&a,&xa)==WQ1_OK,"umlaut export");
    f=fopen("/tmp/umlaut.wq1","rb");n=fread(buf,1,sizeof(buf),f);fclose(f);
    for(i=0;i+3<n;i++) if(buf[i]=='f' && buf[i+1]==0x81 && buf[i+2]=='r') found=1;
    check(found,"umlaut stored as code page 437");
    check(load("/tmp/umlaut.wq1",&b,&xb)==WQ1_OK,"umlaut import");
    check(!strcmp(sheet_get(&b,1,2)->text,"f\237r das Jahr \212\232\237\247"),"umlaut roundtrip");
}

int main(int argc,char **argv)
{
    int i,e;char path[512];unsigned short unsupported;
    charset_tests();
    formula_tests();generated_tests();malformed_tests();
    for(i=1;i<argc;i++) {
        e=load(argv[i],&a,&xa);
        if(e) { fprintf(stderr,"import %s error %d at record %x, row %u col %u\n",argv[i],e,report.last_record,report.last_row,report.last_col);return 1; }
        unsupported=report.external_formulas;
        printf("input=%s cells=%u formulas=%u external=%u styles_lost=%u ignored=%u\n",argv[i],a.count,report.formulas,unsupported,report.lost_styles,report.ignored_records);
        sprintf(path,"spreadsheet/wq1/tests/output/ROUND%d.WQ1",i);
        e=save(path,&a,&xa);
        if(e) { fprintf(stderr,"export %s error %d row %u col %u\n",argv[i],e,report.last_row,report.last_col);return 1; }
        check(!load(path,&b,&xb),"load real roundtrip");same_cells(&a,&b);
        check(xa.count==xb.count,"raw unsupported formula count");
        check(xa.used==xb.used && !memcmp(xa.bytes,xb.bytes,xa.used),"raw unsupported formulas byte-identical");
    }
    printf("PASS %u checks\n",checks);return 0;
}
