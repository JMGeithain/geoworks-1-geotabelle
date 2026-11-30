#include "wq1.h"
#include <string.h>
#include <float.h>

typedef struct WqFunction { const char *name; unsigned char code; signed char arity; } WqFunction;
static const WqFunction funcs[] = {
    {"ABS",33,1},{"INT",34,1},{"SQRT",35,1},{"PI",38,0},
    {"MOD",47,2},{"FALSE",51,0},{"TRUE",52,0},{"IF",59,3},
    {"ROUND",63,2},{"SUM",80,-1},{"AVERAGE",81,-1},
    {"COUNT",82,-1},{"MIN",83,-1},{"MAX",84,-1},
    {"AND",141,-1},{"OR",142,-1},{"NOT",143,1},{0,0,0}
};

static int ascii_space(char c)
{ return c==' ' || c=='\t' || c=='\r' || c=='\n'; }
static int ascii_digit(char c) { return c>='0' && c<='9'; }
static int ascii_alpha(char c)
{ return (c>='A' && c<='Z') || (c>='a' && c<='z'); }
static char ascii_upper(char c)
{ return c>='a' && c<='z' ? (char)(c-'a'+'A') : c; }

/* Deterministic decimal conversion without DOS/stdio/locale services. WQ1
 * stores IEEE doubles; 17 significant digits keep their meaningful precision
 * when a numeric formula token is exposed as editable expression text.
 */
static void unsigned_text(unsigned int n,char *text)
{
    char rev[8];unsigned int i=0,j;
    do { rev[i++]=(char)('0'+n%10);n/=10; } while(n);
    for(j=0;j<i;j++) text[j]=rev[i-j-1];
    text[i]=0;
}
static void number_text(double value,char *text)
{
    char *p=text,exponent_text[8];double n;int exponent=0,digit,i,last;
    if(value<0) { *p++='-';value= -value; }
    if(value==0) { *p++='0';*p=0;return; }
    n=value;
    while(n>=10) { n*=0.1;exponent++; }
    while(n<1) { n*=10;exponent--; }
    for(i=0;i<17;i++) {
        digit=(int)n;if(digit<0) digit=0;if(digit>9) digit=9;
        *p++=(char)('0'+digit);n=(n-digit)*10;
        if(i==0) *p++='.';
    }
    last=(int)(p-text);while(last>0 && text[last-1]=='0') last--;
    if(last>0 && text[last-1]=='.') last--;
    p=text+last;
    if(exponent) {
        *p++='E';if(exponent<0) { *p++='-';exponent= -exponent; }
        unsigned_text((unsigned int)exponent,exponent_text);strcpy(p,exponent_text);
    } else *p=0;
}
static void integer_text(int value,char *text)
{
    unsigned int magnitude;
    if(value<0) { *text++='-';magnitude=(unsigned int)(-(long)value); }
    else magnitude=(unsigned int)value;
    unsigned_text(magnitude,text);
}

