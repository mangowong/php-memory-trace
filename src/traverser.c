#include "traverser.h"
#include "utils.h"

/* Initialize traversal context */
void init_traversal_context(traversal_context *ctx, memory_snapshot *snapshot, int max_depth)
{
    memset(ctx, 0, sizeof(traversal_context));

    ctx->depth = 0;
    ctx->max_depth = max_depth > 0 ? max_depth : MEMORY_TRACE_G(max_depth);
    ctx->total_size = 0;
    ctx->total_items = 0;

    /* Initialize visited table for cycle detection */
    zend_hash_init(&ctx->visited, 64, NULL, NULL, 0);

    ctx->result = NULL;
    ctx->snapshot = snapshot;
    ctx->skip_internal = 1;
    ctx->skip_builtin = 1;

    ctx->flags = TRACE_INCLUDE_PROPERTIES |
                 TRACE_INCLUDE_PRIVATE |
                 TRACE_INCLUDE_PROTECTED;

    TRACE_DEBUG("Initialized traversal context (max_depth=%d)", ctx->max_depth);
}

/* Free traversal context */
void free_traversal_context(traversal_context *ctx)
{
    if (ctx->visited.nTableSize) {
        zend_hash_destroy(&ctx->visited);
    }

    TRACE_DEBUG("Freed traversal context (traversed %u items, %zu bytes)",
               ctx->total_items, ctx->total_size);
}

/* Create memory item */
memory_item* create_memory_item(void)
{
    memory_item *item = (memory_item*)emalloc(sizeof(memory_item));
    memset(item, 0, sizeof(memory_item));

    item->type = IS_UNDEF;
    item->size = 0;
    item->refcount = 0;
    item->ptr = NULL;
    item->handle = 0;
    item->lineno = 0;

    item->children = NULL;
    item->parent = NULL;

    return item;
}

/* Create memory item from zval */
memory_item* create_memory_item_from_zval(zval *zv, zend_string *name, traversal_context *ctx)
{
    if (!zv || Z_TYPE_P(zv) == IS_UNDEF) {
        return NULL;
    }

    memory_item *item = create_memory_item();

    if (name) {
        item->name = zend_string_copy(name);
    }

    item->type = Z_TYPE_P(zv);
    item->ptr = Z_COUNTED_P(zv);

    /* Calculate size based on type */
    item->size = calculate_zval_size(zv);
    ctx->total_size += item->size;
    ctx->total_items++;

    /* Get reference count if applicable */
    if (Z_REFCOUNTED_P(zv)) {
        item->refcount = Z_REFCOUNT_P(zv);
    }

    /* Type-specific processing */
    switch (item->type) {
        case IS_STRING:
            if (name && ZSTR_VAL(name)) {
                /* String already captured in size calculation */
            }
            break;

        case IS_ARRAY:
            /* Mark as visited to prevent infinite recursion */
            mark_visited(ctx, Z_ARRVAL_P(zv));

            if (ctx->depth < ctx->max_depth) {
                ctx->depth++;
                traverse_array(Z_ARRVAL_P(zv), item, ctx);
                ctx->depth--;
            }
            break;

        case IS_OBJECT:
            /* Mark as visited */
            mark_visited(ctx, Z_OBJ_P(zv));

            if (ctx->depth < ctx->max_depth) {
                ctx->depth++;
                memory_item *obj_item = traverse_object(Z_OBJ_P(zv), ctx);
                if (obj_item) {
                    /* Merge object data into item */
                    item->children = obj_item->children;
                    item->class_name = obj_item->class_name;
                    item->handle = obj_item->handle;
                    obj_item->children = NULL; /* Prevent double free */
                    free_memory_item(obj_item);
                }
                ctx->depth--;
            }
            break;

        case IS_RESOURCE:
            item->handle = Z_RES_HANDLE_P(zv);
            if (ctx->flags & TRACE_INCLUDE_PROPERTIES) {
                /* Could add resource type info here */
            }
            break;

        case IS_REFERENCE:
            /* Dereference and process */
            if (ctx->depth < ctx->max_depth) {
                ctx->depth++;
                memory_item *ref_item = create_memory_item_from_zval(
                    Z_REFVAL_P(zv), name, ctx);
                if (ref_item) {
                    item->children = zend_new_array(1);
                    zend_hash_next_index_insert_ptr(item->children, ref_item);
                }
                ctx->depth--;
            }
            break;
    }

    return item;
}

/* Free memory item */
void free_memory_item(memory_item *item)
{
    if (!item) {
        return;
    }

    if (item->name) {
        zend_string_release(item->name);
    }

    if (item->class_name) {
        zend_string_release(item->class_name);
    }

    if (item->filename) {
        zend_string_release(item->filename);
    }

    if (item->children) {
        memory_item *child;
        ZEND_HASH_FOREACH_PTR(item->children, child) {
            free_memory_item(child);
        } ZEND_HASH_FOREACH_END();
        zend_hash_destroy(item->children);
        FREE_HASHTABLE(item->children);
    }

    efree(item);
}

