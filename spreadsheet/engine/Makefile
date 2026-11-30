CC ?= cc
CFLAGS ?= -O2 -std=c89 -pedantic -Wall -Wextra -Werror

test_sheet: sheet.c sheet.h test_sheet.c
	$(CC) $(CFLAGS) sheet.c test_sheet.c -lm -o test_sheet

test: test_sheet
	./test_sheet

sanitize:
	$(CC) -O1 -g -std=c89 -pedantic -Wall -Wextra -Werror -fsanitize=address,undefined -fno-omit-frame-pointer sheet.c test_sheet.c test_sanitizer_options.c -lm -o test_sheet_sanitize
	./test_sheet_sanitize

no_libm:
	$(CC) $(CFLAGS) -DSHEET_NO_LIBM sheet.c test_sheet.c -o test_sheet_no_libm
	./test_sheet_no_libm

.PHONY: test sanitize no_libm

edit:
	$(CC) $(CFLAGS) -DSHEET_NO_LIBM -DSHEET_MAX_EVAL_DEPTH=12 -DSHEET_MAX_PARSE_DEPTH=16 sheet.c sheet_edit.c test_edit.c -o test_edit
	./test_edit

edit_sanitize:
	$(CC) -O1 -g -std=c89 -pedantic -Wall -Wextra -Werror -DSHEET_NO_LIBM -DSHEET_MAX_EVAL_DEPTH=12 -DSHEET_MAX_PARSE_DEPTH=16 -fsanitize=address,undefined -fno-omit-frame-pointer sheet.c sheet_edit.c test_edit.c test_sanitizer_options.c -o test_edit_sanitize
	./test_edit_sanitize

.PHONY: edit edit_sanitize
