#include <stdlib.h>
#include <string.h>

#include "bench.h"
#include "vector.h"

static bool bench_append(const size_t count, const size_t capacity,
	uint64_t *const elapsed, uint64_t *const checksum) {
	bool ret = false;

	uint64_t *const values = (uint64_t *)malloc(count * sizeof(uint64_t));
	vector_t *const vec = vector_init(sizeof(uint64_t), capacity);
	const uint64_t *value;

	uint64_t start;

	if (values == NULL || vec == NULL || vec->err != VECTOR_ERR_OK) {
		goto VECTOR_BENCH_APPEND_TEARDOWN;
	}

	for (size_t i = 0U; i < count; i++) {
		values[i] = (uint64_t)i + 1U;
	}

	// # APPEND WITH OR WITHOUT CAPACITY GROWTH #

	start = bench_start();

	for (size_t i = 0U; i < count; i++) {
		vector_push_back(vec, &values[i]);
		if (vec->err != VECTOR_ERR_OK) {
			goto VECTOR_BENCH_APPEND_TEARDOWN;
		}
	}

	*elapsed += bench_elapsed(start);

	// # LENGTH AND INSERTION ORDER AFTER APPEND #

	if (vec->len != count) {
		goto VECTOR_BENCH_APPEND_TEARDOWN;
	}

	for (size_t i = 0U; i < count; i++) {
		value = (const uint64_t *)vector_get(vec, i);
		if (vec->err != VECTOR_ERR_OK || value == NULL || *value != values[i]) {
			goto VECTOR_BENCH_APPEND_TEARDOWN;
		}

		*checksum += *value;
	}

	ret = true;

VECTOR_BENCH_APPEND_TEARDOWN:
	vector_destroy(vec, true);
	free(values);
	return ret;
}

static bool bench_set(vector_t *const vec, const size_t *const indices, const size_t count,
	const uint64_t *const values, uint64_t *const elapsed) {
	const uint64_t start = bench_start();

	for (size_t i = 0U; i < count; i++) {
		vector_set(vec, indices[i], &values[i]);
		if (vec->err != VECTOR_ERR_OK) {
			return false;
		}
	}

	*elapsed += bench_elapsed(start);
	return true;
}

static bool bench_get(vector_t *const vec, const size_t *const indices, const size_t count,
	uint64_t *const output, uint64_t *const elapsed) {
	const uint64_t *value;

	const uint64_t start = bench_start();

	for (size_t i = 0U; i < count; i++) {
		value = (const uint64_t *)vector_get(vec, indices[i]);
		if (vec->err != VECTOR_ERR_OK || value == NULL) {
			return false;
		}

		output[i] = *value;
	}

	*elapsed += bench_elapsed(start);
	return true;
}

static bool access_values(const bool set, const size_t count, const size_t capacity,
	uint64_t *const elapsed, uint64_t *const checksum) {
	bool ret = false;

	uint64_t *const values = (uint64_t *)malloc(count * sizeof(*values));
	size_t *const indices = (size_t *)malloc(count * sizeof(*indices));
	uint64_t *const output = set
		? NULL
		: (uint64_t *)calloc(count, sizeof(*output));

	vector_t *const vec = vector_init(sizeof(*values), capacity);
	static const uint64_t zero = 0U;
	size_t index = 0U;
	const uint64_t *value;

	if (values == NULL || indices == NULL || (!set && output == NULL)) {
		goto VECTOR_BENCH_ACCESS_TEARDOWN;
	}

	if (vec == NULL || vec->err != VECTOR_ERR_OK) {
		goto VECTOR_BENCH_ACCESS_TEARDOWN;
	}

	// # ONE VISIT PER INDEX IN PERMUTED ORDER #

	for (size_t i = 0U; i < count; i++) {
		values[i] = (uint64_t)i + 1U;
		index = (index * BENCH_INDEX_MULTIPLIER + BENCH_INDEX_INCREMENT) & (count - 1U);
		indices[i] = index;

		vector_push_back(vec, set ? &zero : &values[i]);
		if (vec->err != VECTOR_ERR_OK) {
			goto VECTOR_BENCH_ACCESS_TEARDOWN;
		}
	}

	// # INDEXED WRITES OR READS WITH A CLEARED DESTINATION #

	if (set) {
		if (!bench_set(vec, indices, count, values, elapsed)) {
			goto VECTOR_BENCH_ACCESS_TEARDOWN;
		}
	} else {
		bench_zero(output, count * sizeof(*output));

		if (!bench_get(vec, indices, count, output, elapsed)) {
			goto VECTOR_BENCH_ACCESS_TEARDOWN;
		}
	}

	for (size_t i = 0U; i < count; i++) {
		value = set
			? (const uint64_t *)vector_get(vec, indices[i])
			: &output[i];

		if (set && (vec->err != VECTOR_ERR_OK || value == NULL)) {
			goto VECTOR_BENCH_ACCESS_TEARDOWN;
		}

		if (*value != values[set
			? i
			: indices[i]]) {
			goto VECTOR_BENCH_ACCESS_TEARDOWN;
		}

		*checksum += *value;
	}

	ret = true;

VECTOR_BENCH_ACCESS_TEARDOWN:
	vector_destroy(vec, true);
	free(output);
	free(indices);
	free(values);
	return ret;
}

