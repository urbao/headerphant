/**
 * @file hashmap.h
 * @author you
 * @brief Hashmap exercise.
 *
 * Honestly this is one of the most
 * useful data structures in any lang
 * and it has always been a travesty
 * that C did not have one. That changes
 * now! You're going to make a hashmap
 * that takes on the big guys.
 *
 * To hash an arbitrary object (think int, string,
 * float, whatever) you really need to internalise
 * the fact that at the end of the day, everything
 * is just bytes, and you can cast it as such and
 * iterate through it as such.
 *
 * I have given you a hash function, that doesn't
 * mean you have to use it or it gives the best
 * performance. I encourage you to experiment.
 * There are also some hardware accelerated hash
 * functions you might try as well :)
 *
 */

#pragma once

#include <stddef.h>
#include <stdint.h>
#include <stdbool.h>

typedef enum {
	HASHMAP_ERR_OK,
	HASHMAP_ERR_ALLOC,
	HASHMAP_ERR_NOSPC,
	HASHMAP_ERR_NOTFOUND,
	HASHMAP_ERR_COLL_PLACED,
	HASHMAP_ERR_COLL_NOSPC,
} hashmap_err_e;

#define HASHMAP_FNV_OFFSET UINT64_C(14695981039346656037)
#define HASHMAP_FNV_PRIME UINT64_C(1099511628211)

static inline uint32_t hash_key(const void *const buff, const size_t size) {
	// Specifically, this is FNV1a hash function.

	uint64_t hash = HASHMAP_FNV_OFFSET;
	const unsigned char *const p = (const unsigned char *)buff;

	for (size_t i = 0U; i < size; i++) {
		hash ^= (uint64_t)p[i];
		hash *= HASHMAP_FNV_PRIME;
	}
	return (uint32_t)hash;
}

/**
 * @brief Map keyed by byte sequences.
 * @req
 * - `hashmap_err_e err`: Status of the last call, including `HASHMAP_ERR_OK`.
 * - `size_t n`: Slot count before applying the load limit.
 * - `size_t len`: Number of live entries.
 */
typedef struct hashmap_s hashmap_t;

/**
 * @brief Entry returned by lookup.
 * @req
 * - `void *data`: Pointer to the stored value.
 */
typedef struct hashitem_s hashitem_t;

/**
 * @brief Initialize an empty map in caller-provided storage.
 * @param[out] hmap Uninitialized or destroyed map.
 * @param[in] n Positive initial slot count.
 * @post err is HASHMAP_ERR_NOSPC for zero slots or size overflow and HASHMAP_ERR_ALLOC on allocation failure.
 */
static inline void hashmap_pinit(hashmap_t *const hmap, const size_t n);

/**
 * @brief Allocate and initialize an empty map.
 * @param[in] n Positive initial slot count.
 * @return Map with status from hashmap_pinit, or NULL if the map object cannot be allocated.
 */
static inline hashmap_t *hashmap_init(const size_t n);

/**
 * @brief Release the map and its copies of keys and values.
 * @param[in,out] hmap Initialized map or NULL.
 * @param[in] free_self Free the map object if true or reset it if false.
 */
static inline void hashmap_destroy(hashmap_t *const hmap, const bool free_self);

/**
 * @brief Double the slot count while preserving all live entries.
 * @param[in,out] hmap Initialized map.
 * @post On failure, preserve the original table and set HASHMAP_ERR_NOSPC for size overflow
 * or HASHMAP_ERR_ALLOC for allocation failure.
 */
static inline void hashmap_realloc(hashmap_t *const hmap);

/**
 * @brief Copy a key and value into the map.
 * @param[in,out] hmap Initialized map.
 * @param[in] key Caller-owned key bytes.
 * @param[in] key_s Key size in bytes.
 * @param[in] data Caller-owned value bytes.
 * @param[in] data_s Value size in bytes.
 * @post Double capacity before a new key would exceed 75% live occupancy. Deleted keys do not count.
 * @post If both key size and bytes match, replace the value without growing the table.
 * @post The caller may reuse both source buffers immediately after insertion.
 * @post Distinct keys with identical hashes must remain independently retrievable after growth.
 */
static inline void hashmap_insert(hashmap_t *const hmap, void *const key,
	const size_t key_s, void *const data, const size_t data_s);

/**
 * @brief Look up an entry by key bytes and size.
 * @param[in,out] hmap Initialized map.
 * @param[in] key Search key.
 * @param[in] key_s Key size in bytes.
 * @return Borrowed entry until growth, removal or destruction, or NULL if absent.
 * @note Replacing a value invalidates the previous data pointer.
 * @post err is HASHMAP_ERR_NOTFOUND if the key is absent.
 */
static inline hashitem_t *hashmap_get(hashmap_t *const hmap, const void *const key, const size_t key_s);

/**
 * @brief Remove an entry without disrupting lookup of other keys.
 * @param[in,out] hmap Initialized map.
 * @param[in] key Search key.
 * @param[in] key_s Key size in bytes.
 * @post err is HASHMAP_ERR_NOTFOUND if the key is absent.
 */
static inline void hashmap_delete(hashmap_t *const hmap, const void *const key, const size_t key_s);