static unsigned short get16(const unsigned char *p)
{ return (unsigned short)(p[0] | ((unsigned short)p[1] << 8)); }
static void put16(unsigned char *p, unsigned short x)
{ p[0]=(unsigned char)x; p[1]=(unsigned char)(x>>8); }
static double get_double(const unsigned char *p)
{
    double x; unsigned short one=1; unsigned char bytes[8]; int i;
    if (*(unsigned char *)&one) memcpy(&x,p,8);
    else { for(i=0;i<8;i++) bytes[i]=p[7-i]; memcpy(&x,bytes,8); }
    return x;
}
static void put_double(unsigned char *p,double x)
{
    unsigned short one=1; unsigned char bytes[8]; int i;
    memcpy(bytes,&x,8);
    for(i=0;i<8;i++) p[i]=bytes[*(unsigned char *)&one ? i : 7-i];
}
static const WqFunction *function_code(unsigned int c)
{ const WqFunction *f; for(f=funcs;f->name;f++) if(f->code==c) return f; return 0; }
static const WqFunction *function_name(const char *name)
{ const WqFunction *f; for(f=funcs;f->name;f++) if(!strcmp(f->name,name)) return f; return 0; }
static int append(char *dst, const char *src)
{
    unsigned int a=(unsigned int)strlen(dst),b=(unsigned int)strlen(src);
    if(a+b>SHEET_TEXT_MAX) return 0;
    memcpy(dst+a,src,b+1); return 1;
}
static int reference(const unsigned char *p,unsigned short row,unsigned short col,char *out)
{
    unsigned short c=get16(p),r=get16(p+2),ac,ar;
    unsigned short cc,rr; char addr[12],*s,*d=out;
    if(c & 0x0f00) return 0; /* external notebook link */
    ac=(unsigned short)((c&0xc000)!=0x8000); ar=(unsigned short)((r&0xc000)!=0x8000);
    if(ac) { if(c>255) return 0; cc=c; }
    else cc=(unsigned short)((col+(c&255))&255);
    if(ar) { if(r>=8192) return 0; rr=r; }
    else rr=(unsigned short)((row+(r&8191))&8191);
    sheet_address(rr,cc,addr,sizeof(addr)); s=addr;
    if(ac) *d++='$';
    while(*s && !ascii_digit(*s)) *d++=*s++;
    if(ar) *d++='$';
    while(*s) *d++=*s++;
    *d=0; return 1;
}

int wq1_formula_decode(const unsigned char *data,unsigned short length,
                       unsigned short row,unsigned short col,
                       char *text,unsigned short capacity,Wq1Work *w)
{
    unsigned short size,p0,p1,end,at,single,range,nargs,i,j;
    unsigned char op; char temp[SHEET_TEXT_MAX+1],ref[24];
    const char *binary; const WqFunction *f; double number;
    if(length<7 || sizeof(double)!=8) return WQ1_BAD_FILE;
    size=get16(data);p0=get16(data+2);p1=get16(data+4);
    if(size+2!=length || p0<5 || p0>p1 || p1>size || ((p1-p0)&3) || ((size-p1)&7)) return WQ1_BAD_FILE;
    end=(unsigned short)(2+p0);single=end;range=(unsigned short)(2+p1);at=6;w->depth=0;
    while(at<end) {
        op=data[at++]; binary=0;f=0;temp[0]=0;
        if(op==3) {
            if(at!=end || w->depth!=1 || strlen(w->stack[0])+2>capacity) return WQ1_BAD_FILE;
            text[0]='=';strcpy(text+1,w->stack[0]);return WQ1_OK;
        }
        if(op==0) {
            if(at+8>end) return WQ1_BAD_FILE;
            number=get_double(data+at);at+=8;
            if(number!=number || number>DBL_MAX || number< -DBL_MAX) return WQ1_BAD_VALUE;
            number_text(number,temp);
        } else if(op==5) {
            if(at+2>end) return WQ1_BAD_FILE;
            integer_text((int)(short)get16(data+at),temp);at+=2;
        } else if(op==1) {
            if(single+4>2+p1 || !reference(data+single,row,col,temp)) return WQ1_UNSUPPORTED;
            single+=4;
        } else if(op==2) {
            if(range+8>length || !reference(data+range,row,col,temp) || !reference(data+range+4,row,col,ref)) return WQ1_UNSUPPORTED;
            range+=8;if(!append(temp,":") || !append(temp,ref)) return WQ1_LIMIT;
        } else if(op==6) {
            /* DOS revisions differ from later Quattro string-token handling.
             * Preserve this whole formula as an explicit cached external cell
             * until string bytecode is implemented and independently verified.
             */
            return WQ1_UNSUPPORTED;
        } else if(op==4 || op==8 || op==23 || op==22) {
            if(!w->depth) return WQ1_BAD_FILE;
            if(op==8) strcpy(temp,"-("); else if(op==22) strcpy(temp,"NOT("); else strcpy(temp,"(");
            if(!append(temp,w->stack[w->depth-1]) || !append(temp,")")) return WQ1_LIMIT;
            w->depth--;
        } else if(op>=9 && op<=21) {
            static const char *operators[]={"+","-","*","/","^","=","<>","<=",">=","<",">","AND","OR"};
            binary=operators[op-9];
            if(w->depth<2) return WQ1_BAD_FILE;
            if(op==20 || op==21) {
                strcpy(temp,binary);if(!append(temp,"(") || !append(temp,w->stack[w->depth-2]) || !append(temp,",") || !append(temp,w->stack[w->depth-1]) || !append(temp,")")) return WQ1_LIMIT;
            } else {
                strcpy(temp,"(");if(!append(temp,w->stack[w->depth-2]) || !append(temp,binary) || !append(temp,w->stack[w->depth-1]) || !append(temp,")")) return WQ1_LIMIT;
            }
            w->depth-=2;
        } else {
            f=function_code(op);if(!f) return WQ1_UNSUPPORTED;
            nargs=(unsigned short)(f->arity<0 ? (at<end ? data[at++] : 255) : f->arity);
            if(nargs>w->depth) return WQ1_BAD_FILE;
            strcpy(temp,f->name);
            if(f->arity!=0 || (op!=51 && op!=52)) {
                if(!append(temp,"(")) return WQ1_LIMIT;
            }
            j=(unsigned short)(w->depth-nargs);
            for(i=0;i<nargs;i++) {
                if(i && !append(temp,",")) return WQ1_LIMIT;
                if(!append(temp,w->stack[j+i])) return WQ1_LIMIT;
            }
            if(f->arity!=0 || (op!=51 && op!=52)) {
                if(!append(temp,")")) return WQ1_LIMIT;
            }
            w->depth=j;
        }
        if(w->depth>=WQ1_STACK_MAX) return WQ1_LIMIT;
        strcpy(w->stack[w->depth++],temp);
    }
    return WQ1_BAD_FILE;
}

