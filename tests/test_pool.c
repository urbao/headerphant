#undef NDEBUG // Keep test assertions enabled in every build.
#include <assert.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include <stdio.h>

// static void *test_malloc(const size_t size);
//
// // Observe FIFO allocation attempts without using any wrapped allocation size.
// #define malloc test_malloc
// #include "fifo.h" // IWYU pragma: keep
// #undef malloc

#include "pool.h"

static bool m_block_fifo_malloc;
static bool m_fifo_malloc_called;

typedef struct {
	const char *name;
	size_t n;
	size_t chunk;
} init_case_t;

typedef struct {
	size_t id;
	const char *name;
} record_t;

typedef struct node_s node_t;

struct node_s {
	record_t record;
	node_t *next;
};

// static void *test_malloc(const size_t size) {
// 	if (m_block_fifo_malloc) {
// 		m_fifo_malloc_called = true;
// 		return NULL;
// 	}
//
// 	return malloc(size);
// }

static bool slot_ops(void) {
	bool ret = false;

	static const char prefix[] = "[HEADERPHANT] (pool): ";

	static const char values[][sizeof("zero")] = {"zero", "one!", "two!", "last"};
	static const char replacement[] = "new!";
	static char foreign[sizeof(values[0])];

	enum { POOL_SLOTS = sizeof(values) / sizeof(values[0]) };
	const size_t chunk = sizeof(values[0]);
	const size_t released = POOL_SLOTS / 2U;

	pool_t *const pool = pool_init(POOL_SLOTS, chunk);
	char *slots[POOL_SLOTS], *slot;
	const char *expected;

	printf("%s===BEGIN POOL_SLOT_OPS===\n", prefix);

	// # POOL INITIALIZATION #

	printf("%sInitializing a pool...", prefix);

	if (pool == NULL || pool->err != POOL_ERR_OK) {
		goto POOL_SLOT_OPS_TEARDOWN;
	}

	printf("PASS\n");

	// # DISTINCT WRITABLE SLOTS #

	printf("%sFilling the pool with distinct writable slots...", prefix);

	for (size_t i = 0U; i < POOL_SLOTS; i++) {
		slots[i] = (char *)pool_alloc(pool);
		if (pool->err != POOL_ERR_OK) {
			goto POOL_SLOT_OPS_TEARDOWN;
		}

		assert(slots[i] != NULL);

		for (size_t j = 0U; j < i; j++) {
			assert(slots[i] != slots[j]);
		}

		memcpy(slots[i], values[i], chunk);
	}

	for (size_t i = 0U; i < POOL_SLOTS; i++) {
		assert(memcmp(slots[i], values[i], chunk) == 0);
	}

	printf("PASS\n");

	// # ALLOCATION FROM A FULL POOL #

	printf("%sChecking exhaustion and invalid frees...", prefix);

	slot = (char *)pool_alloc(pool);
	assert(slot == NULL);
	assert(pool->err != POOL_ERR_OK);

	// # REJECT A POINTER OUTSIDE THE POOL #

	pool_free(pool, foreign);
	assert(pool->err == POOL_ERR_NOTFOUND);

	// # REJECT A POINTER INSIDE A SLOT #

	pool_free(pool, slots[released] + 1U);
	assert(pool->err == POOL_ERR_NOTFOUND);

	// # INVALID FREES DO NOT RELEASE SLOTS #

	slot = (char *)pool_alloc(pool);
	assert(slot == NULL);
	assert(pool->err != POOL_ERR_OK);

	printf("PASS\n");

	// # REUSE THE RELEASED SLOT #

	printf("%sChecking reuse without disturbing live slots...", prefix);

	pool_free(pool, slots[released]);
	if (pool->err != POOL_ERR_OK) {
		goto POOL_SLOT_OPS_TEARDOWN;
	}

	slot = (char *)pool_alloc(pool);
	if (pool->err != POOL_ERR_OK) {
		goto POOL_SLOT_OPS_TEARDOWN;
	}

	assert(slot == slots[released]);
	memcpy(slot, replacement, chunk);

	// # LIVE SLOTS RETAIN THEIR CONTENTS #

	for (size_t i = 0U; i < POOL_SLOTS; i++) {
		expected = i == released ? replacement : values[i];
		assert(memcmp(slots[i], expected, chunk) == 0);
	}

	slot = (char *)pool_alloc(pool);
	assert(slot == NULL);
	assert(pool->err != POOL_ERR_OK);

	printf("PASS\n");

	// # REINITIALIZE A FULL POOL WITH ONE SLOT #

	printf("%sChecking in-place initialization and exhaustion...", prefix);

	pool_destroy(pool, false);
	pool_pinit(pool, 1U, chunk);
	if (pool->err != POOL_ERR_OK) {
		goto POOL_SLOT_OPS_TEARDOWN;
	}
	slot = (char *)pool_alloc(pool);
	assert(slot != NULL && pool->err == POOL_ERR_OK);
	memcpy(slot, replacement, chunk);

	slots[0] = (char *)pool_alloc(pool);
	assert(slots[0] == NULL && pool->err == POOL_ERR_INTERNAL);
	assert(memcmp(slot, replacement, chunk) == 0);

	printf("PASS\n");

	ret = true;

POOL_SLOT_OPS_TEARDOWN:
	pool_destroy(pool, true);
	return ret;
}

