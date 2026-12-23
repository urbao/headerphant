#undef NDEBUG // Keep test assertions enabled in every build.
#include <assert.h>
#include <stdbool.h>
#include <stdlib.h>
#include <string.h>

#include <stdio.h>
#include <unistd.h>

#include "stringz.h"
#include "filez.h"
#include "csv.h"

enum { CSV_TEST_FIELDS = 4U };

typedef struct {
	size_t count;
	const char *fields[CSV_TEST_FIELDS];
} csv_test_row_t;

static bool pinit_ops(void) {
	bool ret = false;

	string_t *const path = string_init("");
	string_t *const delim = string_init(",");
	csv_t reader = {0};
	string_t *row = NULL;
	size_t len = 0U;
	const char *field;

	// # FAILED OPEN IN CALLER STORAGE #

	printf("[HEADERPHANT] (csv): Checking in-place initialization and row ownership...");

	if (path == NULL || delim == NULL || path->err != STRING_ERR_OK || delim->err != STRING_ERR_OK) {
		goto CSV_PINIT_TEARDOWN;
	}
	csv_pinit(&reader, path, delim, NULL, "r");
	assert(reader.err == CSV_ERR_INTERNAL);
	csv_destroy(&reader, false);

	// # REOPEN WITH AN INDEPENDENT DELIMITER COPY #

	string_from_cstr(path, "tests/lol.csv");
	if (path->err != STRING_ERR_OK) {
		goto CSV_PINIT_TEARDOWN;
	}
	csv_pinit(&reader, path, delim, NULL, "r");
	if (reader.err != CSV_ERR_OK) {
		goto CSV_PINIT_TEARDOWN;
	}
	string_set(delim, ';', 0U);
	assert(delim->err == STRING_ERR_OK);
	row = csv_read_row(&reader, &len);
	assert(reader.err == CSV_ERR_OK && row != NULL && len == CSV_TEST_FIELDS);

	// # RETURNED FIELDS OUTLIVE THE READER #

	csv_destroy(&reader, false);
	field = string_cstr(&row[0]);
	assert(strcmp(field, "me") == 0);
	field = string_cstr(&row[len - 1U]);
	assert(strcmp(field, "i") == 0);

	printf("PASS\n");
	ret = true;

CSV_PINIT_TEARDOWN:
	string_fields_destroy(row, len, true);
	csv_destroy(&reader, false);
	string_destroy(delim, true);
	string_destroy(path, true);
	return ret;
}

static bool read_ops(const char *const name, const char *const sep, string_t *const escape,
	const csv_test_row_t *const expected, const size_t count) {
	bool ret = false;

	string_t *const path = string_init(name);
	string_t *const delim = string_init(sep);
	csv_t *reader = NULL;

	string_t *row;
	const char *field;
	size_t len, rows = 0U;

	printf("[HEADERPHANT] (csv): Reading %s with delimiter \"%s\"\n", name, sep);

	if (path == NULL || delim == NULL || path->err != STRING_ERR_OK || delim->err != STRING_ERR_OK) {
		goto CSV_READ_OPS_TEARDOWN;
	}

	reader = csv_init(path, delim, escape, "r");
	if (reader == NULL || reader->err != CSV_ERR_OK) {
		goto CSV_READ_OPS_TEARDOWN;
	}

	// # ROW FIELD COUNTS AND VALUES #

	while ((row = csv_read_row(reader, &len)) != NULL) {
		assert(rows < count);
		assert(len == expected[rows].count);

		for (size_t i = 0U; i < len; i++) {
			field = string_cstr(&row[i]);
			assert(strcmp(field, expected[rows].fields[i]) == 0);
		}

		string_fields_destroy(row, len, true);
		row = NULL;
		rows++;
	}

	if (reader->err != CSV_ERR_OK) {
		goto CSV_READ_OPS_TEARDOWN;
	}

	assert(rows == count);
	assert(len == 0U);

	// # REPEATED READ AT END OF FILE #

	row = csv_read_row(reader, &len);
	assert(row == NULL);
	assert(reader->err == CSV_ERR_OK);
	assert(len == 0U);

	ret = true;

CSV_READ_OPS_TEARDOWN:
	csv_destroy(reader, false);
	csv_destroy(reader, true);
	string_destroy(delim, true);
	string_destroy(path, true);
	return ret;
}

