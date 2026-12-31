/**
 * @file bloom.h
 * @author yzchen
 * @brief Bloom filter exercise.
 *
 * 'Bloom' is a pretty cool name, don't you
 * think? I'm sure Burton Bloom thought so
 * too. Bloom filters are a probabilistic
 * data structure similar to hashmaps, except
 * instead of ensuring that a hash is either
 * present or not present, there is a chance
 * for false-positives. There is never a chance
 * of a false-negative.
 *
 * Why would you ever want this? Well, consider
 * how much memory a bloom filter (which works on bits)
 * stores vs. a hashmap and you can see why services
 * at massive scale would use them for things like
 * username duplication detection.
 *
 * There are some funky maths techniques here
 * which are a little weird, so I'll link you
 * a resource I found useful while doing it
 * myself:
 *
 * - https://www.calabro.io/ohbf
 * - https://github.com/Claudenw/BloomFilters/wiki/Bloom-Filters----An-overview
 * - https://stackoverflow.com/questions/48727174/bloom-filters-and-its-multiple-hash-functions
 *
 */

#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>

typedef enum {
	BLOOM_ERR_OK,
	BLOOM_ERR_ALLOC,
    BLOOM_ERR_IVARG,
} bloom_err_e;

/**
 * @brief Fixed-size bitset for approximate membership tests.
 * @req
 * - `bloom_err_e err`: Status of the last call, including `BLOOM_ERR_OK`.
 * - `size_t n`: Size of the bitset in bytes.
 * - `size_t nbit`: Number of bits in the bitset.
 * - `size_t nhash`: Number of probes per key.
 * - `size_t len`: Number of insertions, including duplicates.
 * - `uint8_t *backer`: Bitset storage.
 */
typedef struct bloom_s{
    bloom_err_e err;
    size_t n;
    size_t nbit;
    size_t nhash;
    size_t len;
    uint8_t *backer;
}bloom_t;

/**
 * @brief Hash a byte sequence with 64-bit FNV-1a(Fowler–Noll–Vo hash function, variant 1a).
 * @param[in] buff Source bytes, possibly containing nulls.
 * @param[in] size Number of bytes to hash.
 * @return Hash of the supplied bytes, or the offset basis for an empty key.
 */
static inline uint64_t fnv(const void *const buff, const size_t size){
    // init hash with offset_basis (14695981039346656037 used at 64bit case)
    // for each byte in the input, hash = hash XOR byte
    // hash = (hash * FNV_prime) mod 2^N (FNV_prime: 1099511628211 at 64bit case)
    // the reason we don't need to take modulo of 2^N is because the overflow
    // action of uint64_t is actually taking modulo of 2^64 (only unsigned type)
    uint64_t hash = 14695981039346656037ULL;
    if(size==0 || !buff){
        return hash;
    }

    const uint8_t *bytes = (const uint8_t*)buff;
    const uint64_t FNV_prime = 1099511628211ULL;
    for(size_t i=0; i<size; i++){
        hash ^= bytes[i];
        hash = hash * FNV_prime;
    }
    return hash;
}

/**
 * @brief Initialize a filter with all bits clear and len set to zero.
 * @param[out] blo Uninitialized or destroyed filter.
 * @param[in] n Positive bitset size in bytes.
 * @param[in] nhash Positive number of probes per key.
 * @post err is BLOOM_ERR_ALLOC if bitset allocation fails.
 */
static inline void bloom_pinit(bloom_t *const blo, const size_t n, const size_t nhash){
    if(!blo){
        return;
    }
    *blo = (bloom_t){0};
    if(n==0 || nhash==0 || n>(SIZE_MAX>>3)){
        blo->err = BLOOM_ERR_IVARG;
        return;
    }
    blo->backer = calloc(n, sizeof(uint8_t));
    if(!blo->backer){
        blo->err = BLOOM_ERR_ALLOC;
        return;
    }
    blo->n = n;
    blo->nhash = nhash;
    blo->len = 0;
    blo->nbit = n*8;
    blo->err = BLOOM_ERR_OK;
    return;
}

/**
 * @brief Allocate and initialize an empty filter.
 * @param[in] n Positive bitset size in bytes.
 * @param[in] nhash Positive number of probes per key.
 * @return Filter with status from bloom_pinit, or NULL if the object cannot be allocated.
 */
static inline bloom_t *bloom_init(const size_t n, const size_t nhash){
    bloom_t *blo = malloc(sizeof(bloom_t));
    if(!blo){
        return NULL;
    }
    bloom_pinit(blo, n, nhash);
    return blo;
}

/**
 * @brief Release the bitset.
 * @param[in,out] blo Initialized filter or NULL.
 * @param[in] free_self Free the filter object if true or reset it if false.
 */
static inline void bloom_destroy(bloom_t *const blo, const bool free_self){
    if(!blo){
        return;
    }
    free(blo->backer);
    if(free_self){
        free(blo);
        return;
    }
    *blo = (bloom_t){0};
    return;
}

/**
 * @brief Wrap a probe modulo nbit and locate it in the bitset.
 * @param[in] blo Filter with a nonzero bit count.
 * @param[in] hash Probe value.
 * @param[out] bit Mask within the byte, starting at the least significant bit.
 * @param[out] byte Zero-based byte index.
 */
