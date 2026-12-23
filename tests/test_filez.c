#undef NDEBUG
#include <assert.h>
#include <errno.h>
#include <stdbool.h>
#include <stdlib.h>
#include <string.h>

#include <stdio.h>
#include <unistd.h>

#include <sys/stat.h>

#include "stringz.h"
#include "filez.h"

static filez_t *temp_file(void) {
	filez_t *file;

	char path[] = "filez-XXXXXX";
	const int fd = mkstemp(path);

	if (fd == -1) {
		return NULL;
	}

	file = filez_init(path, "w+");
	close(fd);
	if (unlink(path) == -1 || file == NULL || file->err != FILE_ERR_OK) {
		filez_destroy(file, true);
		return NULL;
	}

	return file;
}

static bool init_ops(void) {
	static char path[] = "./tests/lululu.txt";
	static char mode[] = "r";

	filez_t *const file = filez_init(path, mode);
	filez_t *missing;
	const char *actual;

	// # OWNED COPIES OF PATH AND MODE #

	printf("[HEADERPHANT] (filez): Checking path and mode ownership...");

	if (file == NULL || file->err != FILE_ERR_OK) {
		filez_destroy(file, true);
		return false;
	}

	path[0] = 'x';
	mode[0] = 'w';
	assert(file->fp != NULL);

	actual = string_cstr(file->path);
	assert(strcmp(actual, "./tests/lululu.txt") == 0);

	actual = string_cstr(file->mode);
	assert(strcmp(actual, "r") == 0);
	assert(file->lines == NULL && file->len == 0U);

	path[0] = '.';
	mode[0] = 'r';

	printf("PASS\n");

	// # REPEATED DESTRUCTION #

	printf("[HEADERPHANT] (filez): Checking repeated destruction...");

	filez_destroy(file, false);
	assert(file->err == FILE_ERR_OK);
	assert(file->fp == NULL && file->path == NULL && file->mode == NULL);
	assert(file->lines == NULL && file->len == 0U);

	filez_destroy(file, true);
	filez_destroy(NULL, false);
	filez_destroy(NULL, true);

	printf("PASS\n");

	// # FAILED OPEN AND DESTRUCTION #

	printf("[HEADERPHANT] (filez): Checking failed opens...");

	missing = filez_init("", "r");
	if (missing == NULL) {
		return false;
	}

	assert(missing->err == FILE_ERR_OPEN);
	assert(missing->fp == NULL && missing->path == NULL && missing->mode == NULL);

	filez_destroy(missing, false);
	assert(missing->err == FILE_ERR_OK);

	printf("PASS\n");

	// # REOPEN IN PLACE AFTER A FAILED OPEN #

	printf("[HEADERPHANT] (filez): Checking in-place initialization and writeln after close...");

	filez_pinit(missing, path, mode);
	if (missing->err != FILE_ERR_OK) {
		filez_destroy(missing, true);
		return false;
	}
	assert(missing->fp != NULL && missing->lines == NULL && missing->len == 0U);
	actual = string_cstr(missing->path);
	assert(strcmp(actual, path) == 0);
	actual = string_cstr(missing->mode);
	assert(strcmp(actual, mode) == 0);

	filez_close(missing);
	assert(missing->fp == NULL);
	filez_writeln(missing, missing->path, true);
	assert(missing->err == FILE_ERR_CLOSED);
	filez_destroy(missing, true);
	missing = NULL;

	printf("PASS\n");

	return true;
}

