/**
 * @file linkedlist.h
 * @author yzchen
 * @brief Linked-list exercise.
 *
 * One of hip-hop's most classic and iconic
 * beats, the linked list is the foundation
 * of any data structures and algorithms class.
 *
 * There are many linked list examples online,
 * but it is rare to find one capable of taking
 * in generic data, so this is what you're going
 * to solve today. You have to remember - all data
 * is just bytes, and we can treat it as such.
 *
 */

#pragma once

#include <stddef.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>
#include <stdbool.h>

#define LL_NODE_NONE SIZE_MAX

typedef enum {
	LL_ERR_OK,
	LL_ERR_ALLOC,
	LL_ERR_IVARG,
	LL_ERR_NOSPC,
	LL_ERR_EMPTY,
	LL_ERR_ITRNL,
	LL_ERR_NOFND,
} linkedlist_err_e;

/**
 * `void *key`: Key of ll node
 * `void *data`: Data of ll node
 * `size_t next`: Index to the next ll node (no need to redirect the next
 * ll_node if linked list is reallocated)
 */
typedef struct ll_node_s{
    void *key;
    void *data;
    size_t key_s;
    size_t data_s;
    size_t next; 
}ll_node_t;

/**
 * @brief Linked list of key/value entries.
 * @req
 * - `linkedlist_err_e err`: Status of the last call, including `LL_ERR_OK`.
 * - `size_t n`: Capacity in entries.
 * - `size_t len`: Number of stored entries.
 * - `size_t head`: Head node index
 * - `size_t tail`: Tail node index
 * - `size_t *free_nodes`: Array of those free_nodes indices
 * - `ll_node_t *nodes`: Linked list nodes array
 */
typedef struct linkedlist_s{
    size_t n;
    size_t len;
    size_t free_nodes_cnt;
    size_t head;
    size_t tail;
    size_t *free_nodes;
    linkedlist_err_e err;
    ll_node_t *nodes;
}linkedlist_t;

/**
 * @brief Initialize an empty list in caller-provided storage.
 * @param[out] ll Uninitialized or destroyed list.
 * @param[in] n Positive initial capacity in entries.
 * @post err is LL_ERR_IVARG for zero capacity or LL_ERR_ALLOC on allocation failure.
 */
static inline void linkedlist_pinit(linkedlist_t *const ll, const size_t n){
    // NULL linked list
    if(!ll){
        return;
    }

    // at least, make sure ll->nodes and ll->free_nodes are initialized
    memset(ll, 0, sizeof(*ll));
    // zero capacity
    if(n==0 || n > SIZE_MAX/sizeof(ll_node_t)){
        ll->err = LL_ERR_IVARG;
        return;
    }
    ll->nodes = (ll_node_t*)calloc(n, sizeof(ll_node_t));
    ll->free_nodes = (size_t*)calloc(n, sizeof(size_t));
    if(!ll->nodes || !ll->free_nodes){
        ll->err = LL_ERR_ALLOC;
        return;
    }
    // init all the nodes' next
    for(size_t i=0; i<n; i++){
        ll->nodes[i].next = LL_NODE_NONE;
        ll->free_nodes[i] = i;
    }
    ll->err = LL_ERR_OK;
    ll->n = n;
    ll->head = LL_NODE_NONE;
    ll->tail = LL_NODE_NONE;
    ll->len = 0;
    ll->free_nodes_cnt = n;
    return;
}

/**
 * @brief Allocate and initialize an empty list.
 * @param[in] n Positive initial capacity in entries.
 * @return List with status from linkedlist_pinit, or NULL if the list object cannot be allocated.
 */
static inline linkedlist_t *linkedlist_init(const size_t n){
    linkedlist_t *ll = (linkedlist_t*)calloc(1, sizeof(linkedlist_t));
    if(!ll){
        return NULL;
    }
    linkedlist_pinit(ll, n);
    return ll;
}

/**
 * @brief Free list storage. Keys and values remain caller-owned.
 * @param[in,out] ll Initialized list or NULL.
 * @param[in] free_self Free the list object if true or reset it if false.
 */
static inline void linkedlist_destroy(linkedlist_t *const ll, const bool free_self){
    // NULL linked list, nothing to do
    if(!ll){
        return;
    }
    // reset the linked list
    ll->err = LL_ERR_OK;
    ll->n = 0;
    ll->len = 0;
    ll->free_nodes_cnt = 0;
    free(ll->nodes);
    free(ll->free_nodes);
    ll->nodes = NULL;
    ll->free_nodes = NULL;
    if(free_self){
        free(ll);
    }
    return;
}

/**
 * @brief: Compare two byte buffers inline without calling libc memcmp
 */
static inline bool ll_bytes_eq(const uint8_t *const a, const uint8_t *const b, const size_t n) {
    if (n == 0) {
        return true;
    }
    // Reject early on the first byte
    if (a[0] != b[0]) {
        return false;
    }
    for (size_t i = 1; i < n; i++) {
        if (a[i] != b[i]) {
            return false;
        }
    }
    return true;
}

