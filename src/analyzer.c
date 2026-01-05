#include "analyzer.h"
#include "utils.h"

/* Compare two snapshots */
comparison_result* compare_snapshots(memory_snapshot *before, memory_snapshot *after)
{
    if (!before || !after) {
        return NULL;
    }

    comparison_result *result = (comparison_result*)emalloc(sizeof(comparison_result));
    memset(result, 0, sizeof(comparison_result));

    /* Calculate memory growth */
    result->total_growth = (after->total_memory > before->total_memory) ?
                          (after->total_memory - before->total_memory) : 0;

    result->objects_growth = (after->total_memory > before->total_memory) ?
                            (zend_hash_num_elements(&after->objects) -
                             zend_hash_num_elements(&before->objects)) : 0;

    result->arrays_growth = (after->total_memory > before->total_memory) ?
                           (zend_hash_num_elements(&after->arrays) -
                            zend_hash_num_elements(&before->arrays)) : 0;

    result->resources_growth = (after->total_memory > before->total_memory) ?
                              (zend_hash_num_elements(&after->resources) -
                               zend_hash_num_elements(&before->resources)) : 0;

    /* Initialize item hash tables */
    result->new_items = zend_new_array(16);
    result->deleted_items = zend_new_array(16);
    result->increased_items = zend_new_array(16);
    result->decreased_items = zend_new_array(16);

    /* Analyze growth by class */
    analyze_growth_by_class(before, after, result->new_items);
    analyze_growth_by_type(before, after, result->increased_items);

    return result;
}

/* Free comparison result */
void free_comparison_result(comparison_result *result)
{
    if (!result) {
        return;
    }

    if (result->new_items) {
        zend_hash_destroy(result->new_items);
        FREE_HASHTABLE(result->new_items);
    }

    if (result->deleted_items) {
        zend_hash_destroy(result->deleted_items);
        FREE_HASHTABLE(result->deleted_items);
    }

    if (result->increased_items) {
        zend_hash_destroy(result->increased_items);
        FREE_HASHTABLE(result->increased_items);
    }

    if (result->decreased_items) {
        zend_hash_destroy(result->decreased_items);
        FREE_HASHTABLE(result->decreased_items);
    }

    efree(result);
}

/* Analyze growth by class */
void analyze_growth_by_class(memory_snapshot *before, memory_snapshot *after, zval *result)
{
    if (!before || !after || !result) {
        return;
    }

    HashTable *before_classes = zend_new_array(8);
    HashTable *after_classes = zend_new_array(8);

    /* Count classes in before snapshot */
    zval *item;
    ZEND_HASH_FOREACH_PTR(&before->objects, item) {
        memory_item *mem_item = (memory_item*)Z_PTR_P(item);
        if (mem_item && mem_item->class_name) {
            const char *class_name = ZSTR_VAL(mem_item->class_name);
            zval *count = zend_hash_str_find(before_classes, class_name, strlen(class_name));
            if (count) {
                Z_LVAL_P(count)++;
            } else {
                zval new_count;
                ZVAL_LONG(&new_count, 1);
                /* Use zend_hash_str_add for PHP 7.3 compatibility */
                zend_hash_str_add(before_classes, class_name, strlen(class_name), &new_count);
            }
        }
    } ZEND_HASH_FOREACH_END();

    /* Count classes in after snapshot */
    ZEND_HASH_FOREACH_PTR(&after->objects, item) {
        memory_item *mem_item = (memory_item*)Z_PTR_P(item);
        if (mem_item && mem_item->class_name) {
            const char *class_name = ZSTR_VAL(mem_item->class_name);
            zval *count = zend_hash_str_find(after_classes, class_name, strlen(class_name));
            if (count) {
                Z_LVAL_P(count)++;
            } else {
                zval new_count;
                ZVAL_LONG(&new_count, 1);
                /* Use zend_hash_str_add for PHP 7.3 compatibility */
                zend_hash_str_add(after_classes, class_name, strlen(class_name), &new_count);
            }
        }
    } ZEND_HASH_FOREACH_END();

    /* Find new and increased classes */
    zend_string *class_name;
    zval *after_count;

    ZEND_HASH_FOREACH_STR_KEY_VAL(after_classes, class_name, after_count) {
        zend_long after_val = Z_LVAL_P(after_count);
        zend_long before_val = 0;

        zval *before_count = zend_hash_str_find(before_classes,
                                                ZSTR_VAL(class_name),
                                                ZSTR_LEN(class_name));
        if (before_count) {
            before_val = Z_LVAL_P(before_count);
        }

        if (before_val == 0) {
            /* New class */
            zval new_item;
            array_init(&new_item);
            add_assoc_str(&new_item, "type", "object");
            add_assoc_str(&new_item, "class", class_name);
            add_assoc_long(&new_item, "before", before_val);
            add_assoc_long(&new_item, "after", after_val);
            add_assoc_long(&new_item, "growth", after_val - before_val);
            add_next_index_zval(result, &new_item);
        } else if (after_val > before_val) {
            /* Increased */
            zval inc_item;
            array_init(&inc_item);
            add_assoc_str(&inc_item, "type", "object");
            add_assoc_str(&inc_item, "class", class_name);
            add_assoc_long(&inc_item, "before", before_val);
            add_assoc_long(&inc_item, "after", after_val);
            add_assoc_long(&inc_item, "growth", after_val - before_val);
            add_next_index_zval(result, &inc_item);
        }
    } ZEND_HASH_FOREACH_END();

    zend_hash_destroy(before_classes);
    FREE_HASHTABLE(before_classes);
    zend_hash_destroy(after_classes);
    FREE_HASHTABLE(after_classes);
}

