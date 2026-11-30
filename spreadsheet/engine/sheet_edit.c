/* SPDX-License-Identifier: Apache-2.0
 * Copyright (c) Berkeley Softworks 1990 -- All Rights Reserved.
 * Copyright (c) GeoWorks 1991 -- All Rights Reserved.
 * Copyright (c) Geoworks 1991 -- All Rights Reserved.
 * Copyright (c) 2026 GeoSheet contributors -- portable C translation/adapters.
 *
 * GeoCalc/PC-GEOS source port, revision caa9b436a7e870ca405c68c0a1ac1091f929f2a1:
 * Library/Spreadsheet/Spreadsheet/spreadsheetPaste.asm
 *   PasteCheckOffEdge -> sheet_paste_extent
 *   PasteCheckShapeCompatibility -> sheet_paste_shape
 * Library/Parse/parseEval.asm::AdjustForRelativeReference and
 * Library/Parse/parseFormat.asm::FormatCellReference -> relocate_dimension
 *   and translated_reference (textual A1 adapter replacing parser tokens).
 *
 * Originals, license and exact provenance are in ../upstream/geocalc/.
 * These are source translations, not calls into a later incompatible geode.
 */
#include "sheet.h"
#include <string.h>

static int valid_range(const SheetRange *range)
{
    return range && range->row0 <= range->row1 && range->col0 <= range->col1 &&
           range->row1 < SHEET_MAX_ROWS && range->col1 < SHEET_MAX_COLS;
}

static int in_range(const SheetCell *cell, const SheetRange *range)
{
    return cell->kind && cell->row >= range->row0 && cell->row <= range->row1 &&
           cell->col >= range->col0 && cell->col <= range->col1;
}

static void edited(Sheet *sheet)
{
    ++sheet->revision;
    sheet->modified = 1;
    sheet->dirty = 1;
}

/* Direct translation of GeoCalc PasteCheckOffEdge: origin + scrap - 1,
 * checking column and then row. Widened arithmetic also detects C16 wrap. */
int sheet_paste_extent(const SheetRange *selection, unsigned short scrap_rows,
                       unsigned short scrap_cols, SheetRange *destination)
{
    unsigned long right, bottom;
    SheetRange result;
    if (!valid_range(selection) || !destination || !scrap_rows || !scrap_cols)
        return SHEET_BAD_ADDRESS;
    right = (unsigned long)selection->col0 + scrap_cols - 1UL;
    if (right >= SHEET_MAX_COLS) return SHEET_BAD_ADDRESS;
    bottom = (unsigned long)selection->row0 + scrap_rows - 1UL;
    if (bottom >= SHEET_MAX_ROWS) return SHEET_BAD_ADDRESS;
    result = *selection;
    result.col1 = (unsigned short)right;
    result.row1 = (unsigned short)bottom;
    *destination = result;
    return SHEET_OK;
}

/* Direct translation of GeoCalc PasteCheckShapeCompatibility. A single cell
 * is a paste anchor; a larger selection repeats the scrap on both axes. */
int sheet_paste_shape(const SheetRange *selection, unsigned short scrap_rows,
                      unsigned short scrap_cols, unsigned short *row_repeat,
                      unsigned short *col_repeat)
{
    unsigned short rows, cols, rr, cc;
    SheetRange extent;
    if (!valid_range(selection) || !scrap_rows || !scrap_cols)
        return SHEET_BAD_ADDRESS;
    if (selection->row0 == selection->row1 && selection->col0 == selection->col1) {
        if (sheet_paste_extent(selection, scrap_rows, scrap_cols, &extent) != SHEET_OK)
            return SHEET_BAD_ADDRESS;
        rr = cc = 1;
    } else {
        rows = (unsigned short)(selection->row1 - selection->row0 + 1);
        if (rows % scrap_rows) return SHEET_BAD_ADDRESS;
        rr = (unsigned short)(rows / scrap_rows);
        cols = (unsigned short)(selection->col1 - selection->col0 + 1);
        if (cols % scrap_cols) return SHEET_BAD_ADDRESS;
        cc = (unsigned short)(cols / scrap_cols);
    }
    if (row_repeat) *row_repeat = rr;
    if (col_repeat) *col_repeat = cc;
    return SHEET_OK;
}

