#include "sheet.h"
#include <string.h>
#ifndef SHEET_NO_LIBM
#include <math.h>
#endif

#define CELL_VISITING 1
#define CELL_DONE 2
#define NUM_LIMIT 1.0e300

typedef struct Parser {
    Sheet *sheet;
    const char *p;
    unsigned short evaluation_depth, parse_depth;
    unsigned char syntax_error;
} Parser;

typedef struct Aggregate {
    double sum, minimum, maximum;
    unsigned short count, true_count;
    unsigned char error, warning;
} Aggregate;

typedef struct Buffer {
    char *p;
    unsigned short length, capacity;
} Buffer;

static SheetValue evaluate_cell(Sheet *, SheetCell *, unsigned short);
static SheetValue expression(Parser *, int);

static int is_space(char c)
{
    return c == ' ' || c == '\t' || c == '\r' || c == '\n';
}

static int is_digit(char c)
{
    return c >= '0' && c <= '9';
}

static char upper(char c)
{
    return c >= 'a' && c <= 'z' ? (char)(c - 'a' + 'A') : c;
}

static int is_alpha(char c)
{
    c = upper(c);
    return c >= 'A' && c <= 'Z';
}

static double absolute(double n)
{
    return n < 0.0 ? -n : n;
}

static int finite_number(double n)
{
    return n == n && n <= NUM_LIMIT && n >= -NUM_LIMIT;
}

static SheetValue blank_value(void)
{
    SheetValue v;
    memset(&v, 0, sizeof(v));
    return v;
}

static SheetValue error_value(unsigned char error)
{
    SheetValue v;
    v = blank_value();
    v.kind = SHEET_VALUE_ERROR;
    v.error = error;
    return v;
}

static SheetValue number_value(double n)
{
    SheetValue v;
    if (!finite_number(n)) return error_value(SHEET_ERR_NUM);
    v = blank_value();
    v.kind = SHEET_VALUE_NUMBER;
    v.number = n;
    return v;
}

static SheetValue syntax_error(Parser *p, unsigned char error)
{
    if (!p->syntax_error) p->syntax_error = error;
    return error_value(error);
}

static void skip_space(Parser *p)
{
    while (is_space(*p->p)) ++p->p;
}

/* Locale-independent decimal parser. It never calls strtod or DOS services. */
static int decimal(const char *p, const char **end, double *number, int sign)
{
    const char *start, *exponent_start;
    double n;
    int negative, digits, fraction, exponent, exponent_negative, i;
    start = p;
    negative = 0;
    if (sign && (*p == '+' || *p == '-')) {
        negative = *p == '-';
        ++p;
    }
    n = 0.0;
    digits = 0;
    fraction = 0;
    while (is_digit(*p)) {
        n = n * 10.0 + (double)(*p++ - '0');
        ++digits;
    }
    if (*p == '.') {
        ++p;
        while (is_digit(*p)) {
            n = n * 10.0 + (double)(*p++ - '0');
            ++digits;
            ++fraction;
        }
    }
    if (!digits) {
        *end = start;
        return 0;
    }
    exponent = 0;
    exponent_negative = 0;
    if (*p == 'e' || *p == 'E') {
        exponent_start = p++;
        if (*p == '+' || *p == '-') exponent_negative = *p++ == '-';
        if (!is_digit(*p)) p = exponent_start;
        else {
            while (is_digit(*p)) {
                if (exponent < 10000) exponent = exponent * 10 + *p - '0';
                ++p;
            }
        }
    }
    if (exponent_negative) exponent = -exponent;
    exponent -= fraction;
    if (exponent > 600 || exponent < -600 || !finite_number(n)) {
        *end = p;
        return -1;
    }
    if (exponent > 0) for (i = 0; i < exponent; ++i) {
        n *= 10.0;
        /* Repeated binary floating multiplication may overshoot the exact
         * decimal boundary by a handful of ulps (notably 1e300). */
        if (n > NUM_LIMIT && n <= NUM_LIMIT * 1.00000000000001) n = NUM_LIMIT;
        if (!finite_number(n)) { *end = p; return -1; }
    }
    else for (i = 0; i > exponent; --i) n /= 10.0;
    if (negative) n = -n;
    *number = n;
    *end = p;
    return 1;
}

int sheet_parse_number(const char *text, const char **end, double *number)
{
    while (is_space(*text)) ++text;
    return decimal(text, end, number, 1);
}

int sheet_parse_address(const char *text, unsigned short *row,
                        unsigned short *col, const char **end)
{
    const char *p;
    unsigned long r, c;
    int letters;
    p = text;
    c = 0;
    letters = 0;
    if (*p == '$') ++p;
    while (is_alpha(*p)) {
        c = c * 26UL + (unsigned long)(upper(*p++) - 'A' + 1);
        ++letters;
        if (c > SHEET_MAX_COLS) return 0;
    }
    if (!letters) return 0;
    if (*p == '$') ++p;
    r = 0;
    if (!is_digit(*p) || *p == '0') return 0;
    while (is_digit(*p)) {
        r = r * 10UL + (unsigned long)(*p++ - '0');
        if (r > SHEET_MAX_ROWS) return 0;
    }
    if (row) *row = (unsigned short)(r - 1);
    if (col) *col = (unsigned short)(c - 1);
    if (end) *end = p;
    return 1;
}