typedef struct Parser {
    const char *p; Wq1Work *w; unsigned short row,col,depth; int error;
} Parser;
static void space(Parser *p) { while(ascii_space(*p->p)) p->p++; }
static void token(Parser *p,unsigned char c)
{ if(p->w->rpn_used>=WQ1_FORMULA_MAX) p->error=WQ1_LIMIT; else p->w->rpn[p->w->rpn_used++]=c; }
static void bytes(Parser *p,const unsigned char *b,unsigned short n)
{ unsigned short i; for(i=0;i<n;i++) token(p,b[i]); }
static void expression(Parser *p,int min_precedence);
static int address(Parser *p,unsigned char *out)
{
    const char *s=p->p,*end;unsigned short r,c,cw,rw;int abscol=0,absrow=0;
    if(*s=='$') { abscol=1;s++; }
    if(!ascii_alpha(*s)) return 0;
    while(ascii_alpha(*s)) s++;
    if(*s=='$') { absrow=1;s++; }
    if(!ascii_digit(*s)) return 0;
    if(!sheet_parse_address(p->p,&r,&c,&end)) return 0;
    p->p=end;
    cw=abscol ? c : (unsigned short)(0x8000 | ((c-p->col)&255));
    rw=absrow ? r : (unsigned short)(0x8000 | ((r-p->row)&8191));
    put16(out,cw);put16(out+2,rw);return 1;
}
static void primary(Parser *p)
{
    unsigned char ref[8],num[8];char name[24];unsigned short n,args;const WqFunction *f;
    const char *start,*end;double value;
    space(p);if(p->error) return;
    if(++p->depth>32) { p->error=WQ1_LIMIT;return; }
    if(*p->p=='+' || *p->p=='-') {
        int minus=*p->p++=='-';expression(p,4);if(minus) token(p,8);
    } else if(*p->p=='(') {
        p->p++;expression(p,1);space(p);
        if(*p->p!=')') p->error=WQ1_UNSUPPORTED;else p->p++;
    } else if(*p->p=='"') {
        p->error=WQ1_UNSUPPORTED;
    } else if(ascii_digit(*p->p) || *p->p=='.') {
        if(sheet_parse_number(p->p,&end,&value)!=1) p->error=WQ1_BAD_VALUE;
        else {
            p->p=end;
            if(value>=0 && value<=32767 && (double)(short)value==value) {
                token(p,5);put16(num,(unsigned short)value);bytes(p,num,2);
            } else { token(p,0);put_double(num,value);bytes(p,num,8); }
        }
    } else if(address(p,ref)) {
        space(p);
        if(*p->p==':') {
            p->p++;space(p);
            if(!address(p,ref+4)) p->error=WQ1_UNSUPPORTED;
            else if((unsigned int)p->w->ranges_used+8>sizeof(p->w->ranges)) p->error=WQ1_LIMIT;
            else { memcpy(p->w->ranges+p->w->ranges_used,ref,8);p->w->ranges_used+=8;token(p,2); }
        } else if((unsigned int)p->w->singles_used+4>sizeof(p->w->singles)) p->error=WQ1_LIMIT;
        else { memcpy(p->w->singles+p->w->singles_used,ref,4);p->w->singles_used+=4;token(p,1); }
    } else {
        if(*p->p=='@') p->p++;
        start=p->p;n=0;
        while(ascii_alpha(*p->p) || *p->p=='_') {
            if((unsigned int)n+1<sizeof(name)) name[n++]=ascii_upper(*p->p);
            p->p++;
        }
        name[n]=0;f=function_name(name);space(p);args=0;
        if(p->p==start || !f) p->error=WQ1_UNSUPPORTED;
        else if(*p->p!='(') {
            if(f->arity==0) token(p,f->code);else p->error=WQ1_UNSUPPORTED;
        } else {
            p->p++;space(p);
            if(*p->p!=')') while(!p->error) {
                expression(p,1);args++;space(p);
                if(*p->p!=',' && *p->p!=';') break;
                p->p++;
            }
            if(*p->p!=')' || (f->arity>=0 && args!=(unsigned short)f->arity) || args>255) p->error=WQ1_UNSUPPORTED;
            else { p->p++;token(p,f->code);if(f->arity<0) token(p,(unsigned char)args); }
        }
    }
    p->depth--;
}
static int operator_at(Parser *p,unsigned char *code,unsigned short *len)
{
    const char *s=p->p;*len=1;
    switch(*s) {
    case '=':*code=14;return 1;
    case '<':if(s[1]=='=') { *code=16;*len=2; } else if(s[1]=='>') { *code=15;*len=2; } else *code=18;return 1;
    case '>':if(s[1]=='=') { *code=17;*len=2; } else *code=19;return 1;
    case '+':*code=9;return 2;case '-':*code=10;return 2;
    case '*':*code=11;return 3;case '/':*code=12;return 3;
    case '^':*code=13;return 4;default:return 0;
    }
}
static void expression(Parser *p,int min_precedence)
{
    unsigned char code=0;unsigned short len=0;int precedence;
    primary(p);
    while(!p->error) {
        space(p);precedence=operator_at(p,&code,&len);
        if(precedence<min_precedence) break;
        p->p+=len;expression(p,precedence+(code==13 ? 0 : 1));token(p,code);
    }
}
int wq1_formula_encode(const char *text,unsigned short row,unsigned short col,
                       unsigned char *data,unsigned short capacity,
                       unsigned short *length,Wq1Work *w)
{
    Parser p;unsigned short n,rpn_end,single_end;
    w->rpn_used=w->singles_used=w->ranges_used=0;
    p.p=text;if(*p.p=='=') p.p++;p.w=w;p.row=row;p.col=col;p.depth=0;p.error=0;
    expression(&p,1);space(&p);
    if(*p.p) p.error=WQ1_UNSUPPORTED;
    if(p.error) return p.error;
    token(&p,3);if(p.error) return p.error;
    rpn_end=(unsigned short)(4+w->rpn_used);single_end=(unsigned short)(rpn_end+w->singles_used);
    n=(unsigned short)(single_end+w->ranges_used+2);
    if(n>capacity) return WQ1_LIMIT;
    put16(data,(unsigned short)(n-2));put16(data+2,rpn_end);put16(data+4,single_end);
    memcpy(data+6,w->rpn,w->rpn_used);memcpy(data+2+rpn_end,w->singles,w->singles_used);
    memcpy(data+2+single_end,w->ranges,w->ranges_used);*length=n;return WQ1_OK;
}

