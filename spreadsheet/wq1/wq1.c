#include "wq1.h"
#include <string.h>
#include <float.h>

static const unsigned char default_window[38]={
    0,0,0,0,0x71,0,9,0,6,0,20,0,0,0,0,0,0,0,0,0,
    0,0,0,0,4,0,1,0,72,0,0,0,20,0,0,0,1,0};
static const unsigned char default_margins[10]={0,0xff,0,0xd4,0,0,0,0,0xc0,0xf4};

static unsigned short get16(const unsigned char *p)
{ return (unsigned short)(p[0] | ((unsigned short)p[1]<<8)); }
static void put16(unsigned char *p,unsigned short x)
{ p[0]=(unsigned char)x;p[1]=(unsigned char)(x>>8); }
/* GeoTabelle: character sets. Quattro Pro for DOS stores labels in the DOS
 * code page 437, Lotus 1-2-3 in LICS (accented letters as in ISO 8859-1);
 * GEOS 1.x uses its own set (upper half as Mac Roman). Tables for 80h..FFh,
 * generated from Python's cp437, latin-1 and mac_roman codecs; characters
 * without a counterpart become '?'. */
static const unsigned char dos437_to_geos[128]={
    0x82,0x9f,0x8e,0x89,0x8a,0x88,0x8c,0x8d,0x90,0x91,0x8f,0x95,0x94,0x93,0x80,0x81,
    0x83,0xbe,0xae,0x99,0x9a,0x98,0x9e,0x9d,0xd8,0x85,0x86,0xa2,0xa3,0xb4,0x3f,0xc4,
    0x87,0x92,0x97,0x9c,0x96,0x84,0xbb,0xbc,0xc0,0x3f,0xc2,0x3f,0x3f,0xc1,0xc7,0xc8,
    0x3f,0x3f,0x3f,0x3f,0x3f,0x3f,0x3f,0x3f,0x3f,0x3f,0x3f,0x3f,0x3f,0x3f,0x3f,0x3f,
    0x3f,0x3f,0x3f,0x3f,0x3f,0x3f,0x3f,0x3f,0x3f,0x3f,0x3f,0x3f,0x3f,0x3f,0x3f,0x3f,
    0x3f,0x3f,0x3f,0x3f,0x3f,0x3f,0x3f,0x3f,0x3f,0x3f,0x3f,0x3f,0x3f,0x3f,0x3f,0x3f,
    0x3f,0xa7,0x3f,0xb9,0x3f,0x3f,0xb5,0x3f,0x3f,0x3f,0xbd,0x3f,0xb0,0x3f,0x3f,0x3f,
    0x3f,0xb1,0xb3,0xb2,0x3f,0x3f,0xd6,0xc5,0xa1,0x3f,0xe1,0xc3,0x3f,0x3f,0x3f,0xca};
static const unsigned char geos_to_dos437[128]={
    0x8e,0x8f,0x80,0x90,0xa5,0x99,0x9a,0xa0,0x85,0x83,0x84,0x3f,0x86,0x87,0x82,0x8a,
    0x88,0x89,0xa1,0x8d,0x8c,0x8b,0xa4,0xa2,0x95,0x93,0x94,0x3f,0xa3,0x97,0x96,0x81,
    0x3f,0xf8,0x9b,0x9c,0x3f,0x3f,0x3f,0xe1,0x3f,0x3f,0x3f,0x3f,0x3f,0x3f,0x92,0x3f,
    0xec,0xf1,0xf3,0xf2,0x9d,0xe6,0x3f,0x3f,0x3f,0xe3,0x3f,0xa6,0xa7,0xea,0x91,0x3f,
    0xa8,0xad,0xaa,0xfb,0x9f,0xf7,0x3f,0xae,0xaf,0x3f,0xff,0x3f,0x3f,0x3f,0x3f,0x3f,
    0x3f,0x3f,0x3f,0x3f,0x3f,0x3f,0xf6,0x3f,0x98,0x3f,0x3f,0x3f,0x3f,0x3f,0x3f,0x3f,
    0x3f,0xfa,0x3f,0x3f,0x3f,0x3f,0x3f,0x3f,0x3f,0x3f,0x3f,0x3f,0x3f,0x3f,0x3f,0x3f,
    0x3f,0x3f,0x3f,0x3f,0x3f,0x3f,0x3f,0x3f,0x3f,0x3f,0x3f,0x3f,0x3f,0x3f,0x3f,0x3f};