static void buffer_char(Buffer *b, char c)
{
    if (b->capacity && b->length + 1 < b->capacity) {
        b->p[b->length++] = c;
        b->p[b->length] = 0;
    }
}

static void buffer_text(Buffer *b, const char *text)
{
    while (*text) buffer_char(b, *text++);
}

static void buffer_unsigned(Buffer *b, unsigned long n)
{
    char temp[12];
    int i;
    i = 0;
    do {
        temp[i++] = (char)('0' + n % 10UL);
        n /= 10UL;
    } while (n && i < 11);
    while (i) buffer_char(b, temp[--i]);
}

void sheet_address(unsigned short row, unsigned short col,
                   char *output, unsigned short capacity)
{
    Buffer b;
    char letters[4];
    unsigned short n;
    int i;
    b.p = output; b.capacity = capacity; b.length = 0;
    if (capacity) output[0] = 0;
    if (row >= SHEET_MAX_ROWS || col >= SHEET_MAX_COLS) {
        buffer_text(&b, "#REF!");
        return;
    }
    n = (unsigned short)(col + 1);
    i = 0;
    do {
        --n;
        letters[i++] = (char)('A' + n % 26);
        n = (unsigned short)(n / 26);
    } while (n);
    while (i) buffer_char(&b, letters[--i]);
    buffer_unsigned(&b, (unsigned long)row + 1UL);
}

int sheet_parse_range(const char *text, SheetRange *range)
{
    const char *p;
    SheetRange r;
    unsigned short swap;
    p = text;
    while (is_space(*p)) ++p;
    if (!sheet_parse_address(p, &r.row0, &r.col0, &p)) return 0;
    while (is_space(*p)) ++p;
    r.row1 = r.row0; r.col1 = r.col0;
    if (*p == ':') {
        ++p;
        while (is_space(*p)) ++p;
        if (!sheet_parse_address(p, &r.row1, &r.col1, &p)) return 0;
        while (is_space(*p)) ++p;
    }
    if (*p) return 0;
    if (r.row0 > r.row1) { swap = r.row0; r.row0 = r.row1; r.row1 = swap; }
    if (r.col0 > r.col1) { swap = r.col0; r.col0 = r.col1; r.col1 = swap; }
    *range = r;
    return 1;
}

static SheetCell *find_cell(Sheet *sheet, unsigned short row, unsigned short col)
{
    unsigned short i;
    for (i = 0; i < SHEET_MAX_CELLS; ++i)
        if (sheet->cells[i].kind && sheet->cells[i].row == row && sheet->cells[i].col == col)
            return &sheet->cells[i];
    return 0;
}

const SheetCell *sheet_get(const Sheet *sheet, unsigned short row, unsigned short col)
{
    unsigned short i;
    for (i = 0; i < SHEET_MAX_CELLS; ++i)
        if (sheet->cells[i].kind && sheet->cells[i].row == row && sheet->cells[i].col == col)
            return &sheet->cells[i];
    return 0;
}

const SheetCell *sheet_cell_at(const Sheet *sheet, unsigned short slot)
{
    if (slot >= SHEET_MAX_CELLS || !sheet->cells[slot].kind) return 0;
    return &sheet->cells[slot];
}

static SheetCell *allocate_cell(Sheet *sheet, unsigned short row, unsigned short col)
{
    SheetCell *cell;
    unsigned short i;
    cell = find_cell(sheet, row, col);
    if (cell) return cell;
    for (i = 0; i < SHEET_MAX_CELLS; ++i) if (!sheet->cells[i].kind) {
        cell = &sheet->cells[i];
        memset(cell, 0, sizeof(*cell));
        cell->row = row; cell->col = col;
        cell->kind = SHEET_CELL_TEXT;
        cell->decimals = 2;
        sheet_default_appearance(&cell->appearance);
        ++sheet->count;
        return cell;
    }
    return 0;
}

static void touch(Sheet *sheet)
{
    ++sheet->revision;
    sheet->modified = 1;
    sheet->dirty = 1;
}

void sheet_init(Sheet *sheet)
{
    memset(sheet, 0, sizeof(*sheet));
}

int sheet_set(Sheet *sheet, unsigned short row, unsigned short col, const char *input)
{
    SheetCell *cell;
    const char *p, *end, *stored;
    double n;
    size_t length;
    unsigned char kind;
    int numeric;
    if (row >= SHEET_MAX_ROWS || col >= SHEET_MAX_COLS) return SHEET_BAD_ADDRESS;
    if (!input) input = "";
    length = strlen(input);
    if (length > SHEET_TEXT_MAX) return SHEET_TEXT_TOO_LONG;
    cell = find_cell(sheet, row, col);
    if (!length) {
        if (cell) { memset(cell, 0, sizeof(*cell)); --sheet->count; touch(sheet); }
        return SHEET_OK;
    }
    kind = SHEET_CELL_TEXT;
    stored = input;
    n = 0.0;
    if (*input == '=') kind = SHEET_CELL_FORMULA;
    else if (*input == '\'') stored = input + 1;
    else {
        p = input;
        while (is_space(*p)) ++p;
        numeric = decimal(p, &end, &n, 1);
        while (is_space(*end)) ++end;
        if (numeric == -1 && !*end) return SHEET_BAD_NUMBER;
        if (numeric == 1 && !*end) kind = SHEET_CELL_NUMBER;
    }
    if (!cell) cell = allocate_cell(sheet, row, col);
    if (!cell) return SHEET_FULL;
    cell->warning = 0;
    cell->error = 0;
    cell->result_text = 0;
    cell->result_length = 0;
    cell->result_escaped = 0;
    cell->kind = kind;
    if (kind == SHEET_CELL_NUMBER) cell->number = n;
    memmove(cell->text, stored, strlen(stored) + 1);
    touch(sheet);
    return SHEET_OK;
}

