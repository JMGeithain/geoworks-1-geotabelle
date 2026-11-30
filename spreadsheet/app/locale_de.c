/* German presentation layer for GeoTabelle; see locale_de.h. C89, no libc
 * beyond the freestanding string helpers linked into the native build. */
#include "locale_de.h"
#include "../engine/sheet.h"
#include <string.h>

typedef struct DeName { const char *german, *english; } DeName;

/* Order matters only for readability; lookups compare whole words. */
static const DeName names[] = {
    {"SUMME", "SUM"}, {"MITTELWERT", "AVERAGE"}, {"MIN", "MIN"},
    {"MAX", "MAX"}, {"ANZAHL", "COUNT"}, {"WENN", "IF"}, {"ABS", "ABS"},
    {"WURZEL", "SQRT"}, {"RUNDEN", "ROUND"}, {"GANZZAHL", "INT"},
    {"REST", "MOD"}, {"UND", "AND"}, {"ODER", "OR"}, {"NICHT", "NOT"},
    {"PI", "PI"}, {"WAHR", "TRUE"}, {"FALSCH", "FALSE"}, {0, 0}
};

typedef struct Out { char *p; unsigned short length, capacity; int overflow; } Out;

static void put(Out *o, char c)
{
    if (o->length + 1 < o->capacity) { o->p[o->length++] = c; o->p[o->length] = 0; }
    else o->overflow = 1;
}
static void put_text(Out *o, const char *s) { while (*s) put(o, *s++); }
static int is_digit(char c) { return c >= '0' && c <= '9'; }
static int is_letter(char c)
{ return (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || c == '_'; }
static char upper(char c) { return (char)(c >= 'a' && c <= 'z' ? c - 'a' + 'A' : c); }

/* Compare a word (not terminated) case-insensitively with a name. */
static int same_word(const char *word, unsigned short length, const char *name)
{
    unsigned short i;
    for (i = 0; i < length; ++i) if (!name[i] || upper(word[i]) != name[i]) return 0;
    return name[length] == 0;
}
static const char *lookup(const char *word, unsigned short length, int to_english)
{
    const DeName *n;
    for (n = names; n->german; ++n)
        if (same_word(word, length, to_english ? n->german : n->english))
            return to_english ? n->english : n->german;
    return 0;
}

/* Shared formula scanner. to_english: German input -> canonical, otherwise
 * canonical -> German display. String literals are copied verbatim. */
static void formula(const char *s, Out *o, int to_english)
{
    const char *start, *name;
    unsigned short length;
    while (*s) {
        if (*s == '"') {
            put(o, *s++);
            while (*s) {
                if (*s == '"') {
                    put(o, *s++);
                    if (*s == '"') { put(o, *s++); continue; }
                    break;
                }
                put(o, *s++);
            }
        } else if (is_letter(*s) || *s == '$') {
            /* A word, a cell reference (A1, $B$2) or a function name. */
            start = s;
            while (is_letter(*s) || *s == '$') ++s;
            if (is_digit(*s)) {
                while (is_digit(*s) || *s == '$') ++s;
                while (start < s) put(o, *start++);
                continue;
            }
            length = (unsigned short)(s - start);
            name = *start == '$' ? 0 : lookup(start, length, to_english);
            if (name) put_text(o, name);
            else while (start < s) put(o, *start++);
        } else if (is_digit(*s) || (*s == '.' && is_digit(s[1]))) {
            /* Numeric literal: decimal separator is converted. */
            while (is_digit(*s)) put(o, *s++);
            if ((*s == '.' || (to_english && *s == ',')) && is_digit(s[1])) {
                put(o, to_english ? '.' : ',');
                ++s;
                while (is_digit(*s)) put(o, *s++);
            }
            if ((*s == 'E' || *s == 'e') &&
                (is_digit(s[1]) || ((s[1] == '+' || s[1] == '-') && is_digit(s[2])))) {
                put(o, 'E'); ++s;
                if (*s == '+' || *s == '-') put(o, *s++);
                while (is_digit(*s)) put(o, *s++);
            }
        } else if (to_english && *s == ';') {
            put(o, ','); ++s;
        } else if (!to_english && *s == ',') {
            put(o, ';'); ++s;
        } else put(o, *s++);
    }
}

/* Parse a German (or plain English) number with optional thousands dots,
 * decimal comma, exponent and a %, EUR or Euro suffix. Builds the canonical
 * digits in o. Returns 1 if the whole input is such a number. */
static int number(const char *s, Out *o, unsigned char *format, unsigned char *decimals)
{
    char integer[48], fraction[48];
    unsigned short ni, nf, i, run, first, groups;
    int negative, percent, currency, shift, e, has_exponent, exponent_negative;
    const char *p;
    while (*s == ' ') ++s;
    negative = 0;
    if (*s == '+' || *s == '-') negative = *s++ == '-';
    /* Integer part: digits, possibly grouped by dots (1.234.567). */
    ni = nf = 0; run = first = groups = 0;
    for (p = s; is_digit(*p) || *p == '.'; ++p) {}
    for (i = 0; s + i < p; ++i) if (s[i] == '.') ++groups;
    if (groups) {
        /* Thousands grouping needs 1-3 leading digits and groups of three. */
        for (i = 0; s + i < p && s[i] != '.'; ++i) {}
        first = i; run = 0;
        for (++i; s + i <= p; ++i) {
            if (s + i == p || s[i] == '.') { if (run != 3) break; run = 0; }
            else ++run;
        }
        if (first >= 1 && first <= 3 && s[0] != '0' && s + i > p) {
            for (; s < p; ++s) if (*s != '.') {
                if (ni + 1u >= sizeof(integer)) return 0;
                integer[ni++] = *s;
            }
        } else if (groups == 1 && *p != ',') {
            /* A single dot without a group of three: English decimal point. */
            for (; *s != '.'; ++s) { if (ni + 1u >= sizeof(integer)) return 0; integer[ni++] = *s; }
            for (++s; s < p; ++s) { if (nf + 1u >= sizeof(fraction)) return 0; fraction[nf++] = *s; }
        } else return 0;
    } else {
        for (; s < p; ++s) { if (ni + 1u >= sizeof(integer)) return 0; integer[ni++] = *s; }
    }
    if (*s == ',' && !nf) {
        for (++s; is_digit(*s); ++s) { if (nf + 1u >= sizeof(fraction)) return 0; fraction[nf++] = *s; }
    }
    if (!ni && !nf) return 0;
    has_exponent = 0; exponent_negative = 0; e = 0;
    if ((*s == 'E' || *s == 'e') &&
        (is_digit(s[1]) || ((s[1] == '+' || s[1] == '-') && is_digit(s[2])))) {
        has_exponent = 1; ++s;
        if (*s == '+' || *s == '-') exponent_negative = *s++ == '-';
        for (; is_digit(*s); ++s) if (e < 1000) e = e * 10 + *s - '0';
        if (exponent_negative) e = -e;
    }
    while (*s == ' ') ++s;
    percent = currency = 0;
    if (*s == '%') { percent = 1; ++s; }
    else if ((unsigned char)*s == DE_EURO) { currency = 1; ++s; }
    else if (upper(s[0]) == 'E' && upper(s[1]) == 'U' && upper(s[2]) == 'R') { currency = 1; s += 3; }
    while (*s == ' ') ++s;
    if (*s) return 0;
    if (negative) put(o, '-');
    if (percent && !has_exponent) {
        /* Shift the decimal point two places to the left. */
        shift = (int)ni - 2;
        if (shift <= 0) {
            put(o, '0'); put(o, '.');
            for (e = shift; e < 0; ++e) put(o, '0');
            for (i = 0; i < ni; ++i) put(o, integer[i]);
        } else {
            for (i = 0; i < (unsigned short)shift; ++i) put(o, integer[i]);
            put(o, '.');
            for (; i < ni; ++i) put(o, integer[i]);
        }
        for (i = 0; i < nf; ++i) put(o, fraction[i]);
    } else {
        if (!ni) put(o, '0');
        for (i = 0; i < ni; ++i) put(o, integer[i]);
        if (nf) { put(o, '.'); for (i = 0; i < nf; ++i) put(o, fraction[i]); }
        if (has_exponent) {
            if (percent) e -= 2;
            put(o, 'E');
            if (e < 0) { put(o, '-'); e = -e; }
            if (e >= 100) put(o, (char)('0' + e / 100 % 10));
            if (e >= 10) put(o, (char)('0' + e / 10 % 10));
            put(o, (char)('0' + e % 10));
        }
    }
    if (percent) { *format = SHEET_FMT_PERCENT; *decimals = (unsigned char)(nf > 10 ? 10 : nf); }
    else if (currency) { *format = SHEET_FMT_CURRENCY; *decimals = 2; }
    return 1;
}

int de_input(const char *input, char *output, unsigned short capacity,
             unsigned char *format, unsigned char *decimals)
{
    Out o;
    unsigned char f, d;
    if (!capacity) return 1;
    o.p = output; o.length = 0; o.capacity = capacity; o.overflow = 0;
    output[0] = 0; f = DE_NO_FORMAT; d = 0;
    if (!input) input = "";
    if (*input == '=') formula(input, &o, 1);
    else if (*input == '\'' || !number(input, &o, &f, &d)) {
        o.length = 0; output[0] = 0; o.overflow = 0; f = DE_NO_FORMAT;
        put_text(&o, input);
    }
    if (format) *format = f;
    if (decimals) *decimals = d;
    return o.overflow;
}

int de_display(const char *canonical, unsigned char kind, char *output,
               unsigned short capacity)
{
    Out o;
    const char *s;
    if (!capacity) return 1;
    o.p = output; o.length = 0; o.capacity = capacity; o.overflow = 0;
    output[0] = 0;
    if (!canonical) return 0;
    if (kind == SHEET_CELL_FORMULA || kind == SHEET_CELL_EXTERNAL ||
        (kind == SHEET_CELL_EMPTY && *canonical == '=')) formula(canonical, &o, 0);
    else if (kind == SHEET_CELL_NUMBER) {
        for (s = canonical; *s; ++s) put(&o, *s == '.' ? ',' : *s);
    } else put_text(&o, canonical);
    return o.overflow;
}

void de_number(char *text, unsigned short capacity, unsigned char format)
{
    char result[96], digits[64];
    Out o;
    const char *s;
    unsigned short n, i, lead;
    int negative, currency;
    if (!text || !capacity || !text[0] || text[0] == '#') return;
    o.p = result; o.length = 0; o.capacity = sizeof(result); o.overflow = 0; result[0] = 0;
    s = text; negative = currency = 0;
    if (*s == '-') { negative = 1; ++s; }
    if (*s == '$') { currency = 1; ++s; }
    for (n = 0; is_digit(s[n]) && n + 1u < sizeof(digits); ++n) digits[n] = s[n];
    if (!n) return;
    s += n;
    if (negative) put(&o, '-');
    if (format == SHEET_FMT_FIXED || format == SHEET_FMT_CURRENCY) {
        lead = (unsigned short)(n % 3 ? n % 3 : 3);
        for (i = 0; i < n; ++i) {
            if (i && i >= lead && (i - lead) % 3 == 0) put(&o, '.');
            put(&o, digits[i]);
        }
    } else for (i = 0; i < n; ++i) put(&o, digits[i]);
    for (; *s; ++s) put(&o, *s == '.' ? ',' : *s);
    if (currency) { put(&o, ' '); put(&o, (char)DE_EURO); }
    if (o.overflow) return;
    if (o.length + 1 > capacity) return;
    memcpy(text, result, o.length + 1);
}

const char *de_error_text(unsigned char error)
{
    switch (error) {
    case SHEET_ERR_NONE: return "";
    case SHEET_ERR_VALUE: return "#WERT!";
    case SHEET_ERR_DIV0: return "#DIV/0!";
    case SHEET_ERR_REF: return "#BEZUG!";
    case SHEET_ERR_NAME: return "#NAME?";
    case SHEET_ERR_NUM: return "#ZAHL!";
    case SHEET_ERR_CYCLE: return "#ZIRKEL!";
    case SHEET_ERR_LIMIT: return "#GRENZE!";
    default: return "#FORMEL!";
    }
}

void de_format_cell(struct Sheet *sheet, unsigned short row, unsigned short col,
                    char *output, unsigned short capacity)
{
    SheetValue v;
    const SheetCell *cell;
    const char *text;
    unsigned short i;
    if (!capacity) return;
    output[0] = 0;
    v = sheet_value(sheet, row, col);
    if (v.kind == SHEET_VALUE_ERROR) {
        text = de_error_text(v.error);
        for (i = 0; text[i] && i + 1u < capacity; ++i) output[i] = text[i];
        output[i] = 0;
        return;
    }
    sheet_format(sheet, row, col, output, capacity);
    if (v.kind == SHEET_VALUE_NUMBER) {
        cell = sheet_get(sheet, row, col);
        de_number(output, capacity, cell ? cell->format : SHEET_FMT_GENERAL);
    }
}
