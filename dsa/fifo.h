/**
 * @file fifo.h
 * @author yzchen
 * @brief FIFO exercise.
 *
 * FIFO stands for First In, First Out
 * which is exactly how this 'queue-esque'
 * data structure behaves. There are 2
 * main operations, push and pop. To push
 * means to put something on the queue, to
 * pop means to remove it.
 *
 * It follows then that the order in which
 * elements are pushed, is the order in which
 * they are popped :)
 *
 * As a hint, consider using a circular array
 * technique with this where your marker(s) can
 * wrap around with modulo.
 *
 */

#pragma once

#include <stddef.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

typedef enum {
	FIFO_ERR_OK,
	FIFO_ERR_ALLOC,
	FIFO_ERR_IVARG,
	FIFO_ERR_EMPTY
} fifo_err_e;

/**
 * @brief Queue of fixed-size elements.
 * @req
 * - `fifo_err_e err`: Status of the last call, including `FIFO_ERR_OK`.
 * - `size_t n`: Capacity in elements.
 * - `size_t len`: Number of unread elements.
 * - `size_t elem_s`: Size of each element
 * - `size_t head`: Pointer of next popped element
 * - `size_t tail`: Pointer of next pushed element
 * - `unsigned char *buffer`: Buffer to store elements
 */
typedef struct fifo_s{
    fifo_err_e err;
    size_t n;
    size_t len;
    size_t elem_s;
    size_t head;
    size_t tail;
    unsigned char *restrict buffer;
}fifo_t;

/**
 * @brief Initialize an empty queue in caller-provided storage.
 * @param[out] fifo Uninitialized or destroyed queue.
 * @param[in] elem_s Positive element size in bytes.
 * @param[in] n Positive initial capacity.
 * @post err is FIFO_ERR_IVARG for zero sizes or size overflow.
 * @post err is FIFO_ERR_ALLOC on allocation failure.
 */
static inline void fifo_pinit(fifo_t *restrict const fifo, const size_t elem_s, const size_t n){
    if(!fifo){
        return;
    }
    if(n==0 || elem_s==0 || n > (SIZE_MAX)/elem_s){
        fifo->buffer = NULL; // preventing later trying to free garbage pointer
        fifo->n = 0;
        fifo->len = 0;
        fifo->elem_s = 0;
        fifo->head = 0;
        fifo->tail = 0;
        fifo->err = FIFO_ERR_IVARG;
        return;
    }

    fifo->n = n;
    fifo->elem_s = elem_s;
    fifo->len = 0;
    fifo->head = 0;
    fifo->tail = 0;
    fifo->buffer = (unsigned char*)malloc(fifo->n*fifo->elem_s);
    if(!fifo->buffer){
        fifo->buffer = NULL;
        fifo->err = FIFO_ERR_ALLOC;
        fifo->n = 0;
        fifo->elem_s = 0;
        return;
    }
    fifo->err = FIFO_ERR_OK;
    return;
}

/**
 * @brief Allocate and initialize an empty queue.
 * @param[in] elem_s Positive element size in bytes.
 * @param[in] n Positive initial capacity.
 * @return Queue with status from fifo_pinit, or NULL if the queue object cannot be allocated.
 */
static inline fifo_t *fifo_init(const size_t elem_s, const size_t n){
    fifo_t *fifo = (fifo_t*)malloc(sizeof(fifo_t));
    if(!fifo){
        return NULL;
    }
    fifo_pinit(fifo, elem_s, n);
    if(fifo->err!=FIFO_ERR_OK){
        free(fifo);
        return NULL;
    }
    return fifo;
}

/**
 * @brief Free queue storage. Stored pointers remain caller-owned.
 * @param[in,out] fifo Initialized queue or NULL.
 * @param[in] free_self Free the queue object if true or reset it if false.
 */
static inline void fifo_destroy(fifo_t *restrict const fifo, const bool free_self){
    if(!fifo){
        return;
    }
    free(fifo->buffer);
    fifo->buffer = NULL;

    if(!free_self){
        // reset the vars
        fifo->len = 0;
        fifo->elem_s = 0;
        fifo->n = 0;
        fifo->head = 0;
        fifo->tail = 0;
        fifo->err = FIFO_ERR_OK;
    }
    else{
        free(fifo);
    }
    return;
}

/**
 * @brief Internal cold helper to double buffer capacity without escaping fifo_t*.
 * @return Reallocated buffer on success, or NULL on overflow/allocation failure.
 */
static __attribute__((unused, noinline, cold)) unsigned char *fifo_grow_(
    unsigned char *const old_buf,
    const size_t old_n,
    const size_t elem_s,
    const size_t len,
    size_t *restrict const head_io,
    size_t *restrict const tail_io){
    if(elem_s == 0 || old_n == 0 || old_n > SIZE_MAX / elem_s / 2){
        return NULL;
    }
    const size_t double_n = old_n * 2;
    unsigned char *new_buf = (unsigned char*)realloc(old_buf, double_n * elem_s);
    if(!new_buf){
        return NULL;
    }

    const size_t head = *head_io;
    if(len == 0){
        *head_io = 0;
        *tail_io = 0;
    }
    else if(len <= old_n - head){
        // Elements are already contiguous in [head, head + len).
        // If head + len == old_n, tail wrapped to 0 under old_n and must now be old_n.
        *tail_io = head + len;
    }
    else{
        // Wrapped around: [head, old_n) followed by [0, second_cnt).
        // Move only the smaller segment to preserve FIFO order with minimal copying.
        const size_t first_cnt = old_n - head;
        const size_t second_cnt = len - first_cnt;
        if(second_cnt <= first_cnt){
            __builtin_memcpy(new_buf + old_n * elem_s, new_buf, second_cnt * elem_s);
            *tail_io = old_n + second_cnt;
        }
        else{
            __builtin_memcpy(new_buf + (head + old_n) * elem_s,
                             new_buf + head * elem_s,
                             first_cnt * elem_s);
            *head_io = head + old_n;
        }
    }
    return new_buf;
}

