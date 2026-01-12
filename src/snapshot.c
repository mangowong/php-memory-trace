#include "snapshot.h"
#include "traverser.h"
#include "analyzer.h"

/* Create a new memory snapshot */
memory_snapshot* create_snapshot(zend_string *name)
{
    memory_snapshot *snapshot = (memory_snapshot*)emalloc(sizeof(memory_snapshot));
    memset(snapshot, 0, sizeof(memory_snapshot));

    snapshot->id = 0;
    snapshot->timestamp = time(NULL);
    snapshot->total_memory = zend_memory_usage(0);
    snapshot->php_memory = zend_memory_usage(1);
    snapshot->system_memory = snapshot->total_memory - snapshot->php_memory;

    /* Initialize hash tables */
    zend_hash_init(&snapshot->symbol_table, 32, NULL, NULL, 0);
    zend_hash_init(&snapshot->objects, 32, NULL, NULL, 0);
    zend_hash_init(&snapshot->arrays, 32, NULL, NULL, 0);
    zend_hash_init(&snapshot->resources, 16, NULL, NULL, 0);
    zend_hash_init(&snapshot->strings, 32, NULL, NULL, 0);
    zend_hash_init(&snapshot->call_stack, 16, NULL, NULL, 0);

    if (name) {
        snapshot->name = zend_string_copy(name);
    } else {
        snapshot->name = NULL;
    }

    snapshot->backtrace = NULL;
    snapshot->is_valid = 1;

    TRACE_DEBUG("Created snapshot at %p", snapshot);

    return snapshot;
}

/* Free a memory snapshot */
void free_snapshot(memory_snapshot *snapshot)
{
    if (!snapshot) {
        return;
    }

    TRACE_DEBUG("Freeing snapshot %u", snapshot->id);

    /* Free hash tables */
    zend_hash_destroy(&snapshot->symbol_table);
    zend_hash_destroy(&snapshot->objects);
    zend_hash_destroy(&snapshot->arrays);
    zend_hash_destroy(&snapshot->resources);
    zend_hash_destroy(&snapshot->strings);
    zend_hash_destroy(&snapshot->call_stack);

    /* Free strings */
    if (snapshot->name) {
        zend_string_release(snapshot->name);
    }

    if (snapshot->backtrace) {
        zend_string_release(snapshot->backtrace);
    }

    efree(snapshot);
}

/* Store snapshot in global storage */
uint32_t store_snapshot(memory_snapshot *snapshot)
{
    if (!snapshot) {
        return 0;
    }

    /* Assign ID */
    snapshot->id = MEMORY_TRACE_G(next_snapshot_id)++;

    /* Store in global hash table */
    zend_hash_index_update_ptr(MEMORY_TRACE_G(snapshots),
                               snapshot->id,
                               snapshot);

    TRACE_DEBUG("Stored snapshot with ID %u", snapshot->id);

    return snapshot->id;
}

/* Get snapshot by ID */
memory_snapshot* get_snapshot(uint32_t id)
{
    return (memory_snapshot*)zend_hash_index_find_ptr(MEMORY_TRACE_G(snapshots), id);
}

/* Clear a specific snapshot */
void clear_snapshot(uint32_t id)
{
    memory_snapshot *snapshot = get_snapshot(id);
    if (snapshot) {
        zend_hash_index_del(MEMORY_TRACE_G(snapshots), id);
        free_snapshot(snapshot);
        TRACE_DEBUG("Cleared snapshot %u", id);
    }
}

/* Clear all snapshots */
void clear_all_snapshots(void)
{
    memory_snapshot *snapshot;
    zend_ulong index;

    ZEND_HASH_FOREACH_NUM_KEY_PTR(MEMORY_TRACE_G(snapshots), index, snapshot) {
        free_snapshot(snapshot);
    } ZEND_HASH_FOREACH_END();

    zend_hash_clean(MEMORY_TRACE_G(snapshots));

    TRACE_DEBUG("Cleared all snapshots");
}