int sheet_set_number(Sheet *sheet, unsigned short row, unsigned short col, double number)
{
    SheetCell *cell;
    if (row >= SHEET_MAX_ROWS || col >= SHEET_MAX_COLS) return SHEET_BAD_ADDRESS;
    if (!finite_number(number)) return SHEET_BAD_NUMBER;
    cell = allocate_cell(sheet, row, col);
    if (!cell) return SHEET_FULL;
    cell->kind = SHEET_CELL_NUMBER;
    cell->number = number;
    cell->warning = 0;
    sheet_format_number(number, SHEET_FMT_GENERAL, 2, cell->text, SHEET_TEXT_MAX + 1);
    touch(sheet);
    return SHEET_OK;
}

int sheet_set_text(Sheet *sheet, unsigned short row, unsigned short col, const char *text)
{
    SheetCell *cell;
    if (row >= SHEET_MAX_ROWS || col >= SHEET_MAX_COLS) return SHEET_BAD_ADDRESS;
    if (!text) text = "";
    if (strlen(text) > SHEET_TEXT_MAX) return SHEET_TEXT_TOO_LONG;
    cell = allocate_cell(sheet, row, col);
    if (!cell) return SHEET_FULL;
    cell->kind = SHEET_CELL_TEXT;
    cell->warning = 0;
    memmove(cell->text, text, strlen(text) + 1);
    touch(sheet);
    return SHEET_OK;
}

int sheet_set_external(Sheet *sheet, unsigned short row, unsigned short col,
                       const char *description, double cached_number)
{
    SheetCell *cell;
    if (row >= SHEET_MAX_ROWS || col >= SHEET_MAX_COLS) return SHEET_BAD_ADDRESS;
    if (!description) description = "=UNSUPPORTED_WQ1_FORMULA()";
    if (strlen(description) > SHEET_TEXT_MAX) return SHEET_TEXT_TOO_LONG;
    if (!finite_number(cached_number)) return SHEET_BAD_NUMBER;
    cell = allocate_cell(sheet, row, col);
    if (!cell) return SHEET_FULL;
    cell->kind = SHEET_CELL_EXTERNAL;
    cell->number = cached_number;
    cell->warning = 1;
    memmove(cell->text, description, strlen(description) + 1);
    touch(sheet);
    return SHEET_OK;
}

int sheet_set_format(Sheet *sheet, unsigned short row, unsigned short col,
                     unsigned char format, unsigned char decimals)
{
    SheetCell *cell;
    if (row >= SHEET_MAX_ROWS || col >= SHEET_MAX_COLS) return SHEET_BAD_ADDRESS;
    if (format > SHEET_FMT_SCIENTIFIC || decimals > 10) return SHEET_BAD_NUMBER;
    cell = allocate_cell(sheet, row, col);
    if (!cell) return SHEET_FULL;
    cell->format = format; cell->decimals = decimals;
    touch(sheet);
    return SHEET_OK;
}

void sheet_default_appearance(SheetAppearance *appearance)
{
    if (!appearance) return;
    memset(appearance, 0, sizeof(*appearance));
    appearance->background = 15;
}

int sheet_set_appearance(Sheet *sheet, unsigned short row, unsigned short col,
                         const SheetAppearance *appearance)
{
    SheetCell *cell;
    if (!sheet || !appearance || row >= SHEET_MAX_ROWS || col >= SHEET_MAX_COLS)
        return SHEET_BAD_ADDRESS;
    if ((appearance->point_size && (appearance->point_size < 4 || appearance->point_size > 72)) ||
        appearance->flags > 15 || appearance->alignment > 3 || appearance->foreground > 15 ||
        appearance->background > 15 || appearance->border > 15)
        return SHEET_BAD_NUMBER;
    cell = allocate_cell(sheet, row, col);
    if (!cell) return SHEET_FULL;
    memmove(&cell->appearance, appearance, sizeof(*appearance));
    touch(sheet);
    return SHEET_OK;
}

static SheetValue numeric_value(SheetValue v)
{
    if (v.kind == SHEET_VALUE_BLANK) {
        v.kind = SHEET_VALUE_NUMBER; v.number = 0.0;
    } else if (v.kind != SHEET_VALUE_NUMBER && v.kind != SHEET_VALUE_ERROR)
        return error_value(SHEET_ERR_VALUE);
    return v;
}