static bool node_ops(void) {
	bool ret = false;

	static const char prefix[] = "[HEADERPHANT] (pool): ";

	static const record_t records[] = {
		{ .id = 10U, .name = "head" },
		{ .id = 20U, .name = "middle" },
		{ .id = 30U, .name = "tail" },
	};
	static const record_t replacement = { .id = 40U, .name = "replacement" };

	enum { POOL_NODES = sizeof(records) / sizeof(records[0]) };
	const size_t middle = POOL_NODES / 2U;

	pool_t *const pool = pool_init(POOL_NODES, sizeof(node_t));
	void *slot;
	node_t *nodes[POOL_NODES], *node;
	const record_t *expected;

	printf("%s===BEGIN POOL_NODE_OPS===\n", prefix);

	if (pool == NULL || pool->err != POOL_ERR_OK) {
		goto POOL_NODE_OPS_TEARDOWN;
	}

	// # ALIGNMENT AND LINKING OF TYPED SLOTS #

	printf("%sChecking alignment and linking typed slots...", prefix);

	for (size_t i = 0U; i < POOL_NODES; i++) {
		slot = pool_alloc(pool);
		if (pool->err != POOL_ERR_OK) {
			goto POOL_NODE_OPS_TEARDOWN;
		}

		assert(slot != NULL);
		assert((uintptr_t)slot % _Alignof(node_t) == 0U);

		nodes[i] = (node_t *)slot;
		*nodes[i] = (node_t){ .record = records[i] };
		if (i > 0U) {
			nodes[i - 1U]->next = nodes[i];
		}
	}

	printf("PASS\n");

	// # REPLACE THE MIDDLE NODE IN PLACE #

	printf("%sReusing the middle slot and checking the linked records...", prefix);

	pool_free(pool, nodes[middle]);
	if (pool->err != POOL_ERR_OK) {
		goto POOL_NODE_OPS_TEARDOWN;
	}

	slot = pool_alloc(pool);
	if (pool->err != POOL_ERR_OK) {
		goto POOL_NODE_OPS_TEARDOWN;
	}

	assert(slot == nodes[middle]);

	node = (node_t *)slot;
	*node = (node_t){ .record = replacement, .next = nodes[middle + 1U] };

	// # TRAVERSE THE CHAIN AFTER REPLACEMENT #

	node = nodes[0];
	for (size_t i = 0U; i < POOL_NODES; i++) {
		expected = i == middle ? &replacement : &records[i];
		assert(node == nodes[i]);
		assert(node->record.id == expected->id);
		assert(strcmp(node->record.name, expected->name) == 0);
		node = node->next;
	}

	assert(node == NULL);

	printf("PASS\n");

	ret = true;

POOL_NODE_OPS_TEARDOWN:
	pool_destroy(pool, true);
	return ret;
}

