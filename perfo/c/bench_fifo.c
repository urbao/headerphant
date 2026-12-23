#include <stdlib.h>
#include <string.h>

#include "bench.h"
#include "fifo.h"

static inline bool bench_push(fifo_t *const q, const uint64_t *const values, const size_t count,
	uint64_t *const elapsed) {
	const uint64_t start = bench_start();

	for (size_t i = 0U; i < count; i++) {
		fifo_push(q, &values[i]);
		if (q->err != FIFO_ERR_OK) {
			return false;
		}
	}

	*elapsed += bench_elapsed(start);
	return q->len == count;
}

static inline bool drain(fifo_t *const q, uint64_t *const out, const size_t count) {
	for (size_t i = 0U; i < count; i++) {
		fifo_pop(q, &out[i]);
		if (q->err != FIFO_ERR_OK) {
			return false;
		}
	}

	return true;
}

static bool bench_pop(fifo_t *const q, const uint64_t *const values, uint64_t *const out,
	const size_t count, uint64_t *const elapsed) {
	uint64_t start;

	for (size_t i = 0U; i < count; i++) {
		fifo_push(q, &values[i]);
		if (q->err != FIFO_ERR_OK) {
			return false;
		}
	}

	if (q->len != count) {
		return false;
	}

	// # POP FROM A PREFILLED QUEUE #

	start = bench_start();

	if (!drain(q, out, count)) {
		return false;
	}

	*elapsed += bench_elapsed(start);
	return true;
}

bool bench_run(const char *const op, const size_t count, const size_t capacity,
	uint64_t *const elapsed, uint64_t *const checksum) {
	bool ret = false, ok;

	const bool pop = strcmp(op, "pop") == 0;
	const size_t warm = count < capacity ? count : capacity;

	uint64_t *const values = (uint64_t *)calloc(count, sizeof(*values));
	uint64_t *const out = (uint64_t *)calloc(count, sizeof(*out));

	fifo_t *const q = fifo_init(sizeof(*values), capacity);

	if (values == NULL || out == NULL || q == NULL || q->err != FIFO_ERR_OK) {
		goto FIFO_BENCH_TEARDOWN;
	}

	if (!pop && strcmp(op, "push") != 0) {
		goto FIFO_BENCH_TEARDOWN;
	}

	for (size_t i = 0U; i < count; i++) {
		values[i] = (uint64_t)i + 1U;
	}

	// Touch the reserved slots without growing the queue.
	if (!pop) {
		for (size_t i = 0U; i < warm; i++) {
			fifo_push(q, &out[i]);
			if (q->err != FIFO_ERR_OK) {
				goto FIFO_BENCH_TEARDOWN;
			}
		}

		if (!drain(q, out, warm) || q->len != 0U || q->n != capacity) {
			goto FIFO_BENCH_TEARDOWN;
		}
	}

	bench_zero(out, count * sizeof(*out));

	// # PUSH OR POP WITH THE OPPOSITE OPERATION OUTSIDE TIMING #

	if (pop) {
		ok = bench_pop(q, values, out, count, elapsed);
	} else {
		ok = bench_push(q, values, count, elapsed);
	}

	if (!ok) {
		goto FIFO_BENCH_TEARDOWN;
	}

	// # EMPTY QUEUE AND FIFO ORDER AFTER DRAINING #

	if (!pop && !drain(q, out, count)) {
		goto FIFO_BENCH_TEARDOWN;
	}

	if (q->len != 0U) {
		goto FIFO_BENCH_TEARDOWN;
	}

	for (size_t i = 0U; i < count; i++) {
		if (out[i] != values[i]) {
			goto FIFO_BENCH_TEARDOWN;
		}

		*checksum += out[i];
	}

	ret = true;

FIFO_BENCH_TEARDOWN:
	fifo_destroy(q, true);
	free(out);
	free(values);
	return ret;
}