static const unsigned char lics_to_geos[128]={
    0x3f,0x3f,0x3f,0x3f,0x3f,0x3f,0x3f,0x3f,0x3f,0x3f,0x3f,0x3f,0x3f,0x3f,0x3f,0x3f,
    0x3f,0x3f,0x3f,0x3f,0x3f,0x3f,0x3f,0x3f,0x3f,0x3f,0x3f,0x3f,0x3f,0x3f,0x3f,0x3f,
    0xca,0xc1,0xa2,0xa3,0x3f,0xb4,0x3f,0xa4,0xac,0xa9,0xbb,0xc7,0xc2,0x3f,0xa8,0xf8,
    0xa1,0xb1,0x3f,0x3f,0xab,0xb5,0xa6,0xe1,0xfc,0x3f,0xbc,0xc8,0x3f,0x3f,0x3f,0xc0,
    0xcb,0xe7,0xe5,0xcc,0x80,0x81,0xae,0x82,0xe9,0x83,0xe6,0xe8,0xed,0xea,0xeb,0xec,
    0x3f,0x84,0xf1,0xee,0xef,0xcd,0x85,0x3f,0xaf,0xf4,0xf2,0xf3,0x86,0x3f,0x3f,0xa7,
    0x88,0x87,0x89,0x8b,0x8a,0x8c,0xbe,0x8d,0x8f,0x8e,0x90,0x91,0x93,0x92,0x94,0x95,
    0x3f,0x96,0x98,0x97,0x99,0x9b,0x9a,0xd6,0xbf,0x9d,0x9c,0x9e,0x9f,0x3f,0x3f,0xd8};

static void convert_text(char *text,const unsigned char *table)
{
    unsigned char *p;
    for(p=(unsigned char *)text;*p;++p) if(*p>=0x80) *p=table[*p-0x80];
}

