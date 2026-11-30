#ifndef GEOS1_LOCALE_DE_H
#define GEOS1_LOCALE_DE_H

/* German presentation layer for GeoTabelle.
 *
 * The engine, the GSS format and the WQ1 codec keep their canonical
 * (English) syntax: decimal point, comma as argument separator and English
 * function names. These helpers translate only at the user interface:
 * input typed by the user is converted to canonical text before it is
 * stored, and stored text is converted back for display and editing.
 * Text uses the GEOS 1.x character set (upper half as Mac Roman).
 */

#define DE_EURO 0xDB          /* GEOS code of the currency sign (Euro) */
#define DE_NO_FORMAT 0xFF

/* Convert user input to canonical cell input. Formulas get English
 * function names, ',' argument separators and '.' decimals. A plain German
 * number such as "1.234,5", "12,5 %" or "3,50 EUR" becomes "1234.5",
 * "0.125" or "3.50"; *format then receives SHEET_FMT_PERCENT or
 * SHEET_FMT_CURRENCY and *decimals the suggested places (otherwise
 * DE_NO_FORMAT). Other input is copied unchanged.
 * Returns 0 on success, 1 if the result does not fit into capacity. */
int de_input(const char *input, char *output, unsigned short capacity,
             unsigned char *format, unsigned char *decimals);

/* Convert stored canonical text of a cell of the given SHEET_CELL_* kind to
 * its German form. Returns 0 on success, 1 if the result was truncated. */
int de_display(const char *canonical, unsigned char kind, char *output,
               unsigned short capacity);

/* Localize, in place, a number produced by sheet_format_number for the
 * given SHEET_FMT_* format: decimal comma, thousands dots for fixed and
 * currency, and a trailing Euro sign instead of a leading '$'. */
void de_number(char *text, unsigned short capacity, unsigned char format);

struct Sheet;
/* sheet_format with German numbers and error texts. */
void de_format_cell(struct Sheet *sheet, unsigned short row, unsigned short col,
                    char *output, unsigned short capacity);

/* German text of an engine error code (SHEET_ERR_*). */
const char *de_error_text(unsigned char error);

#endif