/* Analyze growth by type */
void analyze_growth_by_type(memory_snapshot *before, memory_snapshot *after, zval *result)
{
    if (!before || !after || !result) {
        return;
    }

    /* Array growth */
    zend_long before_arrays = zend_hash_num_elements(&before->arrays);
    zend_long after_arrays = zend_hash_num_elements(&after->arrays);

    if (after_arrays > before_arrays) {
        zval item;
        array_init(&item);
        add_assoc_str(&item, "type", "array");
        add_assoc_long(&item, "before", before_arrays);
        add_assoc_long(&item, "after", after_arrays);
        add_assoc_long(&item, "growth", after_arrays - before_arrays);
        add_next_index_zval(result, &item);
    }

    /* Resource growth */
    zend_long before_res = zend_hash_num_elements(&before->resources);
    zend_long after_res = zend_hash_num_elements(&after->resources);

    if (after_res > before_res) {
        zval item;
        array_init(&item);
        add_assoc_str(&item, "type", "resource");
        add_assoc_long(&item, "before", before_res);
        add_assoc_long(&item, "after", after_res);
        add_assoc_long(&item, "growth", after_res - before_res);
        add_next_index_zval(result, &item);
    }
}

/* Detect memory leaks */
HashTable* detect_leaks(memory_snapshot *before, memory_snapshot *after)
{
    if (!before || !after) {
        return NULL;
    }

    HashTable *leaks = zend_new_array(16);

    /* Analyze refcount anomalies */
    analyze_refcount_anomalies(before, after, leaks);

    /* Find unreachable objects */
    HashTable *unreachable = find_unreachable_objects(after);
    if (unreachable) {
        void *ptr;
        ZEND_HASH_FOREACH_PTR(unreachable, ptr) {
            memory_item *item = (memory_item*)ptr;

            zval leak;
            array_init(&leak);
            add_assoc_str(&leak, "type", "object");
            if (item->class_name) {
                add_assoc_str(&leak, "class", item->class_name);
            }
            add_assoc_long(&leak, "count", 1);
            add_assoc_long(&leak, "total_size", item->size);
            add_assoc_long(&leak, "refcount", item->refcount);

            add_next_index_zval(leaks, &leak);
        } ZEND_HASH_FOREACH_END();

        zend_hash_destroy(unreachable);
        FREE_HASHTABLE(unreachable);
    }

    return leaks;
}

