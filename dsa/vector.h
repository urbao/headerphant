/**
 * @file vector.h
 * @author yzchen
 * @brief Vector exercise.
 *
 * Committing crimes with both direction
 * and magnitude :P Vector is nothing more
 * than a dynamic resizeable array.
 *
 * The trick is to keep track of the capacity,
 * and increase it when you run out. Other than that,
 * it's not crazy. You have to make copies of the data
 * so make sure to allocate enough space!
 *
 */

#pragma once

#include <stdlib.h>
#include <stddef.h>
#include <stdbool.h>
#include <string.h>
#include <stdint.h>

typedef enum {
	VECTOR_ERR_OK,
	VECTOR_ERR_ALLOC,
	VECTOR_ERR_IVARG,
	VECTOR_ERR_NOSPC,
	VECTOR_ERR_EMPTY,
} vector_err_e;

/**
 * @brief Resizable array of fixed-size elements.
 * @req
 * - `vector_err_e err`: Status of the last call, including `VECTOR_ERR_OK`.
 * - `size_t n`: Capacity in elements.
 * - `size_t len`: Number of stored elements.
 * - `size_t elem_s`: Element size in bytes.
 * - `size_t total_s`: Capacity in bytes (`n * elem_s`).
 */
typedef struct vector_s{
    vector_err_e err;
    size_t n;
    size_t len;
    size_t elem_s;
    size_t total_s;
    unsigned char *data;
}vector_t;

/**
 * @brief Replace one element without changing length or capacity.
 * @param[in,out] vec Initialized vector.
 * @param[in] i Zero-based index.
 * @param[in] elem Source of elem_s bytes.
 * @post If i >= len, set err to VECTOR_ERR_IVARG without replacing an element.
 */
static inline void vector_set(vector_t *const vec, const size_t i, const void *const elem){
    if(vec->data==NULL){
        vec->err = VECTOR_ERR_EMPTY;
        return;
    }
    if(i>=vec->len){
        vec->err = VECTOR_ERR_IVARG;
        return;
    }
    unsigned char *dst = (unsigned char*)vec->data+(i*vec->elem_s);
    const unsigned char *src = (const unsigned char*)elem;
    for(size_t j=0; j<vec->elem_s; j++){
        dst[j] = src[j];
    }
    vec->err = VECTOR_ERR_OK;
    // memcpy(dst, elem, vec->elem_s);
    return;
}

/**
 * @brief Borrow an element until resize or destruction.
 * @param[in,out] vec Initialized vector.
 * @param[in] i Zero-based index.
 * @return Pointer to elem_s bytes, or NULL if i >= len.
 * @post err is VECTOR_ERR_IVARG if i >= len.
 */
static inline void *vector_get(vector_t *const vec, const size_t i){
    if(vec->data==NULL){
        vec->err = VECTOR_ERR_EMPTY;
        return NULL;
    }
    if(i>=vec->len){
        vec->err = VECTOR_ERR_IVARG;
        return NULL;
    }
    void *dst = vec->data+(i*vec->elem_s);
    return dst;
}

/**
 * @brief Initialize an empty vector in caller-provided storage with total_s = n * elem_s.
 * @param[out] vec Uninitialized or destroyed vector.
 * @param[in] elem_s Positive element size in bytes.
 * @param[in] n Positive initial capacity, including non-powers of two.
 * @post err is VECTOR_ERR_IVARG for zero sizes, VECTOR_ERR_NOSPC for size overflow
 * or VECTOR_ERR_ALLOC on allocation failure.
 */
static inline void vector_pinit(vector_t *const vec, const size_t elem_s, const size_t n){
    if(!vec){
        return;
    }
    // Zero-initialize all fields (data = NULL, len = 0, etc.)
    *vec = (vector_t){0};
    if(n==0 || elem_s==0){
        vec->err = VECTOR_ERR_IVARG;
        return;
    }
    if(n > SIZE_MAX / elem_s){
        vec->err = VECTOR_ERR_NOSPC;
        return;
    }
    const size_t total_s = n*elem_s;
    unsigned char *data = malloc(total_s);
    if(!data){
        vec->err = VECTOR_ERR_ALLOC;
        return;
    }
    vec->data = data;
    vec->total_s = total_s;
    vec->n = n;
    vec->elem_s = elem_s;
    vec->len = 0;
    vec->err = VECTOR_ERR_OK;
    return;
}