static bool bench_pop(const size_t count, const size_t capacity,
	uint64_t *const elapsed, uint64_t *const checksum) {
	bool ret = false;

	const uint64_t value = 1U;

	vector_t *const vecs = (vector_t *)calloc(count, sizeof(*vecs));
	size_t *const indices = (size_t *)malloc(count * sizeof(*indices));

	size_t index = 0U;
	vector_t *vec;

	uint64_t start;

	if (vecs == NULL || indices == NULL) {
		goto VECTOR_BENCH_POP_TEARDOWN;
	}

	// # INDEPENDENT ONE-ELEMENT VECTORS #

	for (size_t i = 0U; i < count; i++) {
		vector_pinit(&vecs[i], sizeof(value), capacity);
		if (vecs[i].err != VECTOR_ERR_OK) {
			goto VECTOR_BENCH_POP_TEARDOWN;
		}

		index = (index * BENCH_INDEX_MULTIPLIER + BENCH_INDEX_INCREMENT) & (count - 1U);
		indices[i] = index;
	}

	for (size_t i = 0U; i < count; i++) {
		vector_push_back(&vecs[i], &value);
		if (vecs[i].err != VECTOR_ERR_OK) {
			goto VECTOR_BENCH_POP_TEARDOWN;
		}
	}

	// # POP ONCE FROM EACH VECTOR IN PERMUTED ORDER #

	start = bench_start();

	for (size_t i = 0U; i < count; i++) {
		vec = &vecs[indices[i]];
		vector_pop_back(vec);
		if (vec->err != VECTOR_ERR_OK) {
			goto VECTOR_BENCH_POP_TEARDOWN;
		}
	}

	*elapsed += bench_elapsed(start);

	for (size_t i = 0U; i < count; i++) {
		if (vecs[i].len != 0U) {
			goto VECTOR_BENCH_POP_TEARDOWN;
		}

		*checksum += 1U;
	}

	ret = true;

VECTOR_BENCH_POP_TEARDOWN:
	if (vecs != NULL) {
		for (size_t i = 0U; i < count; i++) {
			vector_destroy(&vecs[i], false);
		}
	}

	free(indices);
	free(vecs);
	return ret;
}

bool bench_run(const char *const op, const size_t count, const size_t capacity,
	uint64_t *const elapsed, uint64_t *const checksum) {
	const bool set = strcmp(op, "set") == 0;

	if (strcmp(op, "append") == 0) {
		return bench_append(count, capacity, elapsed, checksum);
	}

	if (strcmp(op, "pop") == 0) {
		return bench_pop(count, capacity, elapsed, checksum);
	}

	if (set || strcmp(op, "get") == 0) {
		return access_values(set, count, capacity, elapsed, checksum);
	}

	return false;
}
