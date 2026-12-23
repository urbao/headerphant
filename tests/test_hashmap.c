#undef NDEBUG
#include <assert.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdlib.h>

#include <stdio.h>

#include "hashmap.h"

static void pinit_ops(void) {
	const size_t capacity = 8U;
	static char keys[] = "abc";
	const size_t count = sizeof(keys) - 1U;
	hashmap_t map;
	const hashitem_t *item;

	// # INVALID SLOT COUNTS AND REINITIALIZATION #

	printf("[HEADERPHANT] (hashmap): Checking in-place initialization and slot limits...");

	hashmap_pinit(&map, 0U);
	assert(map.err == HASHMAP_ERR_NOSPC);
	hashmap_destroy(&map, false);

	hashmap_pinit(&map, SIZE_MAX);
	assert(map.err == HASHMAP_ERR_NOSPC);
	hashmap_destroy(&map, false);

	hashmap_pinit(&map, capacity);
	assert(map.err == HASHMAP_ERR_OK && map.n == capacity);

	printf("PASS\n");

	// # EXPLICIT GROWTH AFTER DELETION #

	printf("[HEADERPHANT] (hashmap): Growing a partially filled map after deletion...");

	for (size_t i = 0U; i < count; i++) {
		hashmap_insert(&map, &keys[i], sizeof(keys[i]), &i, sizeof(i));
		assert(map.err == HASHMAP_ERR_OK);
	}
	hashmap_delete(&map, &keys[0], sizeof(keys[0]));
	assert(map.err == HASHMAP_ERR_OK);

	hashmap_realloc(&map);
	assert(map.err == HASHMAP_ERR_OK && map.n == capacity * 2U);
	item = hashmap_get(&map, &keys[0], sizeof(keys[0]));
	assert(item == NULL && map.err == HASHMAP_ERR_NOTFOUND);
	for (size_t i = 1U; i < count; i++) {
		item = hashmap_get(&map, &keys[i], sizeof(keys[i]));
		assert(map.err == HASHMAP_ERR_OK && item != NULL);
		assert(*(const size_t *)item->data == i);
	}

	hashmap_destroy(&map, false);
	printf("PASS\n");
}

static bool int_ops_no_grow(void) {
	bool ret = false;

	static const char prefix[] = "[HEADERPHANT] (hashmap): ";

	const size_t hmap_size = 256U;
	const size_t first = 329423U;
	const size_t end = first + hmap_size * 3U / 4U;

	hashmap_t *const hmap = hashmap_init(hmap_size);
	int value;
	const hashitem_t *out;

	printf("%s===BEGIN HASHMAP_INT_OPS_NO_GROW===\n", prefix);

	if (hmap == NULL || hmap->err != HASHMAP_ERR_OK) {
		goto HASHMAP_INT_OPS_NO_GROW_TEARDOWN;
	}

	// # INITIAL TABLE CAPACITY #

	printf("%sChecking post-init size...", prefix);
	assert(hmap->n == hmap_size);

	printf("PASS\n");

	// # INSERT INTEGER KEYS WITHOUT GROWTH #

	for (size_t i = first; i < end; i++) {
		value = (int)(i - first);
		hashmap_insert(hmap, &i, sizeof(i), &value, sizeof(value));
		if (hmap->err != HASHMAP_ERR_OK) {
			goto HASHMAP_INT_OPS_NO_GROW_TEARDOWN;
		}
	}

	assert(hmap->n == hmap_size);

	// # LOOK UP EVERY INSERTED VALUE #

	for (size_t i = first; i < end; i++) {
		out = hashmap_get(hmap, &i, sizeof(i));
		assert(hmap->err == HASHMAP_ERR_OK);
		assert(out != NULL && *(const int *)out->data == (int)(i - first));
	}

	ret = true;

HASHMAP_INT_OPS_NO_GROW_TEARDOWN:
	hashmap_destroy(hmap, true);
	return ret;
}

static bool collision_ops(void) {
	bool ret = false;

	const size_t capacity = 4U, initial = 3U;
	// The first two pairs hash to 0xf65c3cff and 0x4f11c8f7, both starting in the last slot.
	static char keys[][sizeof("hbuiyod")] = {"hbuiyod", "cpqrcep", "wlfefth", "hxzraod", "another"};
	const size_t key_s = sizeof(keys[0]) - 1U;
	const size_t count = sizeof(keys) / sizeof(keys[0]);
	size_t replacement = count;

	hashmap_t *const map = hashmap_init(capacity);
	const hashitem_t *item;

	// # COLLIDING KEYS WRAP TO THE FIRST SLOT #

	printf("[HEADERPHANT] (hashmap): Checking collisions, deletion and growth...\n");

	if (map == NULL || map->err != HASHMAP_ERR_OK) {
		goto HASHMAP_COLLISION_TEARDOWN;
	}

	assert(map->len == 0U);

	for (size_t i = 0U; i < initial; i++) {
		hashmap_insert(map, keys[i], key_s, &i, sizeof(i));
		if (map->err != HASHMAP_ERR_OK) {
			goto HASHMAP_COLLISION_TEARDOWN;
		}
	}
	assert(map->n == capacity);
	assert(map->len == initial);

	// # REPLACE A VALUE AT THE LOAD LIMIT #

	hashmap_insert(map, keys[0], key_s, &replacement, sizeof(replacement));
	if (map->err != HASHMAP_ERR_OK) {
		goto HASHMAP_COLLISION_TEARDOWN;
	}
	assert(map->n == capacity);
	assert(map->len == initial);
	item = hashmap_get(map, keys[0], key_s);
	assert(item != NULL && *(const size_t *)item->data == replacement);

	// # LOOKUP WITH A LONGER KEY #

	item = hashmap_get(map, keys, sizeof(keys));
	assert(item == NULL && map->err == HASHMAP_ERR_NOTFOUND);

	// # DELETION PRESERVES THE COLLIDING KEY #

	hashmap_delete(map, keys[0], key_s);
	assert(map->err == HASHMAP_ERR_OK);
	assert(map->len == initial - 1U);

	item = hashmap_get(map, keys[1], key_s);
	assert(item != NULL && *(const size_t *)item->data == 1U);

	// # GROWTH WITH COLLIDING KEYS #

	for (size_t i = initial; i < count; i++) {
		hashmap_insert(map, keys[i], key_s, &i, sizeof(i));
		if (map->err != HASHMAP_ERR_OK) {
			goto HASHMAP_COLLISION_TEARDOWN;
		}
		assert(map->n == (i == initial ? capacity : capacity * 2U));
	}

	assert(map->len == count - 1U);

	// # DELETED AND SURVIVING KEYS AFTER GROWTH #

	hashmap_delete(map, keys[0], key_s);
	assert(map->err == HASHMAP_ERR_NOTFOUND);

	for (size_t i = 1U; i < count; i++) {
		item = hashmap_get(map, keys[i], key_s);
		assert(item != NULL && *(const size_t *)item->data == i);
	}

	ret = true;

HASHMAP_COLLISION_TEARDOWN:
	hashmap_destroy(map, true);
	return ret;
}

int main(void) {
	hashmap_destroy(NULL, false);
	hashmap_destroy(NULL, true);
	pinit_ops();

	if (!int_ops_no_grow() || !collision_ops()) {
		fprintf(stderr, "MAIN: Hashmap test failed.\n");
		return EXIT_FAILURE;
	}

	return EXIT_SUCCESS;
}