static void aggregate_value(Parser *p, Aggregate *a, SheetValue v, int active)
{
    unsigned short i;
    SheetCell *cell;
    if (!active || a->error) return;
    a->warning = (unsigned char)(a->warning | v.warning);
    if (v.kind == SHEET_VALUE_ERROR) { a->error = v.error; return; }
    if (v.kind == SHEET_VALUE_RANGE) {
        for (i = 0; i < SHEET_MAX_CELLS; ++i) {
            cell = &p->sheet->cells[i];
            if (cell->kind && cell->row >= v.range.row0 && cell->row <= v.range.row1 &&
                cell->col >= v.range.col0 && cell->col <= v.range.col1)
                aggregate_value(p, a, evaluate_cell(p->sheet, cell, p->evaluation_depth + 1), 1);
        }
    } else if (v.kind == SHEET_VALUE_NUMBER) {
        if (!a->count || v.number < a->minimum) a->minimum = v.number;
        if (!a->count || v.number > a->maximum) a->maximum = v.number;
        a->sum += v.number;
        ++a->count;
        if (v.number != 0.0) ++a->true_count;
        if (!finite_number(a->sum)) a->error = SHEET_ERR_NUM;
    }
}

static int consume_separator(Parser *p)
{
    skip_space(p);
    if (*p->p == ',' || *p->p == ';') { ++p->p; return 1; }
    return 0;
}

static double integer_floor(double n)
{
    double x;
    unsigned long whole, remainder;
    x = absolute(n);
    if (x < 1.0e16) {
        whole = (unsigned long)(x / 1.0e8);
        remainder = (unsigned long)(x - (double)whole * 1.0e8);
        x = (double)whole * 1.0e8 + (double)remainder;
    }
    if (n < 0.0) return -x - (x == -n ? 0.0 : 1.0);
    return x;
}

static SheetValue function_call(Parser *p, const char *name, int active)
{
    SheetValue condition, yes, no, v, second;
    Aggregate a;
    double n, scale, x, guess, exponent;
    unsigned long whole, remainder;
    int selected, digits, i;
    skip_space(p);
    if (*p->p != '(') return syntax_error(p, SHEET_ERR_NAME);
    ++p->p;
    if (!strcmp(name, "IF")) {
        condition = numeric_value(expression(p, active));
        if (!consume_separator(p)) return syntax_error(p, SHEET_ERR_PARSE);
        selected = active && condition.kind != SHEET_VALUE_ERROR && condition.number != 0.0;
        yes = expression(p, selected);
        if (!consume_separator(p)) return syntax_error(p, SHEET_ERR_PARSE);
        no = expression(p, active && condition.kind != SHEET_VALUE_ERROR && !selected);
        skip_space(p);
        if (*p->p != ')') return syntax_error(p, SHEET_ERR_PARSE);
        ++p->p;
        if (!active) return blank_value();
        if (condition.kind == SHEET_VALUE_ERROR) return condition;
        v = selected ? yes : no;
        v.warning = (unsigned char)(v.warning | condition.warning);
        return v;
    }
    if (!strcmp(name, "PI")) {
        skip_space(p);
        if (*p->p != ')') return syntax_error(p, SHEET_ERR_PARSE);
        ++p->p;
        return active ? number_value(3.141592653589793) : blank_value();
    }
    if (!strcmp(name, "ABS") || !strcmp(name, "SQRT") || !strcmp(name, "ROUND") ||
        !strcmp(name, "INT") || !strcmp(name, "NOT") || !strcmp(name, "MOD")) {
        v = numeric_value(expression(p, active));
        second = number_value(0.0);
        if (!strcmp(name, "ROUND") || !strcmp(name, "MOD")) {
            if (!consume_separator(p)) return syntax_error(p, SHEET_ERR_PARSE);
            second = numeric_value(expression(p, active));
        }
        skip_space(p);
        if (*p->p != ')') return syntax_error(p, SHEET_ERR_PARSE);
        ++p->p;
        if (!active) return blank_value();
        if (v.kind == SHEET_VALUE_ERROR) return v;
        if (second.kind == SHEET_VALUE_ERROR) return second;
        n = v.number;
        if (!strcmp(name, "ABS")) n = absolute(n);
        else if (!strcmp(name, "NOT")) n = n == 0.0 ? 1.0 : 0.0;
        else if (!strcmp(name, "INT")) n = integer_floor(n);
        else if (!strcmp(name, "MOD")) {
            if (second.number == 0.0) return error_value(SHEET_ERR_DIV0);
            x = n / second.number;
            if (!finite_number(x)) return error_value(SHEET_ERR_NUM);
            n -= second.number * integer_floor(x);
        }
        else if (!strcmp(name, "SQRT")) {
            if (n < 0.0) return error_value(SHEET_ERR_NUM);
            if (n > 0.0) {
                x = n; scale = 1.0;
                while (x > 4.0) { x *= 0.25; scale *= 2.0; }
                while (x < 1.0) { x *= 4.0; scale *= 0.5; }
                guess = (x + 1.0) * 0.5;
                for (i = 0; i < 12; ++i) guess = (guess + x / guess) * 0.5;
                n = guess * scale;
            }
        } else {
            exponent = second.number;
            if (exponent < -10.0 || exponent > 10.0 || exponent != (double)(int)exponent)
                return error_value(SHEET_ERR_NUM);
            digits = (int)exponent; scale = 1.0;
            for (i = 0; i < digits; ++i) scale *= 10.0;
            for (i = 0; i > digits; --i) scale *= 0.1;
            x = absolute(n * scale);
            if (!finite_number(x)) return error_value(SHEET_ERR_NUM);
            if (x < 1.0e16) {
                whole = (unsigned long)(x / 1.0e8);
                remainder = (unsigned long)(x - (double)whole * 1.0e8 + 0.5);
                x = (double)whole * 1.0e8 + (double)remainder;
            }
            n = x / scale;
            if (v.number < 0.0) n = -n;
        }
        v.number = n;
        v.warning = (unsigned char)(v.warning | second.warning);
        return finite_number(n) ? v : error_value(SHEET_ERR_NUM);
    }
    if (strcmp(name, "SUM") && strcmp(name, "AVERAGE") && strcmp(name, "MIN") &&
        strcmp(name, "MAX") && strcmp(name, "COUNT") && strcmp(name, "AND") && strcmp(name, "OR"))
        return syntax_error(p, SHEET_ERR_NAME);
    memset(&a, 0, sizeof(a));
    skip_space(p);
    if (*p->p != ')') {
        do {
            v = expression(p, active);
            aggregate_value(p, &a, v, active);
        } while (consume_separator(p));
    }
    skip_space(p);
    if (*p->p != ')') return syntax_error(p, SHEET_ERR_PARSE);
    ++p->p;
    if (!active) return blank_value();
    if (a.error) return error_value(a.error);
    if (!strcmp(name, "AND") || !strcmp(name, "OR")) {
        if (!a.count) return error_value(SHEET_ERR_VALUE);
        n = !strcmp(name, "AND") ? a.true_count == a.count : a.true_count != 0;
    } else if (!strcmp(name, "COUNT")) n = (double)a.count;
    else if (!strcmp(name, "AVERAGE")) {
        if (!a.count) return error_value(SHEET_ERR_DIV0);
        n = a.sum / (double)a.count;
    } else if (!strcmp(name, "MIN")) n = a.minimum;
    else if (!strcmp(name, "MAX")) n = a.maximum;
    else n = a.sum;
    v = number_value(n); v.warning = a.warning;
    return v;
}