/* Lotus123 primary source: ImportTranslateCellReference uses signed 14-bit
 * relative coordinates and bit8000 for relative dimensions. Quattro-generated
 * Lotus files sometimes use 8-bit column/13-bit row offsets instead; only
 * apply that fallback when the ordinary target would be outside the grid.
 */
static int lotus_reference(const unsigned char *source,unsigned char *out,
                            unsigned short row,unsigned short col)
{
    unsigned short dimension,raw,maximum,origin,bits;
    long delta,target;
    for(dimension=0;dimension<2;dimension++) {
        raw=get16(source+dimension*2);maximum=dimension ? 8192 : 256;
        origin=dimension ? row : col;
        if(!(raw&0x8000)) {
            if(raw>=maximum) return WQ1_UNSUPPORTED;
            put16(out+dimension*2,raw);continue;
        }
        delta=(long)(raw&0x3fff);if(raw&0x2000) delta-=16384L;
        target=(long)origin+delta;
        if(target<0 || target>=maximum) {
            bits=(unsigned short)(raw&(maximum-1));delta=(long)bits;
            if(bits&(maximum/2)) delta-=(long)maximum;
            target=(long)origin+delta;
            if(target<0 || target>=maximum) return WQ1_UNSUPPORTED;
        }
        put16(out+dimension*2,(unsigned short)(0x8000|((unsigned short)delta&(maximum-1))));
    }
    return WQ1_OK;
}