/**
 * @brief Find the first entry matching both key size and bytes.
 * @param[in,out] ll Initialized list.
 * @param[in] key Search key.
 * @param[in] key_s Key size in bytes.
 * @return Matching value pointer, or NULL if absent.
 * @post err is LL_ERR_NOFND if the key is absent, including on an empty list.
 */
static inline void *linkedlist_search(linkedlist_t *const ll, const void *const key, const size_t key_s){
    if(!ll){
        return NULL;
    }
    size_t idx = ll->head;
    while(idx!=LL_NODE_NONE){
        ll_node_t *node = &ll->nodes[idx];
        if(node->key_s==key_s && ll_bytes_eq(node->key, key, key_s)){
            ll->err = LL_ERR_OK;
            return node->data;
        }
        idx = node->next;
    }
    ll->err = LL_ERR_NOFND;
    return NULL;
}

/**
 * @brief Remove the first match by key size and bytes. Decrement len without reducing capacity.
 * @param[in,out] ll Initialized list.
 * @param[in] key Search key.
 * @param[in] key_s Key size in bytes.
 * @post err is LL_ERR_EMPTY for an empty list or LL_ERR_NOFND for an absent key.
 * @post Removing the head, tail or last entry leaves the list ready for insertion.
 */
static inline void linkedlist_remove(linkedlist_t *const ll, const void *const key, const size_t key_s){
    if(!ll){
        return;
    }
    size_t idx = ll->head;
    size_t prev_idx = ll->head;
    if(idx==LL_NODE_NONE){
        ll->err = LL_ERR_EMPTY;
        return;
    }
    while(idx!=LL_NODE_NONE){
        ll_node_t *node = &ll->nodes[idx];
        ll_node_t *prev_node = &ll->nodes[prev_idx];
        if(node->key_s==key_s && memcmp(node->key, key, key_s)==0){
            // append current node to free_nodes list
            ll->free_nodes[ll->free_nodes_cnt++] = idx;
            // 3 conditions: removes head/tail/middle
            if(node==&ll->nodes[ll->head]){
                ll->head = node->next;
            }
            else if(node==&ll->nodes[ll->tail]){
                ll->tail = prev_idx;
                prev_node->next = LL_NODE_NONE;
            }
            else{
                prev_node->next = node->next;
            }
            ll->err = LL_ERR_OK;
            ll->len--;
            return;
        }
        prev_idx = idx;
        idx = node->next;
    }
    ll->err = LL_ERR_NOFND;
    return;
}

/**
 * @brief Double capacity while preserving length, order and the original key and value pointers.
 * @param[in,out] ll Initialized list.
 * @post err is LL_ERR_NOSPC on size overflow or LL_ERR_ALLOC on allocation failure.
 */
static inline void linkedlist_realloc(linkedlist_t *const ll){
    if(!ll){
        return;
    }
    if(ll->n==0 || ll->n > SIZE_MAX/sizeof(ll_node_t)/2){
        ll->err = LL_ERR_NOSPC;
        return;
    }
    size_t double_n = ll->n*2;
    ll_node_t *double_nodes = (ll_node_t*)realloc(ll->nodes, double_n*sizeof(ll_node_t));
    size_t *double_free_nodes = (size_t*)realloc(ll->free_nodes, double_n*sizeof(size_t));
    if(!double_nodes || !double_free_nodes){
        ll->err = LL_ERR_ALLOC;
        return;
    }
    ll->free_nodes = double_free_nodes;
    // update new unused free nodes to list
    for(size_t i=ll->n; i<double_n; i++){
        ll->free_nodes[ll->free_nodes_cnt++] = i;
    }
    ll->n = double_n;
    ll->nodes = double_nodes;
    ll->err = LL_ERR_OK;
    return;
}

/**
 * @brief Append an entry and increment len. Reuse freed slots or grow when full.
 * @param[in,out] ll Initialized list.
 * @param[in] key Caller-owned key.
 * @param[in] key_s Key size in bytes.
 * @param[in] data Caller-owned value.
 * @param[in] data_s Value size in bytes.
 * @pre Keep key and data valid while stored.
 * @post err records growth failure.
 */
static inline void linkedlist_insert(linkedlist_t *const ll, void *const key,
	const size_t key_s, void *const data, const size_t data_s){
    // if free_nodes_cnt==0, need to increase the size
    // then grab free node index from ll->free_nodes
    if(ll->free_nodes_cnt==0){
        linkedlist_realloc(ll);
        if(ll->err!=LL_ERR_OK)return;
    }
    size_t idx = ll->free_nodes[--ll->free_nodes_cnt];
    if(ll->len==0){
        ll->head = idx;
        ll->tail = idx;
    }
    else{
        ll->nodes[ll->tail].next = idx;
        ll->tail = idx;
    }
    ll->nodes[idx].key = key;
    ll->nodes[idx].key_s = key_s;
    ll->nodes[idx].data = data;
    ll->nodes[idx].data_s = data_s;
    ll->nodes[idx].next = LL_NODE_NONE;
    ll->len++;
    ll->err = LL_ERR_OK;
    return;
}