static inline void bloom_calc_pos(bloom_t *const blo, const uint64_t hash, size_t *const bit, size_t *const byte){
    if(!blo){
        return;
    }
    if(bit==0 || byte==0 || blo->nbit<=0){
        blo->err = BLOOM_ERR_IVARG;
        return;
    }
    // make sure the hash falls within the nbit range
    const size_t blo_idx = (size_t)(hash % blo->nbit);
    // convert the blo_idx to which byte and which bit of that byte
    // blo_idx >> 3 equals to blo_idx / 8
    // blo_idx & 7U equals to blo_idx % 8
    *byte = blo_idx >> 3;
    *bit = (size_t)1U << (blo_idx&7U);
    blo->err = BLOOM_ERR_OK;
    return;
}

/**
 * @brief Read one bit without changing the filter.
 * @param[in] blo Initialized filter.
 * @param[in] bit Zero-based bit index below nbit.
 * @return True if the bit is set.
 */
static inline bool bloom_get_bit(bloom_t *const blo, const uint64_t bit){
    if(!blo){
        return false;
    }
    if(!blo->backer){
        blo->err = BLOOM_ERR_ALLOC;
        return false;
    }
    if(bit >= blo->nbit){
        blo->err = BLOOM_ERR_IVARG;
        return false;
    }
    const size_t byte_idx = (size_t)bit >> 3;
    const size_t bit_idx = (size_t)(bit & 7U);
    const uint8_t byte_val = (uint8_t)blo->backer[byte_idx];
    return (((byte_val>>bit_idx) & 1U)==1)?true:false;
}

/**
 * @brief Set all probe bits without clearing earlier bits. Increment len once per call.
 * @param[in,out] blo Initialized filter.
 * @param[in] data Key bytes. The filter does not retain the pointer.
 * @param[in] data_s Key size in bytes, possibly zero.
 * @note Split the 64-bit FNV-1a hash into high and low 32-bit halves. Probe zero
 * is high. For i >= 1, probe i is the previous probe plus `i * (low | 1)`.
 */
static inline void bloom_set(bloom_t *const blo, void *const data, const size_t data_s){
    if(!blo){
        return;
    }
    if(!blo->backer){
        blo->err = BLOOM_ERR_ALLOC;
        return;
    }
    if(blo->nhash==0 || blo->nbit==0 || (!data && data_s > 0)){
        blo->err = BLOOM_ERR_IVARG;
        return;
    }
    // Split the 64-bit FNV-1a hash into high (probe 0) and odd low (stride) halves.
    /**
     * @note Derives multiple probe positions from one hash instead of k separate
     *       hash functions. Unlike classic Kirsch-Mitzenmacher double hashing, this
     *       exercise uses an accumulating stride with an odd step (low | 1) as a
     *       heuristic to reduce period alignment; keep bloom_set and bloom_get
     *       strictly identical to preserve zero false negatives.
     */
	const uint64_t h = fnv(data, data_s);
	uint64_t probe = h >> 32;
	const uint64_t step = (h & 0xFFFFFFFFULL) | 1ULL;
    // iterate through all nhash hashes
    for (size_t i = 0; i < blo->nhash; i++) {
		size_t mask = 0;
		size_t byte_idx = 0;
        // calculate the bit mask and byte_idx of each hash
		bloom_calc_pos(blo, probe, &mask, &byte_idx);
		if (blo->err != BLOOM_ERR_OK) {
			return;
		}

		// Set the probe bit without clearing existing bits.
		blo->backer[byte_idx] |= (uint8_t)mask;
		probe += (i + 1U) * step;
	}

	blo->len++;
	blo->err = BLOOM_ERR_OK;
}

/**
 * @brief Check the same probes as bloom_set without changing the bitset or len.
 * @param[in] blo Initialized filter.
 * @param[in] data Key bytes.
 * @param[in] data_s Key size in bytes, possibly zero.
 * @return False if any probe bit is clear. True means the key may be present.
 */
static inline bool bloom_get(bloom_t *const blo, void *const data, const size_t data_s){
    if(!blo){
        return false;
    }
    if(!blo->backer){
        blo->err = BLOOM_ERR_ALLOC;
        return false;
    }
    if(blo->nhash==0 || blo->nbit==0 || (!data && data_s > 0)){
        blo->err = BLOOM_ERR_IVARG;
        return false;
    }
	const uint64_t h = fnv(data, data_s);
	uint64_t probe = h >> 32;
	const uint64_t step = (h & 0xFFFFFFFFULL) | 1ULL;
    // iterate through all nhash hashes
    for (size_t i = 0; i < blo->nhash; i++) {
		size_t mask = 0;
		size_t byte_idx = 0;
        // calculate the bit mask and byte_idx of each hash
		bloom_calc_pos(blo, probe, &mask, &byte_idx);
		if (blo->err != BLOOM_ERR_OK) {
			return false;
		}

        // check the bit is 1 or not
        // if not, then the data must not exist in blo->backer
		if((blo->backer[byte_idx] & (uint8_t)mask) == 0){
            return false;
        }
		probe += (i + 1U) * step;
	}

    return true;
}
