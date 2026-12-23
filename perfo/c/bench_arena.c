#include <stdlib.h>
#include <string.h>

#include "bench.h"
#include "arena.h"

static bool bench_allocate(arena_t *const arena, uint64_t **const slots, const size_t count,
	uint64_t *const elapsed, uint64_t *const checksum) {
	const uint64_t start = bench_start();

	for (size_t i = 0U; i < count; i++) {
		slots[i] = (uint64_t *)arena_alloc(arena, sizeof(**slots));
		if (arena->err != ARENA_ERR_OK || slots[i] == NULL) {
			return false;
		}
	}

	*elapsed += bench_elapsed(start);

	// # DISTINCT WRITABLE SLOTS IN A SINGLE ARENA #

	for (size_t i = 0U; i < count; i++) {
		*slots[i] = (uint64_t)i;
	}

	for (size_t i = 0U; i < count; i++) {
		if (*slots[i] != (uint64_t)i) {
			return false;
		}

		*checksum += 1U;
	}

	return true;
}

static bool bench_reset(arena_t *const *const arenas, uint64_t **const slots, const size_t count,
	uint64_t *const elapsed, uint64_t *const checksum) {
	uint64_t start;

	for (size_t i = 0U; i < count; i++) {
		slots[i] = (uint64_t *)arena_alloc(arenas[i], sizeof(**slots));
		if (arenas[i]->err != ARENA_ERR_OK || slots[i] == NULL) {
			return false;
		}
	}

	// # RESET INDEPENDENT FULL ARENAS #

	start = bench_start();

	for (size_t i = 0U; i < count; i++) {
		arena_reset(arenas[i]);
		if (arenas[i]->err != ARENA_ERR_OK) {
			return false;
		}
	}

	*elapsed += bench_elapsed(start);

	// # RESET REUSES THE FIRST ADDRESS #

	for (size_t i = 0U; i < count; i++) {
		if (arena_alloc(arenas[i], sizeof(**slots)) != slots[i]) {
			return false;
		}

		*checksum += 1U;
	}

	return true;
}

bool bench_run(const char *const op, const size_t count, const size_t capacity,
	uint64_t *const elapsed, uint64_t *const checksum) {
	bool ret = false;

	const bool reset = strcmp(op, "reset") == 0;
	const size_t n = reset
		? count
		: 1U;

	arena_t **const arenas = (arena_t **)calloc(n, sizeof(*arenas));
	uint64_t **const slots = (uint64_t **)calloc(count, sizeof(*slots));
	void *storage;

	if ((!reset && strcmp(op, "allocate") != 0) || capacity != (reset
		? 1U
		: count)) {
		goto ARENA_BENCH_TEARDOWN;
	}

	if (arenas == NULL || slots == NULL) {
		goto ARENA_BENCH_TEARDOWN;
	}

	// # ONE ARENA PER BATCH OR ONE PER RESET #

	bench_zero(slots, count * sizeof(*slots));

	for (size_t i = 0U; i < n; i++) {
		arenas[i] = arena_init(capacity * sizeof(**slots));
		if (arenas[i] == NULL || arenas[i]->err != ARENA_ERR_OK) {
			goto ARENA_BENCH_TEARDOWN;
		}

		storage = arena_alloc(arenas[i], capacity * sizeof(**slots));
		if (storage == NULL || arenas[i]->err != ARENA_ERR_OK) {
			goto ARENA_BENCH_TEARDOWN;
		}

		bench_zero(storage, capacity * sizeof(**slots));
		arena_reset(arenas[i]);
	}

	if (reset) {
		ret = bench_reset(arenas, slots, count, elapsed, checksum);
	} else {
		ret = bench_allocate(arenas[0], slots, count, elapsed, checksum);
	}

ARENA_BENCH_TEARDOWN:
	if (arenas != NULL) {
		for (size_t i = 0U; i < n; i++) {
			arena_destroy(arenas[i], true);
		}
	}

	free(slots);
	free(arenas);
	return ret;
}