/**
 * @brief Double capacity while preserving len and FIFO order across wraparound.
 * @param[in,out] fifo Initialized queue.
 * @post On size overflow or allocation failure, set FIFO_ERR_ALLOC and keep the original queue usable.
 */
static inline void fifo_realloc(fifo_t *restrict const fifo){
    if(__builtin_expect(!fifo || !fifo->buffer, 0)){
        if(fifo){
            fifo->err = FIFO_ERR_ALLOC;
        }
        return;
    }
    size_t head = fifo->head;
    size_t tail = fifo->tail;
    unsigned char *new_buf = fifo_grow_(fifo->buffer, fifo->n, fifo->elem_s, fifo->len, &head, &tail);
    if(__builtin_expect(!new_buf, 0)){
        fifo->err = FIFO_ERR_ALLOC;
        return;
    }
    fifo->n *= 2;
    fifo->buffer = new_buf;
    fifo->head = head;
    fifo->tail = tail;
    fifo->err = FIFO_ERR_OK;
    return;
}

/**
 * @brief Append a copy and increment len. Reuse freed slots or grow when full.
 * @param[in,out] fifo Initialized queue.
 * @param[in] elem Source of elem_s bytes.
 * @pre If the queue is full, elem must point outside its storage.
 * @post If growth fails, set FIFO_ERR_ALLOC and preserve the unread elements and len.
 *
 * HINT: in a FIFO queue, the head can lead the tail, or the tail can lead the head
 * due to the wrap-around behaviour. You gotta consider both of these when
 * reallocating :)
 */
static inline __attribute__((always_inline)) void fifo_push(fifo_t *restrict const fifo, const void *restrict const elem){
    if(__builtin_expect(!fifo, 0)){
        return;
    }
    if(__builtin_expect(!fifo->buffer, 0)){
        fifo->err = FIFO_ERR_IVARG;
        return;
    }
    size_t len = fifo->len;
    size_t n = fifo->n;
    if(__builtin_expect(len == n, 0)){
        // queue is full, need to reallocate the queue with double size
        fifo_realloc(fifo);
        if(__builtin_expect(fifo->err!=FIFO_ERR_OK, 0)){
            return;
        }
        n = fifo->n;
    }
    // Copy elem_s bytes to the tail slot via __builtin_memcpy instead of casting void*
    // to a typed pointer (strict-aliasing safe).
    unsigned char *restrict const buf = fifo->buffer;
    const size_t tail = fifo->tail;
    const size_t elem_s = fifo->elem_s;
    if(__builtin_constant_p(elem_s)){
        __builtin_memcpy(buf + tail * elem_s, elem, elem_s);
    }
    else if(__builtin_expect(elem_s == 8, 1)){
        __builtin_memcpy(buf + tail * 8, elem, 8);
    }
    else{
        switch(elem_s){
            case 4: __builtin_memcpy(buf + tail * 4, elem, 4); break;
            case 2: __builtin_memcpy(buf + tail * 2, elem, 2); break;
            case 1: __builtin_memcpy(buf + tail, elem, 1); break;
            default: __builtin_memcpy(buf + tail * elem_s, elem, elem_s); break;
        }
    }
    size_t next = tail + 1;
    if(next == n){
        next = 0;
    }
    fifo->tail = next;
    fifo->len = len + 1;
    fifo->err = FIFO_ERR_OK;
    return;
}

/**
 * @brief Copy out the oldest element and decrement len.
 * @param[in,out] fifo Initialized queue.
 * @param[out] container Destination for elem_s bytes.
 * @post If empty, set err to FIFO_ERR_EMPTY and leave the destination untouched.
 * @post Popping the last element retains capacity for subsequent pushes.
 */
static inline __attribute__((always_inline)) void fifo_pop(fifo_t *restrict const fifo, void *restrict const container){
    if(__builtin_expect(!fifo, 0)){
        return;
    }
    if(__builtin_expect(!fifo->buffer, 0)){
        fifo->err = FIFO_ERR_IVARG;
        return;
    }
    const size_t len = fifo->len;
    if(__builtin_expect(len == 0, 0)){
        fifo->err = FIFO_ERR_EMPTY;
        return;
    }
    const unsigned char *restrict const buf = fifo->buffer;
    const size_t head = fifo->head;
    const size_t elem_s = fifo->elem_s;
    if(__builtin_constant_p(elem_s)){
        __builtin_memcpy(container, buf + head * elem_s, elem_s);
    }
    else if(__builtin_expect(elem_s == 8, 1)){
        __builtin_memcpy(container, buf + head * 8, 8);
    }
    else{
        switch(elem_s){
            case 4: __builtin_memcpy(container, buf + head * 4, 4); break;
            case 2: __builtin_memcpy(container, buf + head * 2, 2); break;
            case 1: __builtin_memcpy(container, buf + head, 1); break;
            default: __builtin_memcpy(container, buf + head * elem_s, elem_s); break;
        }
    }
    size_t next = head + 1;
    if(next == fifo->n){
        next = 0;
    }
    fifo->head = next;
    fifo->len = len - 1;
    fifo->err = FIFO_ERR_OK;
    return;
}