static double get_double(const unsigned char *p)
{
    double x;unsigned short one=1;unsigned char bytes[8];int i;
    if(*(unsigned char *)&one) memcpy(&x,p,8);
    else { for(i=0;i<8;i++) bytes[i]=p[7-i];memcpy(&x,bytes,8); }
    return x;
}
static void put_double(unsigned char *p,double x)
{
    unsigned short one=1;unsigned char bytes[8];int i;memcpy(bytes,&x,8);
    for(i=0;i<8;i++) p[i]=bytes[*(unsigned char *)&one ? i : 7-i];
}
static int finite_number(double x)
{ return x==x && x<=DBL_MAX && x>= -DBL_MAX; }
void wq1_extras_init(Wq1Extras *e) { e->count=0;e->used=0; }
void wq1_layout_init(Wq1Layout *layout)
{
    memset(layout,0,sizeof(*layout));
    memcpy(layout->window,default_window,sizeof(default_window));
    memcpy(layout->margins,default_margins,sizeof(default_margins));
    layout->default_width=9;layout->default_alignment='\'';
}
static unsigned char alignment(unsigned char raw)
{
    if(raw=='\\') return 1;
    if(raw=='^') return 2;
    if(raw=='"') return 3;
    return 0;
}
static unsigned char label_alignment(unsigned char align)
{
    if(align==1) return '\\';
    if(align==2) return '^';
    if(align==3) return '"';
    return '\'';
}
const char *wq1_status_text(int status)
{
    switch(status) {
    case WQ1_OK:return "Success";case WQ1_IO_ERROR:return "Short read or write";
    case WQ1_BAD_FILE:return "Malformed or unsupported file structure";
    case WQ1_LIMIT:return "Workbook or formula capacity exceeded";
    case WQ1_UNSUPPORTED:return "Unsupported formula or Quattro feature";
    case WQ1_BAD_VALUE:return "Numeric error cannot be exported";
    default:return "Unknown WQ1 error";
    }
}
static void decode_format(Sheet *s,unsigned short row,unsigned short col,unsigned char b,Wq1Report *r)
{
    unsigned char f=SHEET_FMT_GENERAL,d=(unsigned char)(b&15),kind=(unsigned char)((b>>4)&7);
    if(d>10) d=10;
    switch(kind) {
    case 0:case 4:f=SHEET_FMT_FIXED;break;
    case 1:f=SHEET_FMT_SCIENTIFIC;break;
    case 2:f=SHEET_FMT_CURRENCY;break;
    case 3:f=SHEET_FMT_PERCENT;break;
    case 7:if((b&15)!=1 && b!=255) r->lost_styles++;break;
    default:r->lost_styles++;break;
    }
    sheet_set_format(s,row,col,f,d);
}
static unsigned char encode_format(const SheetCell *c)
{
    unsigned char n=(unsigned char)(c->decimals>10 ? 10 : c->decimals);
    switch(c->format) {
    case SHEET_FMT_FIXED:return n;
    case SHEET_FMT_SCIENTIFIC:return (unsigned char)(16|n);
    case SHEET_FMT_CURRENCY:return (unsigned char)(32|n);
    case SHEET_FMT_PERCENT:return (unsigned char)(48|n);
    default:return 0x71;
    }
}
static int record_header(Wq1Write fn,void *stream,unsigned short type,unsigned short size,Wq1Report *r)
{
    unsigned char b[4];put16(b,type);put16(b+2,size);
    if(fn(stream,b,4)) return WQ1_IO_ERROR;
    r->position+=4;r->records++;r->last_record=type;return WQ1_OK;
}
static int write_record(Wq1Write fn,void *stream,unsigned short type,const unsigned char *b,unsigned short size,Wq1Report *r)
{
    int e=record_header(fn,stream,type,size,r);if(e) return e;
    if(size && fn(stream,b,size)) return WQ1_IO_ERROR;
    r->position+=size;return WQ1_OK;
}
static int keep_raw(Wq1Extras *e,unsigned short row,unsigned short col,const unsigned char *b,unsigned short n)
{
    Wq1RawFormula *f;
    if(!e || e->count>=WQ1_RAW_MAX || n>WQ1_RAW_POOL-e->used) return WQ1_LIMIT;
    f=&e->raw[e->count++];f->row=row;f->col=col;f->offset=e->used;f->length=n;
    memcpy(e->bytes+e->used,b,n);e->used=(unsigned short)(e->used+n);return WQ1_OK;
}
static const Wq1RawFormula *find_raw(const Wq1Extras *e,unsigned short row,unsigned short col)
{
    unsigned short i;if(!e) return 0;
    for(i=0;i<e->count;i++) if(e->raw[i].row==row && e->raw[i].col==col) return &e->raw[i];
    return 0;
}