/**
 * @brief Allocate and initialize an empty vector.
 * @param[in] elem_s Positive element size in bytes.
 * @param[in] n Positive initial capacity, including non-powers of two.
 * @return Vector with status from vector_pinit, or NULL if the vector object cannot be allocated.
 */
static inline vector_t *vector_init(const size_t elem_s, const size_t n){
    vector_t *vec = malloc(sizeof(*vec));
    if(!vec){
        return NULL;
    }
    vector_pinit(vec, elem_s, n);
    return vec;
}

/**
 * @brief Free vector storage. Element sources remain caller-owned.
 * @param[in,out] vec Initialized vector or NULL.
 * @param[in] free_self Free the vector object if true or reset it if false.
 */
static inline void vector_destroy(vector_t *const vec, const bool free_self){
    if(!vec){
        return;
    }
    // free internal storage before any reset
    free(vec->data);
    if(free_self){
        free(vec);
    }
    else{
        *vec = (vector_t){0};
    }
    return;
}

/**
 * @brief Helper function to double the size of vector
 */
static void vector_grow(vector_t *const vec){
    if(vec->total_s > SIZE_MAX >> 1){
        vec->err = VECTOR_ERR_NOSPC;
        return;
    }
    size_t new_total_s = vec->total_s << 1;
    unsigned char *new_data = realloc(vec->data, new_total_s);
    if(!new_data){
        vec->err = VECTOR_ERR_ALLOC;
        return;
    }
    vec->data = new_data;
    vec->n <<= 1;
    vec->total_s = new_total_s;
    vec->err = VECTOR_ERR_OK;
    return;
}

/**
 * @brief Append a copy and increment len. When full, double capacity up to the largest representable size.
 * @param[in,out] vec Initialized vector, possibly emptied by pops.
 * @param[in] elem Source of elem_s bytes.
 * @pre If the vector is full, elem must point outside its storage.
 * @post n >= len and total_s == n * elem_s on success.
 * @post If growth fails, preserve the elements and len. Set VECTOR_ERR_NOSPC if
 * another element would overflow the byte count or VECTOR_ERR_ALLOC if allocation fails.
 */
static inline void vector_push_back(vector_t *const vec, const void *const elem){
    if(!vec){
        return;
    }
    if(!elem){
        vec->err = VECTOR_ERR_IVARG;
        return;
    }
    if(vec->len==vec->n){
        vector_grow(vec);
        if(vec->err!=VECTOR_ERR_OK){
            return;
        }
    }
    memcpy(vec->data+vec->len*vec->elem_s, elem, vec->elem_s);
    vec->len++;
    vec->err = VECTOR_ERR_OK;
    return;
}

/**
 * @brief Helper function to halve the size of vector
 */
static __attribute__((cold, noinline)) void vector_halve(vector_t *const vec){
    size_t new_n = vec->n >> 1;
    size_t new_total_s = new_n * vec->elem_s;
    unsigned char *new_data = realloc(vec->data, new_total_s);
    if(!new_data){
        vec->err = VECTOR_ERR_ALLOC;
        return;
    }
    vec->data = new_data;
    vec->n = new_n;
    vec->total_s = new_total_s;
    vec->err = VECTOR_ERR_OK;
    return;
}

/**
 * @brief Remove the last element and decrement len.
 * @param[in,out] vec Initialized vector.
 * @post At or below one-quarter full, halve capacity once, keeping at least one slot.
 * @post total_s == n * elem_s on success. An emptied vector remains reusable.
 * @post err is VECTOR_ERR_EMPTY if empty or VECTOR_ERR_ALLOC if shrinking fails.
 * If shrinking fails, len still decreases by one.
 */
static inline void vector_pop_back(vector_t *const vec){
    if(!vec){
        return;
    }
    if(vec->len==0){
        vec->err = VECTOR_ERR_EMPTY;
        return;
    }
    vec->len--;
    vec->err = VECTOR_ERR_OK;
    /* 
    * vec->n > 1 represents if the capacity is already 1 or less, we don't do
    * the capacity halve operation. We need to keep at least one slot based on
    * the constraint 
    */
    if(vec->n > 1 && vec->len*vec->elem_s <= vec->total_s >> 2){
        vector_halve(vec);
    }
    return;
}