static SheetValue primary(Parser *p, int active)
{
    SheetValue v;
    const char *start, *end;
    unsigned short row, col, row1, col1, swap;
    char name[17];
    double n;
    int numeric, i;
    skip_space(p);
    if (*p->p == '(') {
        ++p->p;
        v = expression(p, active);
        skip_space(p);
        if (*p->p != ')') return syntax_error(p, SHEET_ERR_PARSE);
        ++p->p;
        return v;
    }
    if (*p->p == '"') {
        v = blank_value();
        v.kind = SHEET_VALUE_TEXT;
        v.text = ++p->p;
        start = p->p;
        while (*p->p) {
            if (*p->p == '"') {
                if (p->p[1] == '"') { v.escaped = 1; p->p += 2; continue; }
                v.length = (unsigned short)(p->p - start);
                ++p->p;
                return active ? v : blank_value();
            }
            ++p->p;
        }
        return syntax_error(p, SHEET_ERR_PARSE);
    }
    numeric = decimal(p->p, &end, &n, 0);
    if (numeric) {
        p->p = end;
        if (numeric < 0) return active ? error_value(SHEET_ERR_NUM) : blank_value();
        return active ? number_value(n) : blank_value();
    }
    start = p->p;
    if (sheet_parse_address(start, &row, &col, &end)) {
        p->p = end;
        skip_space(p);
        if (*p->p == ':') {
            ++p->p; skip_space(p);
            if (!sheet_parse_address(p->p, &row1, &col1, &end)) return syntax_error(p, SHEET_ERR_REF);
            p->p = end;
            if (row > row1) { swap = row; row = row1; row1 = swap; }
            if (col > col1) { swap = col; col = col1; col1 = swap; }
            v = blank_value(); v.kind = SHEET_VALUE_RANGE;
            v.range.row0 = row; v.range.col0 = col; v.range.row1 = row1; v.range.col1 = col1;
            return active ? v : blank_value();
        }
        if (!active) return blank_value();
        return evaluate_cell(p->sheet, find_cell(p->sheet, row, col), p->evaluation_depth + 1);
    }
    if (is_alpha(*p->p) || *p->p == '_') {
        i = 0;
        while (is_alpha(*p->p) || is_digit(*p->p) || *p->p == '_') {
            if (i < 16) name[i++] = upper(*p->p);
            ++p->p;
        }
        name[i] = 0;
        if (!strcmp(name, "TRUE")) return active ? number_value(1.0) : blank_value();
        if (!strcmp(name, "FALSE")) return active ? number_value(0.0) : blank_value();
        /* An address-like token beyond the supported coordinate span is REF. */
        for (end = start; end < p->p; ++end) if (is_digit(*end)) return syntax_error(p, SHEET_ERR_REF);
        return function_call(p, name, active);
    }
    if (*p->p == '$') return syntax_error(p, SHEET_ERR_REF);
    return syntax_error(p, SHEET_ERR_PARSE);
}

static SheetValue unary(Parser *, int);

