#include "swoole_adapter.h"
#include "utils.h"

/* Check if Swoole is loaded */
zend_bool is_swoole_loaded(void)
{
    return zend_hash_str_exists(&module_registry, "swoole",
                               sizeof("swoole") - 1);
}

/* Check if we're in a coroutine */
zend_bool is_in_coroutine(void)
{
    if (!is_swoole_loaded()) {
        return 0;
    }

    /* Try to call swoole_coroutine::getcid() */
    zval function_name, retval;
    ZVAL_STRING(&function_name, "swoole_coroutine::getcid");

    int call_result = call_user_function(CG(function_table), NULL,
                                        &function_name, &retval, 0, NULL);

    zval_ptr_dtor(&function_name);

    zend_bool in_coro = 0;

    if (call_result == SUCCESS && Z_TYPE(retval) == IS_LONG) {
        in_coro = (Z_LVAL(retval) > 0);
    }

    zval_ptr_dtor(&retval);

    return in_coro;
}

/* Get current coroutine ID */
long get_current_cid(void)
{
    if (!is_swoole_loaded()) {
        return -1;
    }

    zval function_name, retval;
    ZVAL_STRING(&function_name, "swoole_coroutine::getcid");

    int call_result = call_user_function(CG(function_table), NULL,
                                        &function_name, &retval, 0, NULL);

    zval_ptr_dtor(&function_name);

    long cid = -1;

    if (call_result == SUCCESS && Z_TYPE(retval) == IS_LONG) {
        cid = Z_LVAL(retval);
    }

    zval_ptr_dtor(&retval);

    return cid;
}

/* Get all coroutines */
HashTable* get_all_coroutines(void)
{
    if (!is_swoole_loaded()) {
        return NULL;
    }

    HashTable *coroutines = zend_new_array(8);

    /* Call swoole_coroutine::list() */
    zval function_name, retval;
    ZVAL_STRING(&function_name, "swoole_coroutine::list");

    int call_result = call_user_function(CG(function_table), NULL,
                                        &function_name, &retval, 0, NULL);

    zval_ptr_dtor(&function_name);

    if (call_result != SUCCESS || Z_TYPE(retval) != IS_ARRAY) {
        zval_ptr_dtor(&retval);
        zend_hash_destroy(coroutines);
        FREE_HASHTABLE(coroutines);
        return NULL;
    }

    /* Process coroutine list */
    zval *coro_data;
    ZEND_HASH_FOREACH_VAL(Z_ARRVAL(retval), coro_data) {
        if (Z_TYPE_P(coro_data) != IS_ARRAY) {
            continue;
        }

        zval *cid_val = zend_hash_str_find(Z_ARRVAL_P(coro_data),
                                          "cid", sizeof("cid") - 1);
        if (!cid_val || Z_TYPE_P(cid_val) != IS_LONG) {
            continue;
        }

        long cid = Z_LVAL_P(cid_val);

        /* Build coroutine info array */
        zval info;
        array_init(&info);
        add_assoc_long(&info, "cid", cid);

        zval *status_val = zend_hash_str_find(Z_ARRVAL_P(coro_data),
                                             "status", sizeof("status") - 1);
        if (status_val && Z_TYPE_P(status_val) == IS_STRING) {
            add_assoc_str(&info, "status", Z_STR_P(status_val));
        } else {
            add_assoc_string(&info, "status", "unknown");
        }

        zval *elapsed_val = zend_hash_str_find(Z_ARRVAL_P(coro_data),
                                              "elapsed", sizeof("elapsed") - 1);
        if (elapsed_val) {
            add_assoc_zval(&info, "elapsed", elapsed_val);
            zval_add_ref(elapsed_val);
        }

        /* Estimate memory usage */
        add_assoc_long(&info, "memory", 0); /* Will be filled by snapshot */

        add_index_zval(coroutines, cid, &info);
    } ZEND_HASH_FOREACH_END();

    zval_ptr_dtor(&retval);

    return coroutines;
}

/* Create coroutine snapshot */
memory_snapshot* create_coroutine_snapshot(long cid)
{
    if (cid < 0) {
        return NULL;
    }

    /* Create snapshot with coroutine-specific name */
    zend_string *name = build_formatted_string("coroutine_%ld", cid);
    memory_snapshot *snapshot = create_snapshot(name);
    zend_string_release(name);

    if (!snapshot) {
        return NULL;
    }

    /* Capture coroutine-specific data */
    traverse_coroutine_locals(cid, snapshot);

    return snapshot;
}

/* Traverse coroutine local variables */
void traverse_coroutine_locals(long cid, memory_snapshot *snapshot)
{
    if (!snapshot || cid < 0) {
        return;
    }

    /* Get coroutine context */
    zval function_name, retval, params[1];
    ZVAL_STRING(&function_name, "swoole_coroutine::getContext");
    ZVAL_LONG(&params[0], cid);

    int call_result = call_user_function(CG(function_table), NULL,
                                        &function_name, &retval, 1, params);

    zval_ptr_dtor(&function_name);
    zval_ptr_dtor(&params[0]);

    if (call_result != SUCCESS) {
        return;
    }

    /* If we got a context, traverse its variables */
    if (Z_TYPE(retval) == IS_OBJECT) {
        /* Get context properties */
        zend_object *context_obj = Z_OBJ(retval);

        if (context_obj && context_obj->properties) {
            traversal_context ctx;
            init_traversal_context(&ctx, snapshot, MEMORY_TRACE_G(max_depth));

            zval *prop_val;
            zend_string *prop_key;

            ZEND_HASH_FOREACH_STR_KEY_VAL(context_obj->properties, prop_key, prop_val) {
                if (prop_key && prop_val) {
                    memory_item *item = create_memory_item_from_zval(prop_val, prop_key, &ctx);
                    if (item) {
                        zend_hash_add_new_ptr(&snapshot->symbol_table, prop_key, item);
                    }
                }
            } ZEND_HASH_FOREACH_END();

            free_traversal_context(&ctx);
        }
    }

    zval_ptr_dtor(&retval);
}

/* Lock coroutine context (prevent switching) */
void lock_coroutine_context(void)
{
    if (!is_in_coroutine()) {
        return;
    }

    /* In a real implementation, we would use Swoole's internal API
     * to prevent coroutine switching during traversal.
     * For now, this is a placeholder. */
    TRACE_DEBUG("Coroutine context locked");
}

/* Unlock coroutine context */
void unlock_coroutine_context(void)
{
    if (!is_in_coroutine()) {
        return;
    }

    TRACE_DEBUG("Coroutine context unlocked");
}