static bool bulk_read(void) {
	bool ret = false;

	static const char *const expected[] = {
		"lululu i got some apples\n",
		"lululul you got some too\n",
		"lululul let's get together i know what we can do lu lu\n",
		"\n", "\n", "\n"
	};
	const size_t count = sizeof(expected) / sizeof(expected[0]);

	filez_t *const my_file = filez_init("./tests/lululu.txt", "r");
	string_t *lines;
	string_t *first = NULL;
	const char *actual;
	size_t len;

	// # BULK READ PRESERVES LINE ORDER AND BLANK LINES #

	printf("[HEADERPHANT] (filez): Checking line order, newlines and blank lines...");

	if (my_file == NULL || my_file->err != FILE_ERR_OK) {
		goto FILE_BULK_READ_TEARDOWN;
	}

	filez_rls(my_file);
	if (my_file->err != FILE_ERR_OK) {
		goto FILE_BULK_READ_TEARDOWN;
	}

	assert(my_file->len == count);
	lines = my_file->lines;
	assert(lines != NULL);

	for (size_t i = 0U; i < count; i++) {
		assert(lines[i].err == STRING_ERR_OK);
		len = string_len(&lines[i]);
		actual = string_cstr(&lines[i]);
		assert(len == strlen(expected[i]));
		assert(strcmp(actual, expected[i]) == 0);
	}

	printf("PASS\n");

	// # REWIND AFTER BULK READ #

	printf("[HEADERPHANT] (filez): Checking rewind after reading all lines...");
	assert(!feof(my_file->fp));

	first = filez_rl(my_file);
	if (first == NULL || first->err != STRING_ERR_OK) {
		goto FILE_BULK_READ_TEARDOWN;
	}

	actual = string_cstr(first);
	assert(strcmp(actual, expected[0]) == 0);

	printf("PASS\n");

	// # SECOND BULK READ PRESERVES THE ORIGINAL LINES #

	printf("[HEADERPHANT] (filez): Checking rejection of a second bulk read...");

	filez_rls(my_file);
	assert(my_file->err == FILE_ERR_OPEN);
	assert(my_file->lines == lines && my_file->len == count);

	actual = string_cstr(&lines[0]);
	assert(strcmp(actual, expected[0]) == 0);

	printf("PASS\n");

	ret = true;

FILE_BULK_READ_TEARDOWN:
	string_destroy(first, true);
	filez_destroy(my_file, true);
	return ret;
}

static bool long_line(void) {
	bool ret = false;

	filez_t *const file = filez_init("./tests/longlinez.txt", "r");
	char *expected = NULL;
	size_t capacity = 0U;
	ssize_t len;

	string_t *line = NULL;
	size_t size;
	const char *actual;

	printf("[HEADERPHANT] (filez): Checking a long line against getline...");

	if (file == NULL || file->err != FILE_ERR_OK) {
		goto FILE_LONG_LINE_TEARDOWN;
	}

	len = getline(&expected, &capacity, file->fp);
	if (len < 0) {
		goto FILE_LONG_LINE_TEARDOWN;
	}

	rewind(file->fp);
	line = filez_rl(file);
	if (line == NULL || line->err != STRING_ERR_OK) {
		goto FILE_LONG_LINE_TEARDOWN;
	}

	assert(file->err == FILE_ERR_OK);
	size = string_len(line);
	actual = string_cstr(line);
	assert(size == (size_t)len);
	assert(strcmp(actual, expected) == 0);

	printf("PASS\n");

	ret = true;

FILE_LONG_LINE_TEARDOWN:
	string_destroy(line, true);
	filez_destroy(file, true);
	free(expected);
	return ret;
}

static bool line_bounds(void) {
	bool ret = false;

	enum { FILEZ_CHUNK = 256U, FILEZ_TWO_CHUNKS = 2U * (FILEZ_CHUNK - 1U) };
	static const size_t lengths[] = {FILEZ_CHUNK - 1U, FILEZ_CHUNK, FILEZ_CHUNK + 1U, FILEZ_TWO_CHUNKS};
	enum { FILEZ_CASES = sizeof(lengths) / sizeof(lengths[0]) };

	static char text[FILEZ_CASES][FILEZ_TWO_CHUNKS];

	filez_t *const file = temp_file();
	string_t *line = NULL;
	const string_t *result;
	const char *actual;
	size_t len;

	printf("[HEADERPHANT] (filez): Checking line boundaries and a final line without a newline...");

	if (file == NULL) {
		return false;
	}

	for (size_t i = 0U; i < FILEZ_CASES; i++) {
		memset(text[i], 'a' + (int)i, lengths[i]);
		if (i + 1U < FILEZ_CASES) {
			text[i][lengths[i] - 1U] = '\n';
		}

		if (fwrite(text[i], 1U, lengths[i], file->fp) != lengths[i]) {
			goto FILE_LINE_BOUNDS_TEARDOWN;
		}
	}

	rewind(file->fp);
	line = filez_rl(file);
	if (line == NULL || line->err != STRING_ERR_OK) {
		goto FILE_LINE_BOUNDS_TEARDOWN;
	}

	for (size_t i = 0U; i < FILEZ_CASES; i++) {
		if (i > 0U) {
			string_destroy(line, false);
			result = filez_prl(file, line);
			if (result == NULL || result->err != STRING_ERR_OK) {
				goto FILE_LINE_BOUNDS_TEARDOWN;
			}
			assert(result == line);
		}

		assert(file->err == FILE_ERR_OK);

		len = string_len(line);
		actual = string_cstr(line);
		assert(len == lengths[i]);
		assert(memcmp(actual, text[i], lengths[i]) == 0);
		assert(actual[lengths[i]] == '\0');
	}

	assert(feof(file->fp));

	printf("PASS\n");

	ret = true;

FILE_LINE_BOUNDS_TEARDOWN:
	string_destroy(line, true);
	filez_destroy(file, true);
	return ret;
}