int wq1_load_ex(Wq1Read fn,void *stream,Sheet *s,Wq1Extras *extras,Wq1Layout *layout,Wq1Report *r,Wq1Work *w)
{
    unsigned char h[4],skip[128],zero_widths[32],hidden_columns[32],cell_format;
    unsigned short type,n,row,col,text_len,remain,take,index;
    char text[SHEET_TEXT_MAX+2];
    int result,engine_result,bof=0,lotus=0;double value;SheetAppearance appearance;
    const unsigned char *terminator;
    memset(r,0,sizeof(*r));sheet_init(s);if(extras) wq1_extras_init(extras);
    if(layout) { wq1_layout_init(layout);memset(zero_widths,0,32);memset(hidden_columns,0,32); }
    if(sizeof(double)!=8) return r->status=WQ1_UNSUPPORTED;
    for(;;) {
        if(fn(stream,h,4)) return r->status=WQ1_IO_ERROR;
        type=get16(h);n=get16(h+2);r->position+=4;r->records++;r->last_record=type;
        if(!bof) {
            if(type!=0 || n!=2 || fn(stream,w->record,2)) return r->status=WQ1_BAD_FILE;
            if(get16(w->record)==0x0406) lotus=1;
            else if(get16(w->record)!=0x5120) return r->status=WQ1_BAD_FILE;
            r->position+=2;bof=1;continue;
        }
        if(type==1) { if(n) return r->status=WQ1_BAD_FILE; s->modified=0;return r->status=WQ1_OK; }
        if(type==0) return r->status=WQ1_BAD_FILE;
        if(layout && (type==7 || type==8 || type==0x28 || type==0x29 || type==0x64)) {
            unsigned short expected=type==7 ? 38 : (type==8 ? 3 : (type==0x28 ? 10 : (type==0x29 ? 1 : 32)));
            /* GeoCalc exportHeader.asm explicitly notes that Lotus WINDOW1
             * is documented as31 bytes while its own writer emits32. */
            if(n!=expected && !(lotus && type==7 && (n==31 || n==32))) return r->status=WQ1_BAD_FILE;
            if(fn(stream,w->record,n)) return r->status=WQ1_IO_ERROR;
            r->position+=n;
            if(type==7) {
                memcpy(layout->window,w->record,n);layout->default_width=get16(w->record+6);
            } else if(type==8) {
                col=get16(w->record);if(col>=256) return r->status=WQ1_UNSUPPORTED;
                layout->widths[col]=w->record[2];
                if(!w->record[2]) zero_widths[col/8]|=(unsigned char)(1U<<(col&7));
                else zero_widths[col/8]&=(unsigned char)~(1U<<(col&7));
                layout->hidden[col/8]=(unsigned char)(zero_widths[col/8]|hidden_columns[col/8]);
            } else if(type==0x28) memcpy(layout->margins,w->record,10);
            else if(type==0x64) {
                memcpy(hidden_columns,w->record,32);
                for(index=0;index<32;index++) layout->hidden[index]=(unsigned char)(hidden_columns[index]|zero_widths[index]);
            }
            else layout->default_alignment=w->record[0];
            continue;
        }
        if(type>=12 && type<=16) {
            if(n<5 || n>sizeof(w->record)) return r->status=WQ1_LIMIT;
            if(fn(stream,w->record,n)) return r->status=WQ1_IO_ERROR;
            r->position+=n;col=w->record[1];row=get16(w->record+3);cell_format=w->record[0];
            r->last_row=row;r->last_col=col;
            if(w->record[2] || row>=SHEET_MAX_ROWS || col>=SHEET_MAX_COLS) return r->status=WQ1_UNSUPPORTED;
            engine_result=SHEET_OK;
            if(type==12) { if(n!=5) return r->status=WQ1_BAD_FILE;continue; }
            if(type==13) {
                if(n!=7) return r->status=WQ1_BAD_FILE;
                engine_result=sheet_set_number(s,row,col,(double)(short)get16(w->record+5));
            } else if(type==14) {
                if(n!=13) return r->status=WQ1_BAD_FILE;
                value=get_double(w->record+5);if(!finite_number(value)) return r->status=WQ1_BAD_VALUE;
                engine_result=sheet_set_number(s,row,col,value);
            } else if(type==15) {
                if(n<7) return r->status=WQ1_BAD_FILE;
                if(lotus) {
                    terminator=(const unsigned char *)memchr(w->record+6,0,n-6);
                    if(!terminator || terminator!=w->record+n-1) return r->status=WQ1_BAD_FILE;
                    text_len=(unsigned short)(terminator-w->record-6);
                } else {
                    if((unsigned short)(7+w->record[6])>n) return r->status=WQ1_BAD_FILE;
                    text_len=w->record[6];
                }
                if(text_len>SHEET_TEXT_MAX) return r->status=WQ1_LIMIT;
                memcpy(text,w->record+(lotus ? 6 : 7),text_len);text[text_len]=0;
                if(memchr(text,0,text_len)) return r->status=WQ1_BAD_FILE;
                convert_text(text,lotus ? lics_to_geos : dos437_to_geos);
                engine_result=sheet_set_text(s,row,col,text);
                if(engine_result==SHEET_OK) {
                    sheet_default_appearance(&appearance);appearance.alignment=alignment(w->record[5]);
                    if(lotus && w->record[5]=='\'') appearance.alignment=1;
                    if(lotus && (w->record[5]=='\\' || w->record[5]=='|')) r->lost_styles++;
                    if(w->record[5]!='\'' && !appearance.alignment) r->lost_styles++;
                    engine_result=sheet_set_appearance(s,row,col,&appearance);
                }
            } else {
                if(n<(lotus ? 16 : 20)) return r->status=WQ1_BAD_FILE;
                value=get_double(w->record+5);if(!finite_number(value)) return r->status=WQ1_BAD_VALUE;
                if(lotus) {
                    if(get16(w->record+13)!=n-15) return r->status=WQ1_BAD_FILE;
                    result=wq1_formula_decode_lotus(w->record+15,(unsigned short)(n-15),row,col,text,sizeof(text),w);
                } else result=wq1_formula_decode(w->record+13,(unsigned short)(n-13),row,col,text,sizeof(text),w);
                r->formulas++;
                if(result==WQ1_OK && strlen(text)<=SHEET_TEXT_MAX) engine_result=sheet_set(s,row,col,text);
                else if(result==WQ1_BAD_FILE || result==WQ1_BAD_VALUE) return r->status=result;
                else {
                    if(!lotus) {
                        result=keep_raw(extras,row,col,w->record+13,(unsigned short)(n-13));
                        if(result) return r->status=result;
                    }
                    engine_result=sheet_set_external(s,row,col,lotus ? "Unsupported WK1 formula (cached)" : "Unsupported WQ1 formula (cached)",value);
                    r->external_formulas++;
                }
            }
            if(engine_result!=SHEET_OK) return r->status=WQ1_LIMIT;
            decode_format(s,row,col,cell_format,r);r->cells++;
        } else {
            remain=n;
            while(remain) {
                take=remain>sizeof(skip) ? sizeof(skip) : remain;
                if(fn(stream,skip,take)) return r->status=WQ1_IO_ERROR;
                remain=(unsigned short)(remain-take);r->position+=take;
            }
            r->ignored_records++;
            if(type==0x2d || type==0x2e) r->chart_records++;
            if(type==0x33) return r->status=WQ1_UNSUPPORTED; /* string-result formula */
            if(type==0x4b) return r->status=WQ1_UNSUPPORTED; /* encrypted file */
        }
    }
}