static bool align_ops(void) {
	bool ret = false;

	static const char prefix[] = "[HEADERPHANT] (pool): ";

	const size_t capacity = 4U;
	const size_t align = _Alignof(max_align_t);

	pool_t *const pool = pool_init(capacity, sizeof(max_align_t));
	const void *slot;

	printf("%s===BEGIN POOL_ALIGN_OPS===\n", prefix);

	if (pool == NULL || pool->err != POOL_ERR_OK) {
		goto POOL_ALIGN_OPS_TEARDOWN;
	}

	printf("%sChecking max_align_t alignment of every slot...", prefix);

	for (size_t i = 0U; i < capacity; i++) {
		slot = pool_alloc(pool);
		if (pool->err != POOL_ERR_OK) {
			goto POOL_ALIGN_OPS_TEARDOWN;
		}

		assert(slot != NULL);
		assert((uintptr_t)slot % align == 0U);
	}

	printf("PASS\n");

	ret = true;

POOL_ALIGN_OPS_TEARDOWN:
	pool_destroy(pool, true);
	return ret;
}

static void init_error_ops(void) {
	static const char prefix[] = "[HEADERPHANT] (pool): ";

	enum { POOL_COUNT = 2U };
	const size_t ptr_size = sizeof(uint8_t *);
	const size_t too_many_slots = SIZE_MAX / ptr_size + 1U;

	static const init_case_t cases[] = {
		{ .name = "zero capacity", .n = 0U, .chunk = 1U },
		{ .name = "zero chunk size", .n = POOL_COUNT, .chunk = 0U },
		{ .name = "backing storage overflow", .n = POOL_COUNT, .chunk = SIZE_MAX / POOL_COUNT + 1U },
	};

	pool_t *pool;

	printf("%s===BEGIN POOL_INIT_ERROR_OPS===\n", prefix);

	// # ZERO DIMENSIONS AND BACKING STORAGE OVERFLOW #

	for (size_t i = 0U; i < sizeof(cases) / sizeof(cases[0]); i++) {
		printf("%sChecking rejection of %s...", prefix, cases[i].name);

		pool = pool_init(cases[i].n, cases[i].chunk);
		assert(pool != NULL);
		assert(pool->err == POOL_ERR_IVARG);

		pool_destroy(pool, true);
		pool = NULL;

		printf("PASS\n");
	}

	// # FREE-LIST OVERFLOW BEFORE ALLOCATION #

	if (ptr_size == 1U) {
		return;
	}

	printf("%sChecking free-list size overflow...", prefix);

	m_fifo_malloc_called = false;
	m_block_fifo_malloc = true;
	pool = pool_init(too_many_slots, 1U);
	m_block_fifo_malloc = false;

	assert(!m_fifo_malloc_called && "overflow reached the FIFO allocator");
	assert(pool != NULL);
	assert(pool->err == POOL_ERR_IVARG);

	pool_destroy(pool, true);

	printf("PASS\n");
}

int main(void) {
	pool_destroy(NULL, false);
	pool_destroy(NULL, true);

	if (!slot_ops()) {
		fprintf(stderr, "MAIN: Pool slot test failed.\n");
		return EXIT_FAILURE;
	}

	if (!node_ops()) {
		fprintf(stderr, "MAIN: Pool node test failed.\n");
		return EXIT_FAILURE;
	}

	if (!align_ops()) {
		fprintf(stderr, "MAIN: Pool alignment test failed.\n");
		return EXIT_FAILURE;
	}

	init_error_ops();
	return EXIT_SUCCESS;
}
