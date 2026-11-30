#include "eps.h"
#include <string.h>

#define T_NUMBER 1
#define T_WORD 2
#define T_STRING 3
#define T_ARRAY 4
#define T_NAME 5

void eps_init(EpsDocument *d) { memset(d, 0, sizeof(*d)); }
const char *eps_status_text(int status)
{
    switch (status) {
    case EPS_OK: return "Success";
    case EPS_IO_ERROR: return "Truncated input or read error";
    case EPS_BAD_FILE: return "Malformed Borland BGI EPS file";
    case EPS_UNSUPPORTED: return "Unsupported BGI EPS operation";
    case EPS_LIMIT: return "BGI EPS document capacity exceeded";
    case EPS_BAD_ARGUMENT: return "Invalid drawing arguments";
    default: return "Unknown EPS error";
    }
}
static int white(int c)
{ return c == ' ' || c == '\t' || c == '\r' || c == '\n' || c == '\f'; }
static int digit(int c) { return c >= '0' && c <= '9'; }
static int number(const char *s, double *result, const char **end)
{
    double value = 0, fraction = 0.1;
    int negative = 0, any = 0, exponent = 0, sign = 1;
    if (*s == '-' || *s == '+') { negative = *s == '-'; ++s; }
    while (digit(*s)) { any = 1; value = value * 10 + (*s++ - '0'); if (value > 1e20) return 0; }
    if (*s == '.') {
        ++s;
        while (digit(*s)) { any = 1; value += (*s++ - '0') * fraction; fraction *= 0.1; }
    }
    if (!any) return 0;
    if (*s == 'E' || *s == 'e') {
        ++s;
        if (*s == '-' || *s == '+') { if (*s == '-') sign = -1; ++s; }
        if (!digit(*s)) return 0;
        while (digit(*s)) { exponent = exponent * 10 + (*s++ - '0'); if (exponent > 20) return 0; }
        while (exponent--) value *= sign > 0 ? 10 : 0.1;
    }
    if (value > 1e20) return 0;
    *result = negative ? -value : value; *end = s; return 1;
}
static int source_coord(double value, short *out)
{
    value *= 20;
    if (value < -32760 || value > 32760) return EPS_LIMIT;
    *out = (short)(value < 0 ? value - 0.5 : value + 0.5); return EPS_OK;
}
static void operator_name(EpsReport *r, const char *name)
{
    unsigned short i = 0;
    while (name[i] && i < (unsigned short)(sizeof(r->operator_name)-1)) {
        r->operator_name[i] = name[i]; ++i;
    }
    r->operator_name[i] = 0;
}
static int input(EpsRead fn, void *stream, EpsReport *r, EpsWork *w)
{
    unsigned char byte;
    if (w->have_pending) { w->have_pending = 0; return w->pending; }
    if (r->position >= 262144UL || fn(stream, &byte, 1)) return -1;
    ++r->position; if (byte == '\n') ++r->line; return byte;
}
static void uninput(EpsWork *w, int c)
{ if (c >= 0) { w->pending = (unsigned char)c; w->have_pending = 1; } }
static int line(EpsRead fn, void *stream, EpsReport *r, EpsWork *w)
{
    int c; unsigned short n = 0;
    while ((c = input(fn, stream, r, w)) >= 0) {
        if (c == '\n') break;
        if (c != '\r' && n < EPS_STRING_MAX) w->token[n++] = (char)c;
    }
    w->token[n] = 0; return c >= 0;
}
static int prolog(EpsRead fn, void *stream, EpsDocument *d, EpsReport *r, EpsWork *w)
{
    int creator = 0, bounds = 0, i, e;
    const char *p, *end; double value[4];
    if (!line(fn, stream, r, w) || strncmp(w->token, "%!PS-Adobe-", 11)) return EPS_BAD_FILE;
    while (line(fn, stream, r, w)) {
        if (!strncmp(w->token, "%%Creator:", 10) && strstr(w->token, "BGI")) creator = 1;
        if (!strncmp(w->token, "%%BoundingBox:", 14)) {
            p = w->token + 14;
            for (i = 0; i < 4; ++i) {
                while (white(*p)) ++p;
                if (!number(p, value + i, &end)) return EPS_BAD_FILE;
                p = end; e = source_coord(value[i], d->bounds + i); if (e) return e;
            }
            if (d->bounds[0] >= d->bounds[2] || d->bounds[1] >= d->bounds[3]) return EPS_BAD_FILE;
            if ((long)d->bounds[2]-d->bounds[0]>32760L || (long)d->bounds[3]-d->bounds[1]>32760L) return EPS_LIMIT;
            bounds = 1;
        }
        if (!strncmp(w->token, "%%EndProlog", 11)) {
            if (!creator || !bounds) return EPS_BAD_FILE;
            memcpy(w->clip, d->bounds, sizeof(w->clip)); return EPS_OK;
        }
    }
    return EPS_IO_ERROR;
}
static int delimiter(int c)
{ return c < 0 || white(c) || c == '%' || c == '(' || c == ')' || c == '[' || c == ']'; }
static int token(EpsRead fn, void *stream, EpsReport *r, EpsWork *w)
{
    int c, next, depth, octal, count;
    unsigned short n = 0;
    for (;;) {
        c = input(fn, stream, r, w);
        if (c < 0) return -EPS_IO_ERROR;
        if (white(c)) continue;
        if (c != '%') break;
        while ((c = input(fn, stream, r, w)) >= 0 && c != '\n') { }
        if (c < 0) return -EPS_IO_ERROR;
    }
    if (c == '(') {
        depth = 1;
        while (depth) {
            c = input(fn, stream, r, w); if (c < 0) return -EPS_IO_ERROR;
            if (c == '\\') {
                c = input(fn, stream, r, w); if (c < 0) return -EPS_IO_ERROR;
                if (c == '\r' || c == '\n') {
                    if (c == '\r') { next = input(fn, stream, r, w); if (next != '\n') uninput(w, next); }
                    continue;
                }
                if (c >= '0' && c <= '7') {
                    octal = c - '0';
                    for (count = 0; count < 2; ++count) {
                        next = input(fn, stream, r, w);
                        if (next < '0' || next > '7') { uninput(w, next); break; }
                        octal = octal * 8 + next - '0';
                    }
                    c = octal & 255;
                } else if (c == 'n') c = '\n';
                else if (c == 'r') c = '\r';
                else if (c == 't') c = '\t';
                else if (c == 'b') c = '\b';
                else if (c == 'f') c = '\f';
            } else if (c == '(') ++depth;
            else if (c == ')') { if (--depth == 0) break; }
            if (!c || c == '\n' || c == '\r' || c == '\b' || c == '\f') return -EPS_UNSUPPORTED;
            if (n >= EPS_STRING_MAX) return -EPS_LIMIT;
            w->string[n++] = (char)c;
        }
        w->string[n] = 0; w->string_length = n; return T_STRING;
    }
    if (c == '[') {
        count = 0;
        while ((c = input(fn, stream, r, w)) >= 0 && c != ']') {
            if (!white(c)) count = 1;
            if (c == '[') return -EPS_UNSUPPORTED;
        }
        if (c < 0) return -EPS_IO_ERROR;
        w->token[0] = (char)('0' + count); w->token[1] = 0; return T_ARRAY;
    }
    if (c == ')' || c == ']') return -EPS_BAD_FILE;
    do {
        if (n >= EPS_STRING_MAX) return -EPS_LIMIT;
        w->token[n++] = (char)c;
        c = input(fn, stream, r, w);
    } while (!delimiter(c));
    uninput(w, c); w->token[n] = 0;
    return w->token[0] == '/' ? T_NAME : T_WORD;
}
static int push(EpsWork *w, int type, double value)
{
    if (w->depth == EPS_STACK_MAX) return EPS_LIMIT;
    w->types[w->depth] = (unsigned char)type;
    w->stack[w->depth++] = value; return EPS_OK;
}
static int operands(EpsWork *w, unsigned short count)
{
    unsigned short i;
    if (w->depth < count) return 0;
    for (i = (unsigned short)(w->depth - count); i < w->depth; ++i)
        if (w->types[i] != T_NUMBER) return 0;
    return 1;
}
static unsigned short palette(unsigned short color)
{
    static const unsigned char colors[16] = {15,1,2,3,4,5,6,7,7,9,10,11,12,13,14,0};
    return colors[color & 15];
}
static unsigned short gray_palette(unsigned short color)
{
    static const unsigned char gray[16]={100,11,59,70,30,41,40,100,50,40,73,80,53,60,93,0};
    unsigned short value=gray[color&15];
    return value<17 ? 0 : value<50 ? 8 : value<84 ? 7 : 15;
}
unsigned short eps_geos_font(unsigned short id, unsigned short *style)
{
    static const unsigned char styles[35]={0,2,1,3,1,3,0,2,0,1,3,2,0,1,3,2,0,1,3,2,1,3,2,0,1,3,2,0,0,1,3,2,0,2,0};
    if(style) *style=id<35 ? styles[id] : 0;
    if(id>=8 && id<=11) return 0x1a00;
    if((id>=4 && id<=7) || (id>=20 && id<=27) || (id>=29 && id<=33)) return 0x1000;
    return 0x1200;
}
static int point(EpsWork *w, double x, double y, int move)
{
    EpsPoint *p; int e;
    if (w->path_count == EPS_PATH_MAX) return EPS_LIMIT;
    p = w->path + w->path_count;
    e = source_coord(x, &p->x); if (e) return e;
    e = source_coord(y, &p->y); if (e) return e;
    p->move = (unsigned char)move; p->reserved = 0;
    ++w->path_count; w->current_x = x; w->current_y = y; return EPS_OK;
}
static int close_path(EpsWork *w)
{
    unsigned short i;
    if (!w->path_count) return EPS_OK;
    i = (unsigned short)(w->path_count - 1);
    while (i && !w->path[i].move) --i;
    return point(w, w->path[i].x / 20.0, w->path[i].y / 20.0, 0);
}
static EpsCommand *command(EpsDocument *d, EpsWork *w)
{
    EpsCommand *c;
    if (d->commands == EPS_MAX_COMMANDS) return 0;
    c = d->command + d->commands++;
    memset(c, 0, sizeof(*c)); memcpy(c->clip, w->clip, sizeof(c->clip));
    c->color = (unsigned char)(w->mono ? 0 : palette(w->color));
    c->fill_color = (unsigned char)(w->resolution ? gray_palette(w->fill_color) : palette(w->fill_color));
    c->width = w->width; c->font = w->font; c->size = w->size; c->attributes = w->attributes;
    return c;
}
static int path(EpsDocument *d, EpsReport *r, EpsWork *w, unsigned short flags)
{
    EpsCommand *c;
    if (!w->fill) flags &= (unsigned short)~EPS_FLAG_FILL;
    if (w->resolution && (flags&EPS_FLAG_FILL)) r->warnings|=EPS_WARN_GRAY_PALETTE;
    if (w->path_count < 2 || !flags) { w->path_count = 0; return EPS_OK; }
    if (d->points > EPS_MAX_POINTS - w->path_count) return EPS_LIMIT;
    c = command(d, w); if (!c) return EPS_LIMIT;
    c->kind = EPS_COMMAND_PATH; c->flags = (unsigned char)flags;
    c->first = d->points; c->count = w->path_count;
    memcpy(d->point + d->points, w->path, w->path_count * sizeof(EpsPoint));
    d->points = (unsigned short)(d->points + w->path_count); w->path_count = 0;
    ++r->paths; return EPS_OK;
}
static double cosine(double degrees)
{
    double x, term = 1, sum = 1; int i;
    degrees -= (long)(degrees / 360) * 360.0;
    if (degrees > 180) degrees -= 360;
    if (degrees < -180) degrees += 360;
    x = degrees * 0.017453292519943295;
    for (i = 1; i <= 12; ++i) { term *= -x * x / ((2*i-1)*(2*i)); sum += term; }
    return sum;
}
static int arc(EpsWork *w, EpsReport *r, double x, double y, double xr, double yr, double start, double delta)
{
    int segments, i, e; double angle;
    if (xr < 0 || yr < 0 || start < -1e6 || start > 1e6 || delta < -360 || delta > 360) return EPS_UNSUPPORTED;
    segments = (int)((delta < 0 ? -delta : delta) / 6) + 1;
    for (i = 0; i <= segments; ++i) {
        angle = start + delta * i / segments;
        e = point(w, x + w->translate_x + xr * cosine(angle),
                  y + w->translate_y + yr * cosine(90-angle), !w->path_count);
        if (e) return e;
    }
    ++r->arcs; r->warnings |= EPS_WARN_ARC_TESSELLATION; return EPS_OK;
}
static int text(EpsDocument *d, EpsReport *r, EpsWork *w, unsigned short just_x, unsigned short just_y)
{
    EpsCommand *c; int e;
    if (d->text_used > EPS_MAX_TEXT - w->string_length - 1 || d->points == EPS_MAX_POINTS) return EPS_LIMIT;
    c = command(d, w); if (!c) return EPS_LIMIT;
    c->kind = EPS_COMMAND_TEXT; c->color = (unsigned char)w->text_color;
    c->first = d->points; c->count = 1; c->text = d->text_used;
    c->just_x = (unsigned char)just_x; c->just_y = (unsigned char)just_y;
    e = source_coord(w->current_x, &d->point[d->points].x); if (e) return e;
    e = source_coord(w->current_y, &d->point[d->points].y); if (e) return e;
    d->point[d->points].move = 1; d->point[d->points].reserved = 0; ++d->points;
    memcpy(d->text + d->text_used, w->string, w->string_length + 1);
    d->text_used = (unsigned short)(d->text_used + w->string_length + 1);
    ++r->labels; return EPS_OK;
}
static int operation(EpsDocument *d, EpsReport *r, EpsWork *w)
{
    const char *op = w->token; double *v;
    unsigned short n, i, kind; int e; double a, b;
    n = w->depth; v = w->stack;
    if (!strcmp(op,"true")) return push(w,T_NUMBER,1);
    if (!strcmp(op,"false")) return push(w,T_NUMBER,0);
    ++r->operators;
    if (!strcmp(op,"def")) {
        if (n != 2 || w->types[0] != T_NAME || w->types[1] != T_NUMBER) return EPS_BAD_FILE;
        if (v[1] != 0 && v[1] != 1) return EPS_UNSUPPORTED;
        if (v[0] == 1) w->resolution = (unsigned short)v[1];
        else if (v[0] == 2) w->mono = (unsigned short)v[1];
        else if (v[0] == 3) { if (v[1] != 0) return EPS_UNSUPPORTED; w->orientation = 0; }
        else return EPS_UNSUPPORTED;
        w->depth = 0; return EPS_OK;
    }
    if (!strcmp(op,"OP") || !strcmp(op,"NP")) {
        if (n) return EPS_BAD_FILE;
        if (w->resolution && w->fill > 1) return EPS_UNSUPPORTED;
        w->path_count = 0; return EPS_OK;
    }
    if (!strcmp(op,"CP")) { if (n) return EPS_BAD_FILE; return close_path(w); }
    if (!strcmp(op,"DO")) { if (n) return EPS_BAD_FILE; return path(d,r,w,EPS_FLAG_STROKE); }
    if (!strcmp(op,"CL")) {
        if (n != 1 || !operands(w,1) || v[0] < 0 || v[0] > 3 || v[0] != (int)v[0]) return EPS_BAD_FILE;
        kind = (unsigned short)v[0]; w->depth = 0; e = close_path(w); if (e || !kind) return e;
        return path(d,r,w,kind == 1 ? EPS_FLAG_STROKE : kind == 2 ? EPS_FLAG_FILL|EPS_FLAG_STROKE : EPS_FLAG_FILL);
    }
    if (!strcmp(op,"MT") || !strcmp(op,"LT")) {
        if (n != 2 || !operands(w,2)) return EPS_BAD_FILE;
        e = point(w,v[0]+w->translate_x,v[1]+w->translate_y,!strcmp(op,"MT")); w->depth = 0; return e;
    }
    if (!strcmp(op,"SA") || !strcmp(op,"DOARC")) {
        if (n != 6 || !operands(w,6)) return EPS_BAD_FILE;
        a = v[4]; b = v[5];
        if (!strcmp(op,"SA")) { a /= 60; b /= 60; }
        else { b -= a; if (b < -360 || b > 360) return EPS_UNSUPPORTED; if (b < 0) b += 360; }
        e = arc(w,r,v[0],v[1],v[2],v[3],a,b); w->depth = 0; return e;
    }
    if (!strcmp(op,"FE")) {
        if (n != 4 || !operands(w,4)) return EPS_BAD_FILE;
        w->path_count = 0; e = arc(w,r,v[0],v[1],v[2],v[3],0,360); w->depth = 0;
        return e ? e : path(d,r,w,EPS_FLAG_FILL|EPS_FLAG_STROKE);
    }
    if (!strcmp(op,"DL") || !strcmp(op,"TW") || !strcmp(op,"DB") || !strcmp(op,"TB")) {
        if (n != 4 || !operands(w,4)) return EPS_BAD_FILE;
        if (!strcmp(op,"TW") || !strcmp(op,"TB")) for (i=0;i<4;++i) v[i] /= 20;
        w->path_count = 0;
        e = point(w,v[2]+w->translate_x,v[3]+w->translate_y,1);
        if (!e && (!strcmp(op,"DB") || !strcmp(op,"TB"))) {
            e = point(w,v[2]+w->translate_x,v[1]+w->translate_y,0);
            if (!e) e = point(w,v[0]+w->translate_x,v[1]+w->translate_y,0);
        }
        if (!e) e = point(w,v[0]+w->translate_x,v[1]+w->translate_y,0);
        if (!e && (!strcmp(op,"DB") || !strcmp(op,"TB"))) {
            e = point(w,v[0]+w->translate_x,v[3]+w->translate_y,0);
            if (!e) e = close_path(w);
        }
        w->depth = 0;
        return e ? e : path(d,r,w,(!strcmp(op,"DB") || !strcmp(op,"TB")) ? EPS_FLAG_FILL : EPS_FLAG_STROKE);
    }
    if (!strcmp(op,"SC")) {
        if (n != 4 || !operands(w,4)) return EPS_BAD_FILE;
        if (v[0] > v[2]) { a=v[0];v[0]=v[2];v[2]=a; }
        if (v[1] > v[3]) { a=v[1];v[1]=v[3];v[3]=a; }
        for (i=0;i<4;++i) { e=source_coord(v[i]+(i&1 ? w->translate_y : w->translate_x),w->clip+i); if(e) return e; }
        w->depth=0;w->path_count=0;return EPS_OK;
    }
    if (!strcmp(op,"TR")) {
        if (n != 2 || !operands(w,2)) return EPS_BAD_FILE;
        w->translate_x+=v[0];w->translate_y+=v[1];w->depth=0;return EPS_OK;
    }
    if (!strcmp(op,"LW")) {
        if (n != 1 || !operands(w,1) || v[0] < 0 || v[0] > 100) return EPS_UNSUPPORTED;
        w->width=(unsigned short)(v[0]*20+0.5);w->depth=0;return EPS_OK;
    }
    if (!strcmp(op,"SD")) {
        if (n != 2 || w->types[0]!=T_ARRAY || w->types[1]!=T_NUMBER) return EPS_BAD_FILE;
        if (v[0]!=0 || v[1]!=0) return EPS_UNSUPPORTED;
        w->depth=0;return EPS_OK;
    }
    if (!strcmp(op,"DF")) {
        if (n!=3 || !operands(w,3) || v[0]<0 || v[0]>7 || v[1]<=0 || v[1]>200 || v[2]<0 || v[2]>34) return EPS_UNSUPPORTED;
        w->attributes=(unsigned short)v[0];w->size=(unsigned short)(v[1]*20+0.5);w->font=(unsigned short)v[2];w->depth=0;return EPS_OK;
    }
    if (!strcmp(op,"FP")) {
        if(n!=1 || !operands(w,1) || v[0]<0 || v[0]>15 || v[0]!=(int)v[0]) return EPS_BAD_FILE;
        w->fill=(unsigned short)v[0];w->depth=0;return EPS_OK;
    }
    if (!strcmp(op,"CO")) {
        if(n!=2 || !operands(w,2) || v[0]<0 || v[1]<0 || v[0]>255 || v[1]>255) return EPS_BAD_FILE;
        if(v[0]<=15) w->color=(unsigned short)v[0];
        if(v[1]<=15) w->fill_color=(unsigned short)v[1];
        w->depth=0;return EPS_OK;
    }
    if (!strcmp(op,"SG")) {
        if(n!=1 || !operands(w,1) || v[0]<0 || v[0]>1) return EPS_BAD_FILE;
        kind=v[0]<0.17 ? 15 : v[0]<0.5 ? 8 : v[0]<0.84 ? 7 : 0;
        w->color=kind;w->fill_color=kind;w->mono=0;r->warnings|=EPS_WARN_GRAY_PALETTE;w->depth=0;return EPS_OK;
    }
    if (!strcmp(op,"ST")) {
        if(n!=1 || !operands(w,1) || v[0]<0 || v[0]>15) return EPS_BAD_FILE;
        w->text_color=w->mono ? (v[0]==0 ? 15 : 0) : palette((unsigned short)v[0]);w->depth=0;return EPS_OK;
    }
    if (!strcmp(op,"SH")) {
        if(n!=5 || w->types[0]!=T_STRING || !operands(w,4)) return EPS_BAD_FILE;
        if(v[2]!=0 || v[1]<0 || v[1]>1 || v[3]<0 || v[3]>2 || v[4]<0 || v[4]>2) return EPS_UNSUPPORTED;
        e=text(d,r,w,(unsigned short)(v[1]!=0 ? 2 : v[3]),(unsigned short)v[4]);w->depth=0;return e;
    }
    if (!strcmp(op,"showpage")) { if(n) return EPS_BAD_FILE;w->saw_showpage=1;return EPS_OK; }
    if (!strcmp(op,"restore")) return n || !w->saw_showpage ? EPS_BAD_FILE : -1;
    return EPS_UNSUPPORTED;
}
int eps_load(EpsRead fn, void *stream, EpsDocument *d, EpsReport *r, EpsWork *w)
{
    int kind,e;double value;const char *end;
    if(!fn || !d || !r || !w) return EPS_BAD_ARGUMENT;
    eps_init(d);memset(r,0,sizeof(*r));memset(w,0,sizeof(*w));
    w->fill=1;w->color=15;w->fill_color=15;w->width=10;w->font=1;w->size=200;w->text_color=0;
    e=prolog(fn,stream,d,r,w);if(e) return r->status=e;
    for(;;) {
        kind=token(fn,stream,r,w);if(kind<0) return r->status= -kind;
        if(kind==T_STRING) {
            if(w->depth) return r->status=EPS_UNSUPPORTED;
            e=push(w,T_STRING,0);
        } else if(kind==T_ARRAY) e=push(w,T_ARRAY,w->token[0]-'0');
        else if(kind==T_NAME) {
            value=!strcmp(w->token,"/bgiRes") ? 1 : !strcmp(w->token,"/bgiMono") ? 2 : !strcmp(w->token,"/bgiOrient") ? 3 : 0;
            if(!value) { operator_name(r,w->token);return r->status=EPS_UNSUPPORTED; }
            e=push(w,T_NAME,value);
        } else if(number(w->token,&value,&end) && !*end) e=push(w,T_NUMBER,value);
        else {
            operator_name(r,w->token);
            e=operation(d,r,w);
            if(e== -1) { r->operator_name[0]=0;return r->status=EPS_OK; }
        }
        if(e) return r->status=e;
    }
}

