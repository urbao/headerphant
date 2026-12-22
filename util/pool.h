/**
 * @file pool.h
 * @author yzchen
 * @brief Fixed-size pool allocator exercise.
 *
 * If you've tackled arenas, this one should
 * come naturally to you also. With an arena
 * we handed out variable sized chunks. Well,
 * a memory pool is conceptually similar, except
 * we hand out fixed-size chunks. We can also free
 * chunks and re-use them later!
 *
 * You can't do this in an arena because there is
 * no bookkeeping; no way to know the individual
 * object allocation size, and the pointer just
 * increments. But with memory pools we add an
 * extra bit of bookkeeping called a 'free list'
 * to keep track of the chunks which have been
 * freed. Because everything is fixed-size,
 * this is rather easy and avoids
 * memory fragmentation.
 *
 */

#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdlib.h>
#include <stdint.h>

typedef enum {
	POOL_ERR_OK,
	POOL_ERR_ALLOC,
	POOL_ERR_IVARG,
	POOL_ERR_INTERNAL,
	POOL_ERR_NOTFOUND,
} pool_err_e;

/**
 * @brief Fixed number of slots that can be returned and reused individually.
 * @req
 * - `pool_err_e err`: Status of the last call, including `POOL_ERR_OK`.
 */
typedef struct pool_s{
    pool_err_e err;
    size_t n;
    size_t chunk;
    size_t fl_count; // count of free chunks in free list fl
    unsigned char **fl; // list of free chunks starting pointer
    unsigned char *backer;
}pool_t;

/**
 * @brief Initialize a pool in caller-provided storage.
 * @param[out] pool Uninitialized or destroyed pool.
 * @param[in] n Positive number of slots.
 * @param[in] chunk Positive slot size in bytes.
 * @post Reject zero sizes or overflow of n slots or n slot pointers with POOL_ERR_IVARG.
 * @post On allocation failure, release partial storage and set err to POOL_ERR_ALLOC.
 */
static inline void pool_pinit(pool_t *const pool, const size_t n, const size_t chunk){
    // reject null pool object passed
    if(!pool){
        return;
    }
    // reject zero n or chunk size
    if(n==0 || chunk==0){
        pool->err = POOL_ERR_IVARG;
        return;
    }
    // prevent overflow of n slots or n slot pointers
    if(n > (SIZE_MAX/chunk) || n > (SIZE_MAX/sizeof(*pool->fl))){
        pool->err = POOL_ERR_IVARG;
        return;
    }
    pool->n = n;
    pool->chunk = chunk;
    pool->fl_count = 0;
    pool->backer = (unsigned char*)malloc(pool->n*pool->chunk);
    pool->fl = (unsigned char**)malloc(pool->n*sizeof(*pool->fl));
    // allocation check
    if(!pool->backer || !pool->fl){
        free(pool->backer);
        free(pool->fl);
        pool->backer = NULL;
        pool->fl = NULL;
        pool->n = 0;
        pool->chunk = 0;
        pool->err = POOL_ERR_ALLOC;
        return;
    }
    // compute and store starting pointers of chunks to fl
    for(size_t i=0; i<pool->n; i++){
        pool->fl[i] = pool->backer+(i*pool->chunk);    
        pool->fl_count++;
    }
    pool->err = POOL_ERR_OK;
    return;
}

/**
 * @brief Allocate and initialize a pool with all slots available.
 * @param[in] n Positive number of slots.
 * @param[in] chunk Positive slot size in bytes.
 * @return Pool with status from pool_pinit, or NULL if the object cannot be allocated.
 */
static inline pool_t *pool_init(const size_t n, const size_t chunk){
    // use calloc instead of malloc to make sure vars are initialized, 
    // preventing the later free(pool->fl) and free(pool->backer) invalid
    pool_t *pool = (pool_t*)calloc(1, sizeof(pool_t));
    if(!pool){
        return NULL;
    }
    pool_pinit(pool, n, chunk);
    return pool;
}

/**
 * @brief Release all pool storage, including slots still in use.
 * @param[in,out] pool Initialized pool or NULL.
 * @param[in] free_self Free the pool object if true or reset it if false.
 */
static inline void pool_destroy(pool_t *const pool, const bool free_self){
    // no need to release the NULL pool
    if(!pool){
        return;
    }
    // release the fl itself
    // no need to release fl[i] (because it's directly assigned without malloc)
    // release the backer
    free(pool->fl);
    free(pool->backer);
    pool->fl = NULL;
    pool->backer = NULL;

    // release the pool itself if free_self is true
    // otherwise, reset the vars in pool object
    if(free_self){
        free(pool);
    }
    else{
        pool->n = 0;
        pool->chunk = 0;
        pool->fl_count = 0;
        pool->err = POOL_ERR_OK;
    }
    return;
}

/**
 * @brief Reserve one distinct writable slot without moving other slots.
 * @param[in,out] pool Initialized pool.
 * @return A slot of chunk bytes, or NULL with POOL_ERR_INTERNAL if exhausted.
 * @post For chunk equal to sizeof(T), each slot must meet the alignment of T
 * for types up to and including max_align_t.
 */
static inline void *pool_alloc(pool_t *const pool){
    void *ret = NULL;
    if(!pool){
        return ret;
    }
    else if(pool->fl_count==0){
        pool->err = POOL_ERR_INTERNAL;
        return ret;
    }
    else{
        ret = (void*)(pool->fl[pool->fl_count-1]);
        pool->fl_count--;
        pool->err = POOL_ERR_OK;
        return ret;
    }
}

/**
 * @brief Validate a slot in constant time and release it without disturbing other live slots.
 * @param[in,out] pool Initialized pool.
 * @param[in] obj Start of a live slot returned by pool_alloc.
 * @post Foreign and interior pointers set POOL_ERR_NOTFOUND without making a slot available.
 */
static inline void pool_free(pool_t *const pool, void *const obj){
    if(!pool || !obj){
        return;
    }
    if(pool->fl_count==pool->n || !pool->backer){
        // all chunks are free rn, impossible to have another valid obj to free
        // pool->backer is None, impossible to free
        pool->err = POOL_ERR_NOTFOUND;
        return;
    }

    const uintptr_t start = (uintptr_t)(pool->backer);
    const uintptr_t end = (uintptr_t)(pool->backer+(pool->n*pool->chunk));
    const uintptr_t addr = (uintptr_t)(obj);
    if(addr < start || addr >= end){
        // foreign pointer: pointer is not within [start, end]
        // convert to uintptr_t before comparing the address
        pool->err = POOL_ERR_NOTFOUND;
        return;
    }
    else if((addr-start)%pool->chunk!=0){
        // misaligned interior pointer: (obj-backer)%chunk is not 0
        // meaning the obj is not the valid chunk starting pointer
        pool->err = POOL_ERR_NOTFOUND;
        return;
    }
    else{
        // free the chunk and append it to fl
        pool->fl[pool->fl_count++] = obj;
        pool->err = POOL_ERR_OK;
        return;
    }
}