/* Capture symbol table */
zend_bool snapshot_capture_symbols(memory_snapshot *snapshot, int max_depth)
{
    if (!snapshot || !snapshot->is_valid) {
        return 0;
    }

    TRACE_DEBUG("Capturing symbol table for snapshot %u", snapshot->id);

    traversal_context ctx;
    init_traversal_context(&ctx, snapshot, max_depth);

    /* Get global symbol table */
    HashTable *symbol_table = zend_rebuild_symbol_table();
    if (!symbol_table) {
        free_traversal_context(&ctx);
        return 0;
    }

    /* Traverse each symbol */
    zval *zv;
    zend_string *key;

    ZEND_HASH_FOREACH_STR_KEY_VAL(symbol_table, key, zv) {
        if (key) {
            memory_item *item = create_memory_item_from_zval(zv, key, &ctx);
            if (item) {
                zend_hash_add_new_ptr(&snapshot->symbol_table, key, item);
            }
        }
    } ZEND_HASH_FOREACH_END();

    snapshot->total_memory += ctx.total_size;

    free_traversal_context(&ctx);

    return 1;
}

/* Capture all objects */
zend_bool snapshot_capture_objects(memory_snapshot *snapshot, int max_depth)
{
    if (!snapshot || !snapshot->is_valid) {
        return 0;
    }

    TRACE_DEBUG("Capturing objects for snapshot %u", snapshot->id);

    traversal_context ctx;
    init_traversal_context(&ctx, snapshot, max_depth);

    /* Traverse object store */
    uint32_t count = zend_objects_store_get_count();
    TRACE_DEBUG("Object store count: %u", count);

    for (uint32_t i = 1; i <= count; i++) {
        zend_object *obj = zend_objects_store_get_object(i);

        if (!obj) {
            continue;
        }

        /* Skip internal classes if needed */
        if (obj->ce->type == ZEND_INTERNAL_CLASS) {
            continue;
        }

        memory_item *item = traverse_object(obj, &ctx);
        if (item) {
            /* Use zend_hash_index_add_ptr for PHP 7.3 compatibility */
            zend_hash_index_add_ptr(&snapshot->objects, i, item);
        }
    }

    snapshot->total_memory += ctx.total_size;

    free_traversal_context(&ctx);

    return 1;
}

/* Capture all resources */
zend_bool snapshot_capture_resources(memory_snapshot *snapshot)
{
    if (!snapshot || !snapshot->is_valid) {
        return 0;
    }

    TRACE_DEBUG("Capturing resources for snapshot %u", snapshot->id);

    /* Get list of all resources */
    // Implementation depends on Zend API version
    // This is a placeholder for resource tracking

    return 1;
}

/* Capture all arrays */
zend_bool snapshot_capture_arrays(memory_snapshot *snapshot, int max_depth)
{
    if (!snapshot || !snapshot->is_valid) {
        return 0;
    }

    TRACE_DEBUG("Capturing arrays for snapshot %u", snapshot->id);

    traversal_context ctx;
    init_traversal_context(&ctx, snapshot, max_depth);

    /* Arrays are typically captured as part of symbol table and objects */
    /* This function can be used for standalone array tracking if needed */

    free_traversal_context(&ctx);

    return 1;
}

/* Convert snapshot to PHP array */
void snapshot_to_array(memory_snapshot *snapshot, zval *return_value)
{
    if (!snapshot) {
        RETURN_FALSE;
    }

    array_init(return_value);

    /* Basic information */
    add_assoc_long(return_value, "id", snapshot->id);

    if (snapshot->name) {
        add_assoc_str(return_value, "name", snapshot->name);
    } else {
        add_assoc_null(return_value, "name");
    }

    add_assoc_long(return_value, "timestamp", snapshot->timestamp);
    add_assoc_long(return_value, "total_memory", snapshot->total_memory);
    add_assoc_long(return_value, "php_memory", snapshot->php_memory);
    add_assoc_long(return_value, "system_memory", snapshot->system_memory);

    /* Statistics */
    zval stats;
    array_init(&stats);

    /* Objects statistics */
    zval obj_stats;
    array_init(&obj_stats);
    add_assoc_long(&obj_stats, "count", zend_hash_num_elements(&snapshot->objects));
    add_assoc_zval(&stats, "objects", &obj_stats);

    /* Arrays statistics */
    zval arr_stats;
    array_init(&arr_stats);
    add_assoc_long(&arr_stats, "count", zend_hash_num_elements(&snapshot->arrays));
    add_assoc_zval(&stats, "arrays", &arr_stats);

    /* Resources statistics */
    zval res_stats;
    array_init(&res_stats);
    add_assoc_long(&res_stats, "count", zend_hash_num_elements(&snapshot->resources));
    add_assoc_zval(&stats, "resources", &res_stats);

    add_assoc_zval(return_value, "statistics", &stats);
}