/* Traverse object */
memory_item* traverse_object(zend_object *obj, traversal_context *ctx)
{
    if (!obj) {
        return NULL;
    }

    /* Check if already visited */
    if (is_visited(ctx, obj)) {
        return NULL;
    }
    mark_visited(ctx, obj);

    memory_item *item = create_memory_item();
    item->type = IS_OBJECT;
    item->ptr = obj;
    item->handle = obj->handle;
    item->class_name = obj->ce->name;
    zend_string_addref(item->class_name);

    /* Get reference count */
    item->refcount = GC_REFCOUNT(obj);

    /* Calculate size */
    item->size = calculate_object_size(obj);
    ctx->total_size += item->size;
    ctx->total_items++;

    /* Skip internal classes if flag is set */
    if (ctx->skip_internal && obj->ce->type == ZEND_INTERNAL_CLASS) {
        return item;
    }

    /* Traverse properties */
    if (ctx->depth < ctx->max_depth && obj->properties) {
        item->children = zend_new_array(zend_hash_num_elements(obj->properties));

        zval *prop_val;
        zend_string *prop_key;

        ZEND_HASH_FOREACH_STR_KEY_VAL(obj->properties, prop_key, prop_val) {
            /* Check visibility based on flags */
            if (prop_key) {
                memory_item *prop_item = create_memory_item_from_zval(
                    prop_val, prop_key, ctx);
                if (prop_item) {
                    zend_hash_add_new_ptr(item->children, prop_key, prop_item);
                }
            }
        } ZEND_HASH_FOREACH_END();
    }

    return item;
}

/* Traverse array */
void traverse_array(HashTable *ht, memory_item *item, traversal_context *ctx)
{
    if (!ht || is_visited(ctx, ht)) {
        return;
    }
    mark_visited(ctx, ht);

    item->children = zend_new_array(zend_hash_num_elements(ht));

    zval *array_val;
    zend_string *array_key;

    ZEND_HASH_FOREACH_STR_KEY_VAL(ht, array_key, array_val) {
        memory_item *child_item = create_memory_item_from_zval(
            array_val, array_key, ctx);

        if (child_item) {
            if (array_key) {
                zend_hash_add_new_ptr(item->children, array_key, child_item);
            } else {
                zend_hash_next_index_insert_ptr(item->children, child_item);
            }
            item->size += child_item->size;
        }
    } ZEND_HASH_FOREACH_END();
}

/* Calculate zval size */
size_t calculate_zval_size(zval *zv)
{
    if (!zv) {
        return 0;
    }

    size_t size = sizeof(zval);

    switch (Z_TYPE_P(zv)) {
        case IS_STRING:
            size += Z_STRLEN_P(zv) + 1;
            break;

        case IS_ARRAY:
            /* Basic array overhead, elements counted separately */
            size += sizeof(HashTable);
            break;

        case IS_OBJECT:
            /* Object overhead, properties counted separately */
            size += sizeof(zend_object);
            break;

        case IS_RESOURCE:
            size += sizeof(zend_resource);
            break;

        case IS_REFERENCE:
            size += sizeof(zend_reference);
            break;

        default:
            /* Scalar types */
            break;
    }

    return size;
}

/* Calculate object size */
size_t calculate_object_size(zend_object *obj)
{
    if (!obj) {
        return 0;
    }

    size_t size = sizeof(zend_object);

    /* Add properties table size */
    if (obj->properties) {
        size += sizeof(HashTable);
        size += obj->properties->nTableSize * sizeof(Bucket);
    }

    return size;
}

/* Calculate array size */
size_t calculate_array_size(HashTable *ht)
{
    if (!ht) {
        return 0;
    }

    size_t size = sizeof(HashTable);
    size += ht->nTableSize * sizeof(Bucket);

    return size;
}

/* Calculate resource size */
size_t calculate_resource_size(zend_resource *res)
{
    if (!res) {
        return 0;
    }

    return sizeof(zend_resource);
}

/* Mark as visited */
void mark_visited(traversal_context *ctx, void *ptr)
{
    if (!ptr) {
        return;
    }

    /* Use pointer address as key */
    char key[sizeof(void*)];
    memcpy(key, &ptr, sizeof(void*));
    zend_hash_str_add_ptr(&ctx->visited, key, sizeof(void*), ptr);
}

/* Check if visited */
zend_bool is_visited(traversal_context *ctx, void *ptr)
{
    if (!ptr) {
        return 0;
    }

    char key[sizeof(void*)];
    memcpy(key, &ptr, sizeof(void*));
    return zend_hash_str_exists_ptr(&ctx->visited, key, sizeof(void*)) != 0;
}