static SheetValue power(Parser *p, int active)
{
    SheetValue left, right, v;
    double base, n, exponent;
    long integer;
    unsigned long positive;
    left = primary(p, active);
    skip_space(p);
    if (*p->p != '^') return left;
    ++p->p;
    right = unary(p, active);
    if (!active) return blank_value();
    left = numeric_value(left); right = numeric_value(right);
    if (left.kind == SHEET_VALUE_ERROR) return left;
    if (right.kind == SHEET_VALUE_ERROR) return right;
    base = left.number; exponent = right.number;
    if (base == 0.0 && exponent < 0.0) return error_value(SHEET_ERR_DIV0);
    if (exponent >= -32767.0 && exponent <= 32767.0 && exponent == (double)(long)exponent) {
        integer = (long)exponent;
        positive = (unsigned long)(integer < 0 ? -integer : integer);
        n = 1.0;
        if (integer < 0 && base != 0.0) base = 1.0 / base;
        while (positive) {
            if (positive & 1UL) n *= base;
            positive >>= 1;
            if (positive) base *= base;
            if (!finite_number(n) || !finite_number(base)) return error_value(SHEET_ERR_NUM);
        }
    } else {
#ifndef SHEET_NO_LIBM
        n = pow(base, exponent);
#else
        return error_value(SHEET_ERR_NUM);
#endif
    }
    v = number_value(n); v.warning = (unsigned char)(left.warning | right.warning);
    return v;
}

static SheetValue unary(Parser *p, int active)
{
    SheetValue v;
    int negative;
    skip_space(p);
    if (++p->parse_depth > SHEET_MAX_PARSE_DEPTH) {
        --p->parse_depth;
        return syntax_error(p, SHEET_ERR_LIMIT);
    }
    if (*p->p == '+' || *p->p == '-') {
        negative = *p->p++ == '-';
        v = unary(p, active);
        if (active) {
            v = numeric_value(v);
            if (negative && v.kind == SHEET_VALUE_NUMBER) v.number = -v.number;
        }
    } else v = power(p, active);
    --p->parse_depth;
    return v;
}

static SheetValue product(Parser *p, int active)
{
    SheetValue left, right, v;
    char op;
    left = unary(p, active);
    for (;;) {
        skip_space(p); op = *p->p;
        if (op != '*' && op != '/') break;
        ++p->p; right = unary(p, active);
        if (!active) continue;
        left = numeric_value(left); right = numeric_value(right);
        if (left.kind == SHEET_VALUE_ERROR) continue;
        if (right.kind == SHEET_VALUE_ERROR) { left = right; continue; }
        if (op == '/' && right.number == 0.0) { left = error_value(SHEET_ERR_DIV0); continue; }
        v = number_value(op == '*' ? left.number * right.number : left.number / right.number);
        v.warning = (unsigned char)(left.warning | right.warning); left = v;
    }
    return active ? left : blank_value();
}

static SheetValue sum(Parser *p, int active)
{
    SheetValue left, right, v;
    char op;
    left = product(p, active);
    for (;;) {
        skip_space(p); op = *p->p;
        if (op != '+' && op != '-') break;
        ++p->p; right = product(p, active);
        if (!active) continue;
        left = numeric_value(left); right = numeric_value(right);
        if (left.kind == SHEET_VALUE_ERROR) continue;
        if (right.kind == SHEET_VALUE_ERROR) { left = right; continue; }
        v = number_value(op == '+' ? left.number + right.number : left.number - right.number);
        v.warning = (unsigned char)(left.warning | right.warning); left = v;
    }
    return active ? left : blank_value();
}

static int text_character(SheetValue *v, unsigned short *position)
{
    int c;
    if (*position >= v->length) return -1;
    c = (unsigned char)v->text[(*position)++];
    if (v->escaped && c == '"' && *position < v->length && v->text[*position] == '"') ++*position;
    return (unsigned char)upper((char)c);
}

static int compare_values(SheetValue a, SheetValue b, int *comparison)
{
    unsigned short ia, ib;
    int ca, cb;
    if (a.kind == SHEET_VALUE_TEXT && b.kind == SHEET_VALUE_TEXT) {
        ia = ib = 0;
        do {
            ca = text_character(&a, &ia); cb = text_character(&b, &ib);
        } while (ca == cb && ca >= 0);
        *comparison = ca < cb ? -1 : ca > cb ? 1 : 0;
        return 1;
    }
    a = numeric_value(a); b = numeric_value(b);
    if (a.kind != SHEET_VALUE_NUMBER || b.kind != SHEET_VALUE_NUMBER) return 0;
    *comparison = a.number < b.number ? -1 : a.number > b.number ? 1 : 0;
    return 1;
}

static SheetValue expression(Parser *p, int active)
{
    SheetValue left, right, v;
    int op, comparison, yes;
    if (++p->parse_depth > SHEET_MAX_PARSE_DEPTH) {
        --p->parse_depth;
        return syntax_error(p, SHEET_ERR_LIMIT);
    }
    left = sum(p, active);
    for (;;) {
        skip_space(p); op = 0;
        if (*p->p == '=') { op = 1; ++p->p; }
        else if (*p->p == '<') {
            op = 2; ++p->p;
            if (*p->p == '=') { op = 3; ++p->p; }
            else if (*p->p == '>') { op = 6; ++p->p; }
        } else if (*p->p == '>') {
            op = 4; ++p->p;
            if (*p->p == '=') { op = 5; ++p->p; }
        }
        if (!op) break;
        right = sum(p, active);
        if (!active) continue;
        if (left.kind == SHEET_VALUE_ERROR) continue;
        if (right.kind == SHEET_VALUE_ERROR) { left = right; continue; }
        if (!compare_values(left, right, &comparison)) { left = error_value(SHEET_ERR_VALUE); continue; }
        yes = op == 1 ? comparison == 0 : op == 2 ? comparison < 0 :
              op == 3 ? comparison <= 0 : op == 4 ? comparison > 0 :
              op == 5 ? comparison >= 0 : comparison != 0;
        v = number_value((double)yes); v.warning = (unsigned char)(left.warning | right.warning); left = v;
    }
    --p->parse_depth;
    return active ? left : blank_value();
}