/* Analyze refcount anomalies */
HashTable* analyze_refcount_anomalies(memory_snapshot *before, memory_snapshot *after, HashTable *leaks)
{
    if (!before || !after || !leaks) {
        return NULL;
    }

    HashTable *before_refs = zend_new_array(32);
    HashTable *after_refs = zend_new_array(32);

    /* Build refcount map for before */
    zval *item;
    ZEND_HASH_FOREACH_PTR(&before->objects, item) {
        memory_item *mem_item = (memory_item*)Z_PTR_P(item);
        if (mem_item && mem_item->class_name) {
            char key[256];
            snprintf(key, sizeof(key), "%s:%p",
                    ZSTR_VAL(mem_item->class_name), mem_item->ptr);

            zval val;
            ZVAL_LONG(&val, mem_item->refcount);
            /* Use zend_hash_str_add for PHP 7.3 compatibility */
            zend_hash_str_add(before_refs, key, strlen(key), &val);
        }
    } ZEND_HASH_FOREACH_END();

    /* Build refcount map for after and compare */
    ZEND_HASH_FOREACH_PTR(&after->objects, item) {
        memory_item *mem_item = (memory_item*)Z_PTR_P(item);
        if (mem_item && mem_item->class_name) {
            char key[256];
            snprintf(key, sizeof(key), "%s:%p",
                    ZSTR_VAL(mem_item->class_name), mem_item->ptr);

            zval val;
            ZVAL_LONG(&val, mem_item->refcount);

            zval *before_refcount = zend_hash_str_find(before_refs, key, strlen(key));

            if (!before_refcount) {
                /* New object - check if refcount is suspicious */
                if (mem_item->refcount == 1) {
                    /* Possibly leaked - only refcount is itself */
                    zval leak;
                    array_init(&leak);
                    add_assoc_str(&leak, "type", "object");
                    add_assoc_str(&leak, "class", mem_item->class_name);
                    add_assoc_long(&leak, "count", 1);
                    add_assoc_long(&leak, "total_size", mem_item->size);
                    add_assoc_long(&leak, "refcount", mem_item->refcount);
                    add_assoc_str(&leak, "reason", "new_object_with_single_ref");

                    add_next_index_zval(leaks, &leak);
                }
            } else if (mem_item->refcount > Z_LVAL_P(before_refcount)) {
                /* Refcount increased - suspicious */
                zval leak;
                array_init(&leak);
                add_assoc_str(&leak, "type", "object");
                add_assoc_str(&leak, "class", mem_item->class_name);
                add_assoc_long(&leak, "count", 1);
                add_assoc_long(&leak, "total_size", mem_item->size);
                add_assoc_long(&leak, "refcount", mem_item->refcount);
                add_assoc_str(&leak, "reason", "refcount_increased");

                add_next_index_zval(leaks, &leak);
            }
        }
    } ZEND_HASH_FOREACH_END();

    zend_hash_destroy(before_refs);
    FREE_HASHTABLE(before_refs);
    zend_hash_destroy(after_refs);
    FREE_HASHTABLE(after_refs);

    return leaks;
}

/* Find unreachable objects */
HashTable* find_unreachable_objects(memory_snapshot *snapshot)
{
    if (!snapshot) {
        return NULL;
    }

    HashTable *reachable = zend_new_array(64);
    HashTable *unreachable = zend_new_array(16);

    /* Mark all reachable objects from symbol table */
    mark_reachable_objects(snapshot, reachable);

    /* Find objects not in reachable set */
    zval *item;
    ZEND_HASH_FOREACH_PTR(&snapshot->objects, item) {
        memory_item *mem_item = (memory_item*)Z_PTR_P(item);
        if (mem_item && mem_item->ptr) {
            if (!zend_hash_exists_ptr(reachable, mem_item->ptr)) {
                zend_hash_add_new_ptr(unreachable, mem_item->ptr, mem_item);
            }
        }
    } ZEND_HASH_FOREACH_END();

    zend_hash_destroy(reachable);
    FREE_HASHTABLE(reachable);

    return unreachable;
}

/* Mark reachable objects */
void mark_reachable_objects(memory_snapshot *snapshot, HashTable *reachable)
{
    if (!snapshot || !reachable) {
        return;
    }

    /* Start from symbol table */
    zval *item;
    ZEND_HASH_FOREACH_PTR(&snapshot->symbol_table, item) {
        memory_item *mem_item = (memory_item*)Z_PTR_P(item);
        if (mem_item) {
            mark_reachable_recursive(mem_item, reachable);
        }
    } ZEND_HASH_FOREACH_END();
}

/* Mark reachable recursively */
void mark_reachable_recursive(memory_item *item, HashTable *reachable)
{
    if (!item || !reachable) {
        return;
    }

    /* Mark object as reachable */
    if (item->type == IS_OBJECT && item->ptr) {
        if (zend_hash_exists_ptr(reachable, item->ptr)) {
            return; /* Already marked */
        }
        zend_hash_add_new_ptr(reachable, item->ptr, item);
    }

    /* Recurse into children */
    if (item->children) {
        memory_item *child;
        ZEND_HASH_FOREACH_PTR(item->children, child) {
            mark_reachable_recursive(child, reachable);
        } ZEND_HASH_FOREACH_END();
    }
}