static int project(short value, short origin, double scale, int offset, int invert)
{
    double result=((double)value-origin)*scale;
    if(invert) result= -result;
    result+=offset;
    if(result>30000) return 30000;
    if(result< -30000) return -30000;
    return (int)(result<0 ? result-0.5 : result+0.5);
}
static int minimum(int a,int b) { return a<b ? a : b; }
static int maximum(int a,int b) { return a>b ? a : b; }
static int outcode(int x,int y,const int *clip)
{ return (x<clip[0] ? 1 : x>clip[2] ? 2 : 0)|(y<clip[1] ? 4 : y>clip[3] ? 8 : 0); }
static void draw_line(const ChartPainter *p,int x0,int y0,int x1,int y1,const int *clip,unsigned short color,int width)
{
    int a,b,c,x,y,i;double delta;long dx,dy;
    for(;;) {
        a=outcode(x0,y0,clip);b=outcode(x1,y1,clip);if(!(a|b)) break;if(a&b) return;
        c=a ? a : b;x=x0;y=y0;
        if(c&12) {
            y=c&4 ? clip[1] : clip[3];delta=(double)y1-y0;
            if(!delta) return;
            x=x0+(int)(((double)x1-x0)*((double)y-y0)/delta);
        } else {
            x=c&1 ? clip[0] : clip[2];delta=(double)x1-x0;
            if(!delta) return;
            y=y0+(int)(((double)y1-y0)*((double)x-x0)/delta);
        }
        if(c==a) {x0=x;y0=y;}else{x1=x;y1=y;}
    }
    if(width<1) width=1;
    if(width>16) width=16;
    if(width==1) {p->line(p->context,x0,y0,x1,y1,color);return;}
    dx=(long)x1-x0;if(dx<0) dx= -dx;dy=(long)y1-y0;if(dy<0) dy= -dy;
    for(i=0;i<width;i++)
        if(dx>=dy) draw_line(p,x0,y0+i-width/2,x1,y1+i-width/2,clip,color,1);
        else draw_line(p,x0+i-width/2,y0,x1+i-width/2,y1,clip,color,1);
}
static void fill_path(const EpsDocument *d,const EpsCommand *c,const ChartPainter *p,const int *clip,EpsWork *w)
{
    int y,low=clip[3],high=clip[1],a,b,x,count,i,j,start=0,end,first;
    unsigned short k;
    for(k=0;k<c->count;++k) {low=minimum(low,w->screen_y[k]);high=maximum(high,w->screen_y[k]);}
    low=maximum(low,clip[1]);high=minimum(high,clip[3]);
    for(y=low;y<=high;++y) {
        count=0;start=0;
        while(start<c->count) {
            end=start+1;while(end<c->count && !d->point[c->first+end].move) ++end;
            first=start;
            for(i=start;i<end;++i) {
                j=i+1<end ? i+1 : first;a=w->screen_y[i];b=w->screen_y[j];
                if((a<=y && b>y)||(b<=y && a>y)) {
                    if(count==EPS_PATH_MAX) return;
                    x=w->screen_x[i]+(int)(((double)w->screen_x[j]-w->screen_x[i])*((double)y-a)/((double)b-a));
                    w->intersections[count++]=x;
                }
            }
            start=end;
        }
        for(i=1;i<count;++i) {x=w->intersections[i];j=i;while(j && w->intersections[j-1]>x) {w->intersections[j]=w->intersections[j-1];--j;}w->intersections[j]=x;}
        for(i=0;i+1<count;i+=2) {a=maximum(w->intersections[i],clip[0]);b=minimum(w->intersections[i+1],clip[2]);if(a<=b) p->fill(p->context,a,y,b,y,c->fill_color);}
    }
}
int eps_draw(const EpsDocument *d,int left,int top,int width,int height,const EpsPainter *ep,EpsReport *r,EpsWork *w)
{
    const ChartPainter *p;const EpsCommand *c;const EpsPoint *v;
    double scale,xs,ys,font_size;int x0,y0,clip[4],i,size,text_width,text_x,text_y,line_width;
    unsigned short n,font_id,font_style;const char *label;
    if(!d || !ep || !ep->base || !w || width<1 || height<1 || width>4000 || height>4000 || left< -10000 || top< -10000 || left>10000 || top>10000 || d->bounds[0]>=d->bounds[2] || d->bounds[1]>=d->bounds[3] || (long)d->bounds[2]-d->bounds[0]>32760L || (long)d->bounds[3]-d->bounds[1]>32760L || d->commands>EPS_MAX_COMMANDS || d->points>EPS_MAX_POINTS || d->text_used>EPS_MAX_TEXT) return EPS_BAD_ARGUMENT;
    p=ep->base;if(!p->line || !p->fill || !p->text) return EPS_BAD_ARGUMENT;
    xs=(double)width/(d->bounds[2]-d->bounds[0]);ys=(double)height/(d->bounds[3]-d->bounds[1]);scale=xs<ys ? xs : ys;
    x0=left+(int)((width-(d->bounds[2]-d->bounds[0])*scale)/2);y0=top+(int)((height-(d->bounds[3]-d->bounds[1])*scale)/2);
    p->fill(p->context,left,top,left+width-1,top+height-1,15);
    for(n=0;n<d->commands;++n) {
        c=d->command+n;if(c->count>EPS_PATH_MAX || c->first>d->points || c->count>d->points-c->first) return EPS_BAD_ARGUMENT;
        clip[0]=maximum(left,project(c->clip[0],d->bounds[0],scale,x0,0));
        clip[2]=minimum(left+width-1,project(c->clip[2],d->bounds[0],scale,x0,0));
        clip[1]=maximum(top,project(c->clip[3],d->bounds[3],scale,y0,1));
        clip[3]=minimum(top+height-1,project(c->clip[1],d->bounds[3],scale,y0,1));
        if(clip[0]>clip[2] || clip[1]>clip[3]) continue;
        for(i=0;i<c->count;++i) {v=d->point+c->first+i;w->screen_x[i]=project(v->x,d->bounds[0],scale,x0,0);w->screen_y[i]=project(v->y,d->bounds[3],scale,y0,1);}
        if(c->kind==EPS_COMMAND_PATH) {
            if(c->flags&EPS_FLAG_FILL) fill_path(d,c,p,clip,w);
            if(c->flags&EPS_FLAG_STROKE) {
                line_width=(int)(c->width*scale+0.5);if(line_width>1 && r) r->warnings|=EPS_WARN_LINE_WIDTH;
                for(i=1;i<c->count;++i) if(!d->point[c->first+i].move) draw_line(p,w->screen_x[i-1],w->screen_y[i-1],w->screen_x[i],w->screen_y[i],clip,c->color,line_width);
            }
        } else if(c->kind==EPS_COMMAND_TEXT) {
            if(c->text>=d->text_used || !memchr(d->text+c->text,0,d->text_used-c->text)) return EPS_BAD_ARGUMENT;
            label=d->text+c->text;font_size=c->size*scale;
            if(font_size>200) {font_size=200;if(r) r->warnings|=EPS_WARN_FONT_METRICS;}
            size=(int)(font_size+0.5);if(size<1) size=1;
            if(ep->font) ep->font(p->context,c->font,(unsigned short)size,c->attributes);
            else if(p->font) {
                font_id=eps_geos_font(c->font,&font_style);
                font_style|=(unsigned short)(c->attributes&4);
                p->font(p->context,font_id,(unsigned short)size,font_style);
                if(r && !((c->font>=8 && c->font<=15) || (c->font>=29 && c->font<=32))) r->warnings|=EPS_WARN_FONT_SUBSTITUTION;
            }
            if(ep->measure) text_width=ep->measure(p->context,label);
            else {text_width=(int)(strlen(label)*size*0.52);if(r) r->warnings|=EPS_WARN_FONT_METRICS;}
            if(!ep->font && !p->font && r) r->warnings|=EPS_WARN_FONT_METRICS;
            text_x=w->screen_x[0]-text_width*c->just_x/2;
            text_y=w->screen_y[0]-(int)(size*0.75)+(int)(size*0.75*c->just_y/2);
            if(text_x<clip[0] || text_x+text_width>clip[2] || text_y<clip[1] || text_y+size>clip[3]) {if(r) r->warnings|=EPS_WARN_TEXT_CLIP;}
            if(text_x<=clip[2] && text_x+text_width>=clip[0] && text_y<=clip[3] && text_y+size>=clip[1]) p->text(p->context,text_x,text_y,label,c->color);
        } else return EPS_BAD_ARGUMENT;
    }
    /* Leave caller's standard chart font selected only if it supplies its own
     * reset; the native adapter owns GState lifetime and clipping. */
    return EPS_OK;
}