static SheetValue cached_value(const SheetCell *cell)
{
    SheetValue v;
    v = blank_value();
    v.kind = cell->value_kind; v.number = cell->number; v.error = cell->error;
    v.text = cell->result_text; v.length = cell->result_length;
    v.escaped = cell->result_escaped; v.warning = cell->warning;
    return v;
}

static SheetValue evaluate_cell(Sheet *sheet, SheetCell *cell, unsigned short depth)
{
    SheetValue v;
    Parser p;
    if (!cell) return blank_value();
    if (cell->state == CELL_VISITING) return error_value(SHEET_ERR_CYCLE);
    if (cell->state == CELL_DONE) return cached_value(cell);
    if (depth > SHEET_MAX_EVAL_DEPTH) return error_value(SHEET_ERR_LIMIT);
    cell->state = CELL_VISITING;
    if (cell->kind == SHEET_CELL_NUMBER || cell->kind == SHEET_CELL_EXTERNAL) {
        v = number_value(cell->number);
        v.warning = cell->kind == SHEET_CELL_EXTERNAL;
    } else if (cell->kind == SHEET_CELL_TEXT) {
        v = blank_value();
        v.kind = SHEET_VALUE_TEXT; v.text = cell->text;
        v.length = (unsigned short)strlen(cell->text);
    } else {
        memset(&p, 0, sizeof(p));
        p.sheet = sheet; p.p = cell->text + 1; p.evaluation_depth = depth;
        v = expression(&p, 1);
        skip_space(&p);
        if (*p.p && !p.syntax_error) p.syntax_error = SHEET_ERR_PARSE;
        if (p.syntax_error) v = error_value(p.syntax_error);
        if (v.kind == SHEET_VALUE_RANGE) v = error_value(SHEET_ERR_VALUE);
    }
    cell->value_kind = v.kind; cell->error = v.error; cell->warning = v.warning;
    if (v.kind == SHEET_VALUE_NUMBER) cell->number = v.number;
    cell->result_text = v.text; cell->result_length = v.length;
    cell->result_escaped = v.escaped; cell->state = CELL_DONE;
    return v;
}

void sheet_recalc(Sheet *sheet)
{
    unsigned short i;
    for (i = 0; i < SHEET_MAX_CELLS; ++i) sheet->cells[i].state = 0;
    for (i = 0; i < SHEET_MAX_CELLS; ++i)
        if (sheet->cells[i].kind) evaluate_cell(sheet, &sheet->cells[i], 0);
    sheet->dirty = 0;
}

SheetValue sheet_value(Sheet *sheet, unsigned short row, unsigned short col)
{
    if (row >= SHEET_MAX_ROWS || col >= SHEET_MAX_COLS) return error_value(SHEET_ERR_REF);
    if (sheet->dirty) sheet_recalc(sheet);
    return evaluate_cell(sheet, find_cell(sheet, row, col), 0);
}

const char *sheet_error_text(unsigned char error)
{
    switch (error) {
    case SHEET_ERR_NONE: return "";
    case SHEET_ERR_VALUE: return "#VALUE!";
    case SHEET_ERR_DIV0: return "#DIV/0!";
    case SHEET_ERR_REF: return "#REF!";
    case SHEET_ERR_NAME: return "#NAME?";
    case SHEET_ERR_NUM: return "#NUM!";
    case SHEET_ERR_CYCLE: return "#CYCLE!";
    case SHEET_ERR_LIMIT: return "#LIMIT!";
    default: return "#FORMULA!";
    }
}

/* Digits are rounded at the requested significant position. At most fifteen
 * significant decimal digits are displayed; the stored double is unmodified.
 */
static int make_digits(double n, int precision, char *digits, int *exponent)
{
    int e, i, carry, d;
    e = 0;
    if (n == 0.0) { digits[0] = '0'; *exponent = 0; return 1; }
    while (n >= 10.0) { n *= 0.1; ++e; }
    while (n < 1.0) { n *= 10.0; --e; }
    *exponent = e;
    if (precision < 0) { digits[0] = '0'; *exponent = 0; return 1; }
    if (!precision) {
        digits[0] = n >= 5.0 ? '1' : '0';
        *exponent = n >= 5.0 ? e + 1 : 0;
        return 1;
    }
    if (precision > 15) precision = 15;
    for (i = 0; i <= precision; ++i) {
        d = (int)n;
        if (d < 0) d = 0;
        if (d > 9) d = 9;
        digits[i] = (char)('0' + d);
        n = (n - (double)d) * 10.0;
    }
    carry = digits[precision] >= '5';
    for (i = precision - 1; carry && i >= 0; --i) {
        if (digits[i] == '9') digits[i] = '0';
        else { ++digits[i]; carry = 0; }
    }
    if (carry) { digits[0] = '1'; ++*exponent; }
    return precision;
}

