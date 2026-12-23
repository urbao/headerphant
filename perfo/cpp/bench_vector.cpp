#include <memory>
#include <string_view>
#include <vector>

#include "bench.h"

static bool bench_append(const size_t count, const size_t capacity,
	uint64_t *const elapsed, uint64_t *const checksum) {
	std::vector<uint64_t> values(count);
	const auto vec = std::make_unique<std::vector<uint64_t>>();

	vec->reserve(capacity);

	for (size_t i = 0U; i < count; i++) {
		values[i] = static_cast<uint64_t>(i) + 1U;
	}

	// # APPEND WITH OR WITHOUT CAPACITY GROWTH #

	const uint64_t start = bench_start();

	for (size_t i = 0U; i < count; i++) {
		vec->push_back(values[i]);
	}

	*elapsed += bench_elapsed(start);

	// # LENGTH AND INSERTION ORDER AFTER APPEND #

	if (vec->size() != count) {
		return false;
	}

	for (size_t i = 0U; i < count; i++) {
		if ((*vec)[i] != values[i]) {
			return false;
		}

		*checksum += (*vec)[i];
	}

	return true;
}

static uint64_t bench_set(std::vector<uint64_t> &vec, const std::vector<size_t> &indices,
	const std::vector<uint64_t> &values) {
	const uint64_t start = bench_start();

	for (size_t i = 0U; i < indices.size(); i++) {
		vec.at(indices[i]) = values[i];
	}

	return bench_elapsed(start);
}

static uint64_t bench_get(const std::vector<uint64_t> &vec, const std::vector<size_t> &indices,
	std::vector<uint64_t> &output) {
	const uint64_t start = bench_start();

	for (size_t i = 0U; i < indices.size(); i++) {
		output[i] = vec.at(indices[i]);
	}

	return bench_elapsed(start);
}

static bool access_values(const bool set, const size_t count, const size_t capacity,
	uint64_t *const elapsed, uint64_t *const checksum) {
	std::vector<uint64_t> values(count);
	std::vector<size_t> indices(count);
	std::vector<uint64_t> output(set
		? 0U
		: count);

	const auto vec = std::make_unique<std::vector<uint64_t>>();
	size_t index = 0U;

	vec->reserve(capacity);

	// # ONE VISIT PER INDEX IN PERMUTED ORDER #

	for (size_t i = 0U; i < count; i++) {
		values[i] = static_cast<uint64_t>(i) + 1U;
		index = (index * BENCH_INDEX_MULTIPLIER + BENCH_INDEX_INCREMENT) & (count - 1U);
		indices[i] = index;

		vec->push_back(values[i]);
	}

	// # INDEXED WRITES OR READS WITH A CLEARED DESTINATION #

	if (set) {
		bench_zero(vec->data(), count * sizeof(uint64_t));

		*elapsed += bench_set(*vec, indices, values);
	} else {
		bench_zero(output.data(), count * sizeof(uint64_t));

		*elapsed += bench_get(*vec, indices, output);
	}

	for (size_t i = 0U; i < count; i++) {
		const uint64_t value = set
			? (*vec)[indices[i]]
			: output[i];

		if (value != values[set
			? i
			: indices[i]]) {
			return false;
		}

		*checksum += value;
	}

	return true;
}

static bool bench_pop(const size_t count, const size_t capacity,
	uint64_t *const elapsed, uint64_t *const checksum) {
	const uint64_t value = 1U;

	std::vector<std::vector<uint64_t>> vecs(count);
	std::vector<size_t> indices(count);
	size_t index = 0U;

	// # INDEPENDENT ONE-ELEMENT VECTORS #

	for (size_t i = 0U; i < count; i++) {
		vecs[i].reserve(capacity);

		index = (index * BENCH_INDEX_MULTIPLIER + BENCH_INDEX_INCREMENT) & (count - 1U);
		indices[i] = index;
	}

	for (size_t i = 0U; i < count; i++) {
		vecs[i].push_back(value);
	}

	// # POP ONCE FROM EACH VECTOR IN PERMUTED ORDER #

	const uint64_t start = bench_start();

	for (size_t i = 0U; i < count; i++) {
		vecs[indices[i]].pop_back();
	}

	*elapsed += bench_elapsed(start);

	for (size_t i = 0U; i < count; i++) {
		if (!vecs[i].empty()) {
			return false;
		}

		*checksum += 1U;
	}

	return true;
}

bool bench_run(const char *const name, const size_t count, const size_t capacity,
	uint64_t *const elapsed, uint64_t *const checksum) {
	const std::string_view op(name);
	const bool set = op == "set";

	if (op == "append") {
		return bench_append(count, capacity, elapsed, checksum);
	}

	if (op == "pop") {
		return bench_pop(count, capacity, elapsed, checksum);
	}

	if (set || op == "get") {
		return access_values(set, count, capacity, elapsed, checksum);
	}

	return false;
}