int wq1_formula_decode_lotus(const unsigned char *data,unsigned short length,
                             unsigned short row,unsigned short col,
                             char *text,unsigned short capacity,Wq1Work *w)
{
    unsigned short at=0,used=0,single=0,range=0,take,n,p0,p1;
    unsigned char op;
    int result,ended=0;
    const WqFunction *function;
    while(at<length) {
        op=data[at++];take=0;function=0;
        if(used>=sizeof(w->rpn)) return WQ1_LIMIT;
        w->rpn[used++]=op;
        if(op==0) take=8;
        else if(op==5) take=2;
        else if(op==1 || op==2) {
            take=op==1 ? 4 : 8;
            if(take>length-at) return WQ1_BAD_FILE;
            if(op==1) {
                if((unsigned int)single+4>sizeof(w->singles)) return WQ1_LIMIT;
                result=lotus_reference(data+at,w->singles+single,row,col);single+=4;
            } else {
                if((unsigned int)range+8>sizeof(w->ranges)) return WQ1_LIMIT;
                result=lotus_reference(data+at,w->ranges+range,row,col);
                if(!result) result=lotus_reference(data+at+4,w->ranges+range+4,row,col);
                range+=8;
            }
            if(result) return result;
            at=(unsigned short)(at+take);continue;
        } else if(op==3) {
            if(at!=length) return WQ1_BAD_FILE;
            ended=1;break;
        } else if(op==6) return WQ1_UNSUPPORTED; /* NUL text constants */
        else if(op==4 || (op>=8 && op<=23)) take=0;
        else {
            function=function_code(op);if(!function) return WQ1_UNSUPPORTED;
            if(function->arity<0) take=1;
        }
        if(take>length-at) return WQ1_BAD_FILE;
        if(take>sizeof(w->rpn)-used) return WQ1_LIMIT;
        memcpy(w->rpn+used,data+at,take);used=(unsigned short)(used+take);
        at=(unsigned short)(at+take);
    }
    if(!ended) return WQ1_BAD_FILE;
    p0=(unsigned short)(4+used);p1=(unsigned short)(p0+single);
    n=(unsigned short)(p1+range+2);if(n>sizeof(w->record)) return WQ1_LIMIT;
    /* All original inline data has been consumed before record is reused. */
    put16(w->record,(unsigned short)(n-2));put16(w->record+2,p0);put16(w->record+4,p1);
    memcpy(w->record+6,w->rpn,used);memcpy(w->record+2+p0,w->singles,single);
    memcpy(w->record+2+p1,w->ranges,range);
    return wq1_formula_decode(w->record,n,row,col,text,capacity,w);
}