static void scientific(Buffer *b, double n, int decimals)
{
    char digits[17];
    int count, exponent, i;
    count = make_digits(n, decimals + 1, digits, &exponent);
    buffer_char(b, digits[0]);
    if (decimals) buffer_char(b, '.');
    for (i = 1; i <= decimals; ++i) buffer_char(b, i < count ? digits[i] : '0');
    buffer_char(b, 'E');
    buffer_char(b, exponent < 0 ? '-' : '+');
    buffer_unsigned(b, (unsigned long)(exponent < 0 ? -exponent : exponent));
}

void sheet_format_number(double number, unsigned char format, unsigned char decimals,
                          char *output, unsigned short capacity)
{
    Buffer b;
    char digits[17];
    double n, normalized;
    int exponent, i, index, count, precision, places, general, negative;
    b.p = output; b.length = 0; b.capacity = capacity;
    if (capacity) output[0] = 0;
    if (!finite_number(number)) { buffer_text(&b, "#NUM!"); return; }
    if (decimals > 10) decimals = 10;
    n = number;
    if (format == SHEET_FMT_PERCENT) n *= 100.0;
    if (!finite_number(n)) { buffer_text(&b, "#NUM!"); return; }
    negative = n < 0.0;
    n = absolute(n); normalized = n; exponent = 0;
    if (normalized) {
        while (normalized >= 10.0) { normalized *= 0.1; ++exponent; }
        while (normalized < 1.0) { normalized *= 10.0; --exponent; }
    }
    general = format == SHEET_FMT_GENERAL;
    if (negative) buffer_char(&b, '-');
    if (format == SHEET_FMT_CURRENCY) buffer_char(&b, '$');
    if (format == SHEET_FMT_SCIENTIFIC || (general && (exponent >= 12 || exponent < -6))) {
        scientific(&b, n, general ? 11 : decimals);
    } else {
        places = general ? 11 - exponent : decimals;
        if (places < 0) places = 0;
        if (places > 18) places = 18;
        precision = exponent + 1 + places;
        count = make_digits(n, precision, digits, &exponent);
        if (exponent < 0) buffer_char(&b, '0');
        else for (i = exponent; i >= 0; --i) {
            index = exponent - i;
            buffer_char(&b, index < count ? digits[index] : '0');
        }
        if (places) buffer_char(&b, '.');
        for (i = 1; i <= places; ++i) {
            index = exponent + i;
            buffer_char(&b, index >= 0 && index < count ? digits[index] : '0');
        }
        if (general && places && capacity) {
            while (b.length && output[b.length - 1] == '0') --b.length;
            if (b.length && output[b.length - 1] == '.') --b.length;
            output[b.length] = 0;
        }
    }
    if (format == SHEET_FMT_PERCENT) buffer_char(&b, '%');
}

void sheet_format(Sheet *sheet, unsigned short row, unsigned short col,
                   char *output, unsigned short capacity)
{
    SheetValue v;
    const SheetCell *cell;
    unsigned short i;
    Buffer b;
    b.p = output; b.length = 0; b.capacity = capacity;
    if (capacity) output[0] = 0;
    v = sheet_value(sheet, row, col);
    cell = sheet_get(sheet, row, col);
    if (v.kind == SHEET_VALUE_ERROR) buffer_text(&b, sheet_error_text(v.error));
    else if (v.kind == SHEET_VALUE_NUMBER) {
        sheet_format_number(v.number, cell ? cell->format : SHEET_FMT_GENERAL,
                            cell ? cell->decimals : 2, output, capacity);
    } else if (v.kind == SHEET_VALUE_TEXT) {
        for (i = 0; i < v.length; ++i) {
            buffer_char(&b, v.text[i]);
            if (v.escaped && v.text[i] == '"' && i + 1 < v.length && v.text[i + 1] == '"') ++i;
        }
    }
}

int sheet_series(Sheet *sheet, const SheetRange *range, double *values,
                  unsigned char *valid, unsigned short capacity)
{
    unsigned short count, i, row, col;
    SheetValue v;
    if (!range || range->row0 > range->row1 || range->col0 > range->col1 ||
        range->row1 >= SHEET_MAX_ROWS || range->col1 >= SHEET_MAX_COLS ||
        (range->row0 != range->row1 && range->col0 != range->col1)) return -1;
    count = (unsigned short)(range->row0 == range->row1 ? range->col1 - range->col0 + 1 : range->row1 - range->row0 + 1);
    if (count > capacity) return -1;
    if (sheet->dirty) sheet_recalc(sheet);
    for (i = 0; i < count; ++i) {
        row = (unsigned short)(range->row0 + (range->col0 == range->col1 ? i : 0));
        col = (unsigned short)(range->col0 + (range->row0 == range->row1 ? i : 0));
        v = sheet_value(sheet, row, col);
        valid[i] = v.kind == SHEET_VALUE_NUMBER;
        values[i] = valid[i] ? v.number : 0.0;
    }
    return (int)count;
}