static bool empty_file(void) {
	filez_t *const file = temp_file();
	string_t *line;
	const char *actual;
	size_t len;

	printf("[HEADERPHANT] (filez): Checking an empty file...");

	if (file == NULL) {
		return false;
	}

	filez_rls(file);
	assert(file->err == FILE_ERR_OK);
	assert(file->len == 0U);
	assert(!feof(file->fp));

	line = filez_rl(file);
	if (line == NULL || line->err != STRING_ERR_OK) {
		string_destroy(line, true);
		filez_destroy(file, true);
		return false;
	}
	assert(file->err == FILE_ERR_OK && feof(file->fp));
	len = string_len(line);
	actual = string_cstr(line);
	assert(len == 0U && actual[0] == '\0');
	string_destroy(line, true);

	filez_destroy(file, false);
	assert(file->lines == NULL);
	filez_destroy(file, true);

	printf("PASS\n");

	return true;
}

static bool write_ops(void) {
	bool ret = false;

	static const char expected[] = "first\nsecond";
	static const char lines[] = "first\n\nsecond\n";
	char buff[sizeof(lines)];

	filez_t *const file = temp_file();
	string_t *const first = string_init("first\n");
	string_t *const second = string_init("second");

	struct stat info;
	int status;
	size_t len;

	// # BUFFERED WRITE FOLLOWED BY FLUSH #

	printf("[HEADERPHANT] (filez): Checking buffered writes and flush...");

	if (file == NULL || first == NULL || second == NULL ||
			first->err != STRING_ERR_OK || second->err != STRING_ERR_OK) {
		goto FILE_WRITE_TEARDOWN;
	}

	filez_write(file, first, false);
	assert(file->err == FILE_ERR_OK);

	filez_write(file, second, true);
	assert(file->err == FILE_ERR_OK);

	do {
		status = fstat(fileno(file->fp), &info);
	} while (status == -1 && errno == EINTR);
	if (status != 0) {
		goto FILE_WRITE_TEARDOWN;
	}

	assert((size_t)info.st_size == sizeof(expected) - 1U);

	rewind(file->fp);
	len = fread(buff, 1U, sizeof(buff), file->fp);
	assert(len == sizeof(expected) - 1U);
	assert(memcmp(buff, expected, len) == 0);

	printf("PASS\n");

	// # WRITELN APPENDS ONE NEWLINE EVEN WHEN THE INPUT ENDS IN ONE #

	printf("[HEADERPHANT] (filez): Checking writeln and flush...");

	rewind(file->fp);
	filez_writeln(file, first, false);
	assert(file->err == FILE_ERR_OK);
	filez_writeln(file, second, true);
	assert(file->err == FILE_ERR_OK);

	do {
		status = fstat(fileno(file->fp), &info);
	} while (status == -1 && errno == EINTR);
	if (status != 0) {
		goto FILE_WRITE_TEARDOWN;
	}
	assert((size_t)info.st_size == sizeof(lines) - 1U);

	// # READ BACK THE FLUSHED CONTENTS #

	rewind(file->fp);
	len = fread(buff, 1U, sizeof(buff), file->fp);
	assert(len == sizeof(lines) - 1U);
	assert(memcmp(buff, lines, len) == 0);

	printf("PASS\n");

	// # WRITE TO A CLOSED STREAM #

	printf("[HEADERPHANT] (filez): Checking a write to a closed stream...");

	filez_close(file);
	filez_write(file, first, true);
	assert(file->err == FILE_ERR_CLOSED);

	printf("PASS\n");

	ret = true;

FILE_WRITE_TEARDOWN:
	string_destroy(first, true);
	string_destroy(second, true);
	filez_destroy(file, true);
	return ret;
}

int main(void) {
	if (!init_ops()) {
		fprintf(stderr, "MAIN: file initialization test failed.\n");
		return EXIT_FAILURE;
	}

	if (!bulk_read()) {
		fprintf(stderr, "MAIN: bulk read test failed.\n");
		return EXIT_FAILURE;
	}

	if (!long_line() || !line_bounds() || !empty_file()) {
		fprintf(stderr, "MAIN: line read test failed.\n");
		return EXIT_FAILURE;
	}

	if (!write_ops()) {
		fprintf(stderr, "MAIN: file write test failed.\n");
		return EXIT_FAILURE;
	}

	return EXIT_SUCCESS;
}