static int letter(char c)
{
    return (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z');
}

static int digit(char c)
{
    return c >= '0' && c <= '9';
}

static int name_char(char c)
{
    return letter(c) || digit(c) || c == '_' || c == '$';
}

static int append(char *output, unsigned short *length,
                  const char *start, const char *end)
{
    while (start < end) {
        if (*length >= SHEET_TEXT_MAX) return SHEET_TEXT_TOO_LONG;
        output[(*length)++] = *start++;
    }
    output[*length] = 0;
    return SHEET_OK;
}

/* Source translation of the row/column steps in AdjustForRelativeReference:
 * absolute dimensions keep their value; relative dimensions add the new base;
 * each dimension is bounds-checked before it is committed. Here the adapter
 * supplies the difference between old and new bases to textual A1 values. */
static int relocate_dimension(unsigned short original, int absolute,
                               int delta, unsigned short maximum,
                               unsigned short *result)
{
    long value;
    value = (long)original;
    if (!absolute) value += (long)delta;
    if (value < 0L || value > (long)maximum) return SHEET_BAD_ADDRESS;
    *result = (unsigned short)value;
    return SHEET_OK;
}

/* FormatCellReference's separate absolute-column/absolute-row marker steps,
 * adapted from GEOS parser tokens to the existing bounded A1 formatter. */
static int translated_reference(const char *start, unsigned short row,
                                  unsigned short col, int row_delta,
                                  int col_delta, char *output,
                                  unsigned short *length)
{
    const char *p, *digits;
    unsigned short new_row, new_col;
    int absolute_col, absolute_row, status;
    char address[20];
    static const char dollar[] = "$";
    p = start;
    absolute_col = *p == '$';
    if (absolute_col) ++p;
    while (letter(*p)) ++p;
    absolute_row = *p == '$';
    status = relocate_dimension(row, absolute_row, row_delta,
                                 SHEET_MAX_ROWS - 1, &new_row);
    if (status != SHEET_OK) return status;
    status = relocate_dimension(col, absolute_col, col_delta,
                                 SHEET_MAX_COLS - 1, &new_col);
    if (status != SHEET_OK) return status;
    sheet_address(new_row, new_col, address, sizeof(address));
    digits = address;
    while (letter(*digits)) ++digits;
    if (absolute_col && append(output, length, dollar, dollar + 1))
        return SHEET_TEXT_TOO_LONG;
    if (append(output, length, address, digits)) return SHEET_TEXT_TOO_LONG;
    if (absolute_row && append(output, length, dollar, dollar + 1))
        return SHEET_TEXT_TOO_LONG;
    return append(output, length, digits, digits + strlen(digits));
}

int sheet_translate_formula(const char *source, int row_delta, int col_delta,
                            char *output, unsigned short capacity)
{
    const char *p, *start, *end, *after;
    char translated[SHEET_TEXT_MAX + 1];
    unsigned short length, row, col;
    double ignored;
    int status;
    if (!source || !output) return SHEET_BAD_ADDRESS;
    if (strlen(source) > SHEET_TEXT_MAX) return SHEET_TEXT_TOO_LONG;
    length = 0; translated[0] = 0; p = source;
    if (*p != '=') {
        if (strlen(source) + 1 > capacity) return SHEET_TEXT_TOO_LONG;
        memmove(output, source, strlen(source) + 1);
        return SHEET_OK;
    }
    while (*p) {
        start = p;
        if (*p == '"') {
            ++p;
            while (*p) {
                if (*p++ == '"') {
                    if (*p == '"') { ++p; continue; }
                    break;
                }
            }
        } else if (digit(*p) || *p == '.') {
            if (sheet_parse_number(p, &end, &ignored) && end > p) p = end;
            else ++p;
        } else if (letter(*p) || *p == '_' || *p == '$') {
            if (sheet_parse_address(p, &row, &col, &end) && !name_char(*end)) {
                after = end;
                while (*after == ' ' || *after == '\t') ++after;
                if (*after != '(') {
                    status = translated_reference(p, row, col, row_delta,
                                                   col_delta, translated, &length);
                    if (status != SHEET_OK) return status;
                    p = end;
                    continue;
                }
            }
            do { ++p; } while (name_char(*p));
        } else ++p;
        status = append(translated, &length, start, p);
        if (status != SHEET_OK) return status;
    }
    if ((unsigned long)length + 1UL > capacity) return SHEET_TEXT_TOO_LONG;
    memmove(output, translated, length + 1);
    return SHEET_OK;
}

int sheet_copy_cell(Sheet *sheet, unsigned short row, unsigned short col,
                   const SheetCell *snapshot, int adjust_references)
{
    char text[SHEET_TEXT_MAX + 1];
    SheetAppearance appearance;
    unsigned char kind, format, decimals;
    double number;
    int status;
    if (!sheet || row >= SHEET_MAX_ROWS || col >= SHEET_MAX_COLS)
        return SHEET_BAD_ADDRESS;
    if (!snapshot || snapshot->kind == SHEET_CELL_EMPTY)
        return sheet_set(sheet, row, col, "");
    kind = snapshot->kind; format = snapshot->format; decimals = snapshot->decimals;
    number = snapshot->number;
    memcpy(&appearance, &snapshot->appearance, sizeof(appearance));
    if (kind > SHEET_CELL_EXTERNAL || format > SHEET_FMT_SCIENTIFIC || decimals > 10 ||
        (appearance.point_size && (appearance.point_size < 4 || appearance.point_size > 72)) ||
        appearance.flags > 15 || appearance.alignment > 3 || appearance.foreground > 15 ||
        appearance.background > 15 || appearance.border > 15)
        return SHEET_BAD_NUMBER;
    if (snapshot->row >= SHEET_MAX_ROWS || snapshot->col >= SHEET_MAX_COLS)
        return SHEET_BAD_ADDRESS;
    if (strlen(snapshot->text) > SHEET_TEXT_MAX) return SHEET_TEXT_TOO_LONG;
    if (kind == SHEET_CELL_EXTERNAL && adjust_references &&
        (row != snapshot->row || col != snapshot->col)) return SHEET_UNSUPPORTED;
    if (kind == SHEET_CELL_FORMULA && adjust_references) {
        status = sheet_translate_formula(snapshot->text,
                 (int)row - (int)snapshot->row, (int)col - (int)snapshot->col,
                 text, sizeof(text));
        if (status != SHEET_OK) return status;
    } else memmove(text, snapshot->text, strlen(snapshot->text) + 1);
    if (kind == SHEET_CELL_NUMBER) status = sheet_set_number(sheet, row, col, number);
    else if (kind == SHEET_CELL_TEXT) status = sheet_set_text(sheet, row, col, text);
    else if (kind == SHEET_CELL_EXTERNAL)
        status = sheet_set_external(sheet, row, col, text, number);
    else status = sheet_set(sheet, row, col, text);
    if (status != SHEET_OK) return status;
    status = sheet_set_format(sheet, row, col, format, decimals);
    if (status != SHEET_OK) return status;
    return sheet_set_appearance(sheet, row, col, &appearance);
}

int sheet_clear_range(Sheet *sheet, const SheetRange *range)
{
    unsigned short slot, removed;
    if (!sheet || !valid_range(range)) return SHEET_BAD_ADDRESS;
    removed = 0;
    for (slot = 0; slot < SHEET_MAX_CELLS; ++slot) {
        if (!in_range(&sheet->cells[slot], range)) continue;
        memset(&sheet->cells[slot], 0, sizeof(sheet->cells[slot]));
        ++removed;
    }
    sheet->count = (unsigned short)(sheet->count - removed);
    if (removed) edited(sheet);
    return SHEET_OK;
}

int sheet_format_range(Sheet *sheet, const SheetRange *range,
                      unsigned char format, unsigned char decimals)
{
    unsigned short slot;
    int changed;
    if (!sheet || !valid_range(range)) return SHEET_BAD_ADDRESS;
    if (format > SHEET_FMT_SCIENTIFIC || decimals > 10) return SHEET_BAD_NUMBER;
    changed = 0;
    for (slot = 0; slot < SHEET_MAX_CELLS; ++slot) {
        if (!in_range(&sheet->cells[slot], range)) continue;
        if (sheet->cells[slot].format == format && sheet->cells[slot].decimals == decimals)
            continue;
        sheet->cells[slot].format = format;
        sheet->cells[slot].decimals = decimals;
        changed = 1;
    }
    if (changed) edited(sheet);
    return SHEET_OK;
}

int sheet_appearance_range(Sheet *sheet, const SheetRange *range,
                          const SheetAppearance *appearance)
{
    unsigned short slot;
    int changed;
    if (!sheet || !valid_range(range) || !appearance) return SHEET_BAD_ADDRESS;
    if ((appearance->point_size && (appearance->point_size < 4 || appearance->point_size > 72)) ||
        appearance->flags > 15 || appearance->alignment > 3 || appearance->foreground > 15 ||
        appearance->background > 15 || appearance->border > 15)
        return SHEET_BAD_NUMBER;
    changed = 0;
    for (slot = 0; slot < SHEET_MAX_CELLS; ++slot) {
        if (!in_range(&sheet->cells[slot], range)) continue;
        if (!memcmp(&sheet->cells[slot].appearance, appearance, sizeof(*appearance)))
            continue;
        memmove(&sheet->cells[slot].appearance, appearance, sizeof(*appearance));
        changed = 1;
    }
    if (changed) edited(sheet);
    return SHEET_OK;
}