int wq1_save_ex(Wq1Write fn,void *stream,Sheet *s,const Wq1Extras *extras,const Wq1Layout *layout,Wq1Report *r,Wq1Work *w)
{
    unsigned short slot,n,rowmax=0,colmax=0;int e,has_hidden=0;
    unsigned char b[16];const SheetCell *c;const Wq1RawFormula *raw;
    SheetValue value;
    memset(r,0,sizeof(*r));if(sizeof(double)!=8) return r->status=WQ1_UNSUPPORTED;
    if(layout) {
        for(slot=0;slot<256;slot++) if(layout->widths[slot]>255) return r->status=WQ1_LIMIT;
        for(slot=0;slot<32;slot++) if(layout->hidden[slot]) has_hidden=1;
        if(layout->default_alignment!='\'' && !alignment(layout->default_alignment)) return r->status=WQ1_UNSUPPORTED;
    }
    sheet_recalc(s);
    /* Preflight before emitting a BOF, so unsupported formulas cannot become
     * a silently truncated WQ1 stream. The UI should also save transactionally. */
    for(slot=0;slot<SHEET_MAX_CELLS;slot++) {
        c=sheet_cell_at(s,slot);if(!c || c->kind==SHEET_CELL_EMPTY) continue;
        r->last_row=c->row;r->last_col=c->col;
        if(c->row>=8192 || c->col>=256) return r->status=WQ1_UNSUPPORTED;
        if(c->kind==SHEET_CELL_TEXT && c->appearance.alignment>3) return r->status=WQ1_UNSUPPORTED;
        if(c->row>rowmax) rowmax=c->row;
        if(c->col>colmax) colmax=c->col;
        if(c->kind==SHEET_CELL_FORMULA) {
            e=wq1_formula_encode(c->text,c->row,c->col,w->record,sizeof(w->record),&n,w);
            if(e) return r->status=e;
            value=sheet_value(s,c->row,c->col);
            if(value.kind!=SHEET_VALUE_NUMBER || !finite_number(value.number)) return r->status=WQ1_BAD_VALUE;
        } else if(c->kind==SHEET_CELL_EXTERNAL) {
            raw=find_raw(extras,c->row,c->col);
            if(!raw || raw->length>sizeof(w->record)-13 || raw->offset+raw->length>extras->used) return r->status=WQ1_UNSUPPORTED;
        } else if(c->kind==SHEET_CELL_NUMBER && !finite_number(c->number)) return r->status=WQ1_BAD_VALUE;
    }
    put16(b,0x5120);e=write_record(fn,stream,0,b,2,r);if(e) return r->status=e;
    memset(b,0,8);put16(b+4,colmax);put16(b+6,rowmax);
    e=write_record(fn,stream,6,b,8,r);if(e) return r->status=e;
    /* Explicit automatic recalc mode and general number format. */
    b[0]=0xff;e=write_record(fn,stream,2,b,1,r);if(e) return r->status=e;
    b[0]=0;e=write_record(fn,stream,3,b,1,r);if(e) return r->status=e;
    b[0]=0xff;e=write_record(fn,stream,5,b,1,r);if(e) return r->status=e;
    /* Ensemble 1.2's native Quattro Pro Viewer explicitly requires WINDOW,
     * MARGINS and LABELFORMAT records before any cells. They are normal WQ1
     * workbook defaults, even though modern readers tolerate their omission.
     * The defaults match the supplied WQ1 files; font/style/graph records are
     * not copied or claimed to be preserved.
     */
    memcpy(w->record,layout ? layout->window : default_window,38);
    if(layout) put16(w->record+6,layout->default_width);
    e=write_record(fn,stream,7,w->record,38,r);if(e) return r->status=e;
    if(layout) {
        for(slot=0;slot<256;slot++) if(layout->widths[slot]) {
            put16(b,slot);b[2]=(unsigned char)layout->widths[slot];
            e=write_record(fn,stream,8,b,3,r);if(e) return r->status=e;
        }
        if(has_hidden) {
            e=write_record(fn,stream,0x64,layout->hidden,32,r);if(e) return r->status=e;
        }
    }
    e=write_record(fn,stream,0x28,layout ? layout->margins : default_margins,10,r);if(e) return r->status=e;
    b[0]=layout ? layout->default_alignment : '\'';
    e=write_record(fn,stream,0x29,b,1,r);if(e) return r->status=e;
    for(slot=0;slot<SHEET_MAX_CELLS;slot++) {
        c=sheet_cell_at(s,slot);if(!c || c->kind==SHEET_CELL_EMPTY) continue;
        r->last_row=c->row;r->last_col=c->col;
        w->record[0]=encode_format(c);w->record[1]=(unsigned char)c->col;
        w->record[2]=0;put16(w->record+3,c->row);
        if(c->kind==SHEET_CELL_TEXT) {
            n=(unsigned short)strlen(c->text);
            /* Sheet stores the literal without its optional leading apostrophe. */
            if(n>255 || (unsigned int)n+7>sizeof(w->record)) return r->status=WQ1_LIMIT;
            w->record[5]=label_alignment(c->appearance.alignment);w->record[6]=(unsigned char)n;memcpy(w->record+7,c->text,n);
            w->record[7+n]=0;convert_text((char *)w->record+7,geos_to_dos437);
            e=write_record(fn,stream,15,w->record,(unsigned short)(n+7),r);
        } else if(c->kind==SHEET_CELL_NUMBER) {
            put_double(w->record+5,c->number);e=write_record(fn,stream,14,w->record,13,r);
        } else if(c->kind==SHEET_CELL_FORMULA) {
            value=sheet_value(s,c->row,c->col);put_double(w->record+5,value.number);
            e=wq1_formula_encode(c->text,c->row,c->col,w->record+13,(unsigned short)(sizeof(w->record)-13),&n,w);
            if(!e) e=write_record(fn,stream,16,w->record,(unsigned short)(n+13),r);
            r->formulas++;
        } else if(c->kind==SHEET_CELL_EXTERNAL) {
            raw=find_raw(extras,c->row,c->col);put_double(w->record+5,c->number);
            memcpy(w->record+13,extras->bytes+raw->offset,raw->length);
            e=write_record(fn,stream,16,w->record,(unsigned short)(raw->length+13),r);
            r->formulas++;r->external_formulas++;
        } else return r->status=WQ1_UNSUPPORTED;
        if(e) return r->status=e;
        r->cells++;
    }
    e=write_record(fn,stream,1,b,0,r);r->status=e;return e;
}

int wq1_load(Wq1Read fn,void *stream,Sheet *s,Wq1Extras *extras,Wq1Report *r,Wq1Work *w)
{ return wq1_load_ex(fn,stream,s,extras,0,r,w); }
int wq1_save(Wq1Write fn,void *stream,Sheet *s,const Wq1Extras *extras,Wq1Report *r,Wq1Work *w)
{ return wq1_save_ex(fn,stream,s,extras,0,r,w); }