static bool write_ops(const char *const sep, string_t *const escape,
	const csv_test_row_t *const values, const size_t count, const char *const expected) {
	bool ret = false;

	char name[] = "csv-XXXXXX";
	const int fd = mkstemp(name);

	string_t *path, *delim;
	csv_t *csv = NULL;
	string_t row[CSV_TEST_FIELDS] = {0};

	const size_t size = strlen(expected);
	char buff[size + 1U];
	size_t len;

	printf("[HEADERPHANT] (csv): Checking written rows with delimiter \"%s\"...", sep);

	if (fd == -1) {
		return false;
	}
	close(fd);

	path = string_init(name);
	delim = string_init(sep);
	if (path != NULL && delim != NULL && path->err == STRING_ERR_OK && delim->err == STRING_ERR_OK) {
		csv = csv_init(path, delim, escape, "w+");
	}

	if (unlink(name) == -1 || csv == NULL || csv->err != CSV_ERR_OK) {
		goto CSV_WRITE_OPS_TEARDOWN;
	}

	for (size_t i = 0U; i < count; i++) {
		for (size_t j = 0U; j < values[i].count; j++) {
			string_pinit(&row[j], values[i].fields[j]);
			if (row[j].err != STRING_ERR_OK) {
				goto CSV_WRITE_OPS_TEARDOWN;
			}
		}

		csv_write_row(csv, row, values[i].count);
		if (csv->err != CSV_ERR_OK || csv->csv_file.err != FILE_ERR_OK) {
			goto CSV_WRITE_OPS_TEARDOWN;
		}

		string_fields_destroy(row, values[i].count, false);
	}

	if (fseek(csv->csv_file.fp, 0L, SEEK_SET) != 0) {
		goto CSV_WRITE_OPS_TEARDOWN;
	}

	len = fread(buff, 1U, sizeof(buff), csv->csv_file.fp);
	assert(len == size);
	assert(memcmp(buff, expected, len) == 0);

	printf("PASS\n");

	ret = true;

CSV_WRITE_OPS_TEARDOWN:
	string_fields_destroy(row, CSV_TEST_FIELDS, false);
	csv_destroy(csv, true);
	string_destroy(delim, true);
	string_destroy(path, true);
	return ret;
}

int main(void) {
	int status = EXIT_FAILURE;

	static const csv_test_row_t basic[] = {
		{ .count = 4U, .fields = {"me", "myself", "and", "i"} },
	};

	static const csv_test_row_t complex[] = {
		{ .count = 3U, .fields = {"item", "zone", "note"} },
		{ .count = 3U, .fields = {"relay", "west:bay", "prefix |:: stays literal"} },
		{ .count = 4U, .fields = {"", "spare", "", ""} },
		{ .count = 1U, .fields = {"standalone::|label"} },
		{ .count = 3U, .fields = {"", "", ""} },
	};

	static const csv_test_row_t plain_rows[] = {
		{ .count = 4U, .fields = {"me", "myself", "and", "i"} },
		{ .count = 4U, .fields = {"", "middle", "", ""} },
		{ .count = 1U, .fields = {"solo"} },
	};
	const size_t plain_count = sizeof(plain_rows) / sizeof(plain_rows[0]);

	static const csv_test_row_t quoted[] = {
		{ .count = 3U, .fields = {"name", "note", "extra"} },
		{ .count = 3U, .fields = {"Doe, Jane", "She said \"hello\".", ""} },
		{ .count = 3U, .fields = {"Smith, Jo", "line one\nline two", "plain"} },
	};

	static const csv_test_row_t quoted_write = {
		.count = 3U, .fields = {"left|::|right", "She said \"hello\".", "line one\nline two"},
	};

	string_t *escape;

	csv_destroy(NULL, false);
	csv_destroy(NULL, true);

	if (!pinit_ops()) {
		fprintf(stderr, "MAIN: CSV in-place initialization test failed.\n");
		return EXIT_FAILURE;
	}

	// # READ PLAIN ROWS WITH SINGLE AND MULTIBYTE DELIMITERS #

	if (!read_ops("tests/lol.csv", ",", NULL, basic, sizeof(basic) / sizeof(basic[0])) ||
			!read_ops("tests/complex_delimiter.csv", "|::|", NULL, complex,
				sizeof(complex) / sizeof(complex[0]))) {
		fprintf(stderr, "MAIN: CSV read test failed.\n");
		return EXIT_FAILURE;
	}

	// # WRITE PLAIN ROWS WITH EMPTY FIELDS #

	if (!write_ops(",", NULL, plain_rows, plain_count, "me,myself,and,i\n,middle,,\nsolo\n") ||
			!write_ops("::", NULL, plain_rows, plain_count, "me::myself::and::i\n::middle::::\nsolo\n") ||
			!write_ops("|::|", NULL, plain_rows, plain_count,
				"me|::|myself|::|and|::|i\n|::|middle|::||::|\nsolo\n")) {
		fprintf(stderr, "MAIN: CSV write test failed.\n");
		return EXIT_FAILURE;
	}

	// # READ QUOTED COMMAS, ESCAPED QUOTES AND NEWLINES #

	escape = string_init("\"");
	if (escape == NULL || escape->err != STRING_ERR_OK ||
			!read_ops("tests/quoted.csv", ",", escape, quoted, sizeof(quoted) / sizeof(quoted[0]))) {
		fprintf(stderr, "MAIN: Quoted CSV read test failed.\n");
		goto CSV_MAIN_TEARDOWN;
	}

	// # QUOTE DELIMITERS, QUOTES AND NEWLINES ON WRITE #

	if (!write_ops("|::|", escape, &quoted_write, 1U,
			"\"left|::|right\"|::|\"She said \"\"hello\"\".\"|::|\"line one\nline two\"\n")) {
		fprintf(stderr, "MAIN: Quoted CSV write test failed.\n");
		goto CSV_MAIN_TEARDOWN;
	}

	status = EXIT_SUCCESS;

CSV_MAIN_TEARDOWN:
	string_destroy(escape, true);
	return status;
}
