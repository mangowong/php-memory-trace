#ifndef MEMORY_TRAVERSER_H
#define MEMORY_TRAVERSER_H

#include "php_memory_trace.h"
#include "snapshot.h"

/* Traversal flags */
#define TRACE_INCLUDE_PROPERTIES    (1<<0)
#define TRACE_INCLUDE_PRIVATE       (1<<1)
#define TRACE_INCLUDE_PROTECTED     (1<<2)
#define TRACE_INCLUDE_STATIC        (1<<3)
#define TRACE_SKIP_INTERNAL_CLASSES (1<<4)
#define TRACE_SKIP_BUILTIN          (1<<5)

/* Traversal context */
struct _traversal_context {
    int depth;
    int max_depth;
    size_t total_size;
    uint32_t total_items;

    HashTable *visited;
    HashTable *result;

    memory_snapshot *snapshot;
    zend_bool skip_internal;
    zend_bool skip_builtin;

    uint32_t flags;
};

/* Function prototypes */

/* Context management */
void init_traversal_context(traversal_context *ctx, memory_snapshot *snapshot, int max_depth);
void free_traversal_context(traversal_context *ctx);

/* Item creation */
memory_item* create_memory_item(void);
memory_item* create_memory_item_from_zval(zval *zv, zend_string *name, traversal_context *ctx);
void free_memory_item(memory_item *item);

/* Traversal functions */
void traverse_symbol_table(HashTable *symbol_table, traversal_context *ctx);
memory_item* traverse_object(zend_object *obj, traversal_context *ctx);
void traverse_array(HashTable *ht, memory_item *item, traversal_context *ctx);
void traverse_resource(zend_resource *res, traversal_context *ctx);
void traverse_string(zend_string *str, memory_item *item);

/* Size calculation */
size_t calculate_zval_size(zval *zv);
size_t calculate_object_size(zend_object *obj);
size_t calculate_array_size(HashTable *ht);
size_t calculate_resource_size(zend_resource *res);

/* Cycle detection */
void mark_visited(traversal_context *ctx, void *ptr);
zend_bool is_visited(traversal_context *ctx, void *ptr);

#endif /* MEMORY_TRAVERSER_H */
