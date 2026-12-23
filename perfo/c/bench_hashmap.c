#include <stdlib.h>
#include <string.h>

#include <stdio.h>

#include "bench.h"
#include "hashmap.h"

typedef struct {
	char *bytes;
	size_t len;
} bench_key_t;

static bool make_key(bench_key_t *const key, const size_t index, const char *const domain) {
	enum { BENCH_KEY_BYTES = sizeof("user-18446744073709551615@example.com") };
	int len;

	key->bytes = (char *)malloc(BENCH_KEY_BYTES);
	if (key->bytes == NULL) {
		return false;
	}

	len = snprintf(key->bytes, BENCH_KEY_BYTES, "user-%zu@%s", index, domain);
	if (len < 0 || len >= BENCH_KEY_BYTES) {
		return false;
	}

	key->len = (size_t)len;
	return true;
}

static void free_keys(bench_key_t *const keys, const size_t count) {
	if (keys == NULL) {
		return;
	}

	for (size_t i = 0U; i < count; i++) {
		free(keys[i].bytes);
	}
	free(keys);
}

static bool bench_insert(hashmap_t *const map, const bench_key_t *const keys, uint64_t *const values,
	const size_t count, uint64_t *const elapsed) {
	const uint64_t start = bench_start();

	for (size_t i = 0U; i < count; i++) {
		hashmap_insert(map, keys[i].bytes, keys[i].len, &values[i], sizeof(*values));
		if (map->err != HASHMAP_ERR_OK) {
			return false;
		}
	}

	*elapsed += bench_elapsed(start);
	return true;
}

static bool bench_get(hashmap_t *const map, const bench_key_t *const queries, uint64_t *const output,
	const size_t count, uint64_t *const elapsed) {
	const hashitem_t *item;

	const uint64_t start = bench_start();

	for (size_t i = 0U; i < count; i++) {
		item = hashmap_get(map, queries[i].bytes, queries[i].len);
		if (map->err != HASHMAP_ERR_OK && map->err != HASHMAP_ERR_NOTFOUND) {
			return false;
		}

		output[i] = item == NULL
			? 0U
			: *(const uint64_t *)item->data;
	}

	*elapsed += bench_elapsed(start);
	return true;
}

static bool bench_delete(hashmap_t *const map, const bench_key_t *const queries,
	const size_t count, uint64_t *const elapsed) {
	const uint64_t start = bench_start();

	for (size_t i = 0U; i < count; i++) {
		hashmap_delete(map, queries[i].bytes, queries[i].len);
		if (map->err != HASHMAP_ERR_OK) {
			return false;
		}
	}

	*elapsed += bench_elapsed(start);
	return true;
}

bool bench_run(const char *const op, const size_t count, const size_t capacity,
	uint64_t *const elapsed, uint64_t *const checksum) {
	bool ret = false;

	const bool insert = strcmp(op, "insert") == 0;
	const bool get = strcmp(op, "get") == 0;
	const bool miss = get && capacity != count;

	const char *const domain = miss
		? "example.net"
		: "example.com";

	bench_key_t *const keys = (bench_key_t *)calloc(count, sizeof(*keys));
	uint64_t *const values = (uint64_t *)calloc(count, sizeof(*values));
	bench_key_t *const queries = insert
		? NULL
		: (bench_key_t *)calloc(count, sizeof(*queries));
	uint64_t *const output = get
		? (uint64_t *)malloc(count * sizeof(*output))
		: NULL;

	hashmap_t *const map = hashmap_init(insert
		? capacity
		: count * 2U);
	size_t index = 0U;
	const hashitem_t *item;

	if (!insert && !get && strcmp(op, "delete") != 0) {
		goto MAP_BENCH_TEARDOWN;
	}

	if (keys == NULL || values == NULL || (!insert && queries == NULL) || (get && output == NULL)) {
		goto MAP_BENCH_TEARDOWN;
	}

	if (map == NULL || map->err != HASHMAP_ERR_OK) {
		goto MAP_BENCH_TEARDOWN;
	}

	// # PERMUTED QUERIES WITH MATCHING KEY LENGTHS #

	for (size_t i = 0U; i < count; i++) {
		if (!make_key(&keys[i], i, "example.com")) {
			goto MAP_BENCH_TEARDOWN;
		}

		values[i] = (uint64_t)i + 1U;

		if (insert) {
			continue;
		}

		index = (index * BENCH_INDEX_MULTIPLIER + BENCH_INDEX_INCREMENT) & (count - 1U);
		if (!make_key(&queries[i], index, domain)) {
			goto MAP_BENCH_TEARDOWN;
		}
	}

	// # PREFILL THE MAP FOR LOOKUP AND DELETION #

	if (!insert) {
		for (size_t i = 0U; i < count; i++) {
			hashmap_insert(map, keys[i].bytes, keys[i].len, &values[i], sizeof(*values));
			if (map->err != HASHMAP_ERR_OK) {
				goto MAP_BENCH_TEARDOWN;
			}
		}
	}

	// # INSERT, LOOKUP OR DELETION WITH WARM STORAGE #

	if (insert) {
		hashmap_insert(map, keys[0].bytes, keys[0].len, &values[0], sizeof(*values));
		if (map->err != HASHMAP_ERR_OK) {
			goto MAP_BENCH_TEARDOWN;
		}

		hashmap_delete(map, keys[0].bytes, keys[0].len);
		if (map->err != HASHMAP_ERR_OK) {
			goto MAP_BENCH_TEARDOWN;
		}

		if (!bench_insert(map, keys, values, count, elapsed)) {
			goto MAP_BENCH_TEARDOWN;
		}
	} else if (get) {
		memset(output, UINT8_MAX, count * sizeof(*output));

		if (!bench_get(map, queries, output, count, elapsed)) {
			goto MAP_BENCH_TEARDOWN;
		}
	} else if (!bench_delete(map, queries, count, elapsed)) {
		goto MAP_BENCH_TEARDOWN;
	}

	// # FINAL SIZE AND VALUE FOR EACH KEY #

	if (map->len != (insert || get
		? count
		: 0U)) {
		goto MAP_BENCH_TEARDOWN;
	}

	index = 0U;
	for (size_t i = 0U; i < count; i++) {
		if (get) {
			index = (index * BENCH_INDEX_MULTIPLIER + BENCH_INDEX_INCREMENT) & (count - 1U);

			if (output[i] != (miss
				? 0U
				: values[index])) {
				goto MAP_BENCH_TEARDOWN;
			}

			*checksum += output[i];
			continue;
		}

		item = hashmap_get(map, keys[i].bytes, keys[i].len);
		if (insert) {
			if (item == NULL || *(const uint64_t *)item->data != values[i]) {
				goto MAP_BENCH_TEARDOWN;
			}

			*checksum += *(const uint64_t *)item->data;
		} else if (item != NULL || map->err != HASHMAP_ERR_NOTFOUND) {
			goto MAP_BENCH_TEARDOWN;
		} else {
			*checksum += 1U;
		}
	}

	ret = true;

MAP_BENCH_TEARDOWN:
	hashmap_destroy(map, true);
	free(output);
	free_keys(queries, count);
	free(values);
	free_keys(keys, count);
	return ret;
}
