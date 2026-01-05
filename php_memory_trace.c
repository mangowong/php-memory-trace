#ifdef HAVE_CONFIG_H
#include "config.h"
#endif

#include "php.h"
#include "php_ini.h"
#include "ext/standard/info.h"
#include "php_memory_trace.h"
#include "src/async_worker.h"
#include <sys/stat.h>
#include <sys/types.h>

/* Module globals */
ZEND_DECLARE_MODULE_GLOBALS(memory_trace)

/* {{{ PHP_INI */
PHP_INI_BEGIN()
    STD_PHP_INI_ENTRY("memory_trace.enabled", "1", PHP_INI_ALL, OnUpdateBool, enabled, zend_memory_trace_globals, memory_trace_globals)
    STD_PHP_INI_ENTRY("memory_trace.max_snapshots", "10", PHP_INI_ALL, OnUpdateLong, max_snapshots, zend_memory_trace_globals, memory_trace_globals)
    STD_PHP_INI_ENTRY("memory_trace.max_depth", "100", PHP_INI_ALL, OnUpdateLong, max_depth, zend_memory_trace_globals, memory_trace_globals)
    STD_PHP_INI_ENTRY("memory_trace.max_string_length", "256", PHP_INI_ALL, OnUpdateLong, max_string_length, zend_memory_trace_globals, memory_trace_globals)
    STD_PHP_INI_ENTRY("memory_trace.track_resources", "1", PHP_INI_ALL, OnUpdateBool, track_resources, zend_memory_trace_globals, memory_trace_globals)
    STD_PHP_INI_ENTRY("memory_trace.swoole_coroutine_enabled", "1", PHP_INI_ALL, OnUpdateBool, swoole_enabled, zend_memory_trace_globals, memory_trace_globals)
    STD_PHP_INI_ENTRY("memory_trace.debug", "0", PHP_INI_ALL, OnUpdateBool, debug, zend_memory_trace_globals, memory_trace_globals)

    /* New: Zero-invasion options */
    STD_PHP_INI_ENTRY("memory_trace.signal_trigger", "0", PHP_INI_SYSTEM|PHP_INI_PERDIR, OnUpdateBool, signal_trigger, zend_memory_trace_globals, memory_trace_globals)
    STD_PHP_INI_ENTRY("memory_trace.snapshot_signal", "10", PHP_INI_SYSTEM|PHP_INI_PERDIR, OnUpdateLong, snapshot_signal, zend_memory_trace_globals, memory_trace_globals)
    STD_PHP_INI_ENTRY("memory_trace.async_mode", "1", PHP_INI_ALL, OnUpdateBool, async_mode, zend_memory_trace_globals, memory_trace_globals)
    STD_PHP_INI_ENTRY("memory_trace.auto_snapshot_on_threshold", "0", PHP_INI_ALL, OnUpdateBool, auto_snapshot_on_threshold, zend_memory_trace_globals, memory_trace_globals)
    STD_PHP_INI_ENTRY("memory_trace.memory_threshold", "536870912", PHP_INI_ALL, OnUpdateLong, memory_threshold, zend_memory_trace_globals, memory_trace_globals)
    STD_PHP_INI_ENTRY("memory_trace.auto_snapshot_interval", "0", PHP_INI_ALL, OnUpdateLong, auto_snapshot_interval, zend_memory_trace_globals, memory_trace_globals)
    STD_PHP_INI_ENTRY("memory_trace.snapshot_dir", "/tmp/memory_traces", PHP_INI_ALL, OnUpdateString, snapshot_dir, zend_memory_trace_globals, memory_trace_globals)
PHP_INI_END()
/* }}} */

/* {{{ proto memory_trace_snapshot([string $name, array $options])
   Creates a memory snapshot */
PHP_FUNCTION(memory_trace_snapshot)
{
    zend_string *name = NULL;
    zval *options = NULL;
    zend_bool include_symbols = 1;
    zend_bool include_objects = 1;
    zend_bool include_resources = 1;
    zend_long max_depth = -1;

    ZEND_PARSE_PARAMETERS_START(0, 2)
        Z_PARAM_OPTIONAL
        Z_PARAM_STR_OR_NULL(name)
        Z_PARAM_ARRAY_OR_NULL(options)
    ZEND_PARSE_PARAMETERS_END();

    if (!MEMORY_TRACE_G(enabled)) {
        php_error_docref(NULL, E_WARNING, "memory_trace extension is disabled");
        RETURN_FALSE;
    }

    /* Check snapshot limit */
    if (zend_hash_num_elements(MEMORY_TRACE_G(snapshots)) >= MEMORY_TRACE_G(max_snapshots)) {
        php_error_docref(NULL, E_WARNING, "Maximum snapshot limit reached (%d)", MEMORY_TRACE_G(max_snapshots));
        RETURN_FALSE;
    }

    /* Parse options */
    if (options) {
        zval *val;

        if ((val = zend_hash_str_find(options, "include_symbols", sizeof("include_symbols") - 1)) != NULL) {
            include_symbols = zend_is_true(val);
        }
        if ((val = zend_hash_str_find(options, "include_objects", sizeof("include_objects") - 1)) != NULL) {
            include_objects = zend_is_true(val);
        }
        if ((val = zend_hash_str_find(options, "include_resources", sizeof("include_resources") - 1)) != NULL) {
            include_resources = zend_is_true(val);
        }
        if ((val = zend_hash_str_find(options, "max_depth", sizeof("max_depth") - 1)) != NULL) {
            max_depth = zval_get_long(val);
        }
    }

    if (max_depth <= 0) {
        max_depth = MEMORY_TRACE_G(max_depth);
    }

    /* Create snapshot */
    memory_snapshot *snapshot = create_snapshot(name);
    if (!snapshot) {
        RETURN_FALSE;
    }

    /* Capture data based on options */
    if (include_symbols) {
        snapshot_capture_symbols(snapshot, max_depth);
    }

    if (include_objects) {
        snapshot_capture_objects(snapshot, max_depth);
    }

    if (include_resources) {
        snapshot_capture_resources(snapshot);
    }

    /* Store and return ID */
    uint32_t id = store_snapshot(snapshot);
    if (id == 0) {
        free_snapshot(snapshot);
        RETURN_FALSE;
    }

    TRACE_DEBUG("Created snapshot %u", id);
    RETURN_LONG(id);
}
/* }}} */

/* {{{ proto memory_trace_get_snapshot(int $id)
   Gets snapshot information */
PHP_FUNCTION(memory_trace_get_snapshot)
{
    zend_long id;

    ZEND_PARSE_PARAMETERS_START(1, 1)
        Z_PARAM_LONG(id)
    ZEND_PARSE_PARAMETERS_END();

    memory_snapshot *snapshot = get_snapshot(id);
    if (!snapshot) {
        php_error_docref(NULL, E_WARNING, "Snapshot not found: " ZEND_LONG_FMT, id);
        RETURN_FALSE;
    }

    snapshot_to_array(snapshot, return_value);
}
/* }}} */

/* {{{ proto memory_trace_compare(int $before_id, int $after_id)
   Compares two snapshots */
PHP_FUNCTION(memory_trace_compare)
{
    zend_long before_id, after_id;

    ZEND_PARSE_PARAMETERS_START(2, 2)
        Z_PARAM_LONG(before_id)
        Z_PARAM_LONG(after_id)
    ZEND_PARSE_PARAMETERS_END();

    memory_snapshot *before = get_snapshot(before_id);
    memory_snapshot *after = get_snapshot(after_id);

    if (!before || !after) {
        php_error_docref(NULL, E_WARNING, "Invalid snapshot IDs");
        RETURN_FALSE;
    }

    comparison_result *result = compare_snapshots(before, after);
    if (!result) {
        RETURN_FALSE;
    }

    /* Build return array */
    array_init(return_value);

    /* Memory growth */
    zval growth;
    array_init(&growth);
    add_assoc_long(&growth, "total", result->total_growth);
    add_assoc_long(&growth, "objects", result->objects_growth);
    add_assoc_long(&growth, "arrays", result->arrays_growth);
    add_assoc_long(&growth, "resources", result->resources_growth);
    add_assoc_zval(return_value, "memory_growth", &growth);

    /* New items */
    zval new_items;
    array_init(&new_items);
    if (result->new_items) {
        zval *item;
        ZEND_HASH_FOREACH_VAL(result->new_items, item) {
            zval_add_ref(item);
            add_next_index_zval(&new_items, item);
        } ZEND_HASH_FOREACH_END();
    }
    add_assoc_zval(return_value, "new_items", &new_items);

    /* Increased items */
    zval increased;
    array_init(&increased);
    if (result->increased_items) {
        zval *item;
        ZEND_HASH_FOREACH_VAL(result->increased_items, item) {
            zval_add_ref(item);
            add_next_index_zval(&increased, item);
        } ZEND_HASH_FOREACH_END();
    }
    add_assoc_zval(return_value, "increased_items", &increased);

    free_comparison_result(result);
}
/* }}} */

/* {{{ proto memory_trace_leaks(int $before_id, int $after_id [, array $options])
   Detects memory leaks */
PHP_FUNCTION(memory_trace_leaks)
{
    zend_long before_id, after_id;
    zval *options = NULL;
    zend_long threshold = 0;
    zend_bool check_refcount = 1;
    zend_bool find_unreachable = 1;

    ZEND_PARSE_PARAMETERS_START(2, 3)
        Z_PARAM_LONG(before_id)
        Z_PARAM_LONG(after_id)
        Z_PARAM_OPTIONAL
        Z_PARAM_ARRAY_OR_NULL(options)
    ZEND_PARSE_PARAMETERS_END();

    memory_snapshot *before = get_snapshot(before_id);
    memory_snapshot *after = get_snapshot(after_id);

    if (!before || !after) {
        php_error_docref(NULL, E_WARNING, "Invalid snapshot IDs");
        RETURN_FALSE;
    }

    /* Parse options */
    if (options) {
        zval *val;

        if ((val = zend_hash_str_find(options, "threshold", sizeof("threshold") - 1)) != NULL) {
            threshold = zval_get_long(val);
        }
        if ((val = zend_hash_str_find(options, "check_refcount", sizeof("check_refcount") - 1)) != NULL) {
            check_refcount = zend_is_true(val);
        }
        if ((val = zend_hash_str_find(options, "find_unreachable", sizeof("find_unreachable") - 1)) != NULL) {
            find_unreachable = zend_is_true(val);
        }
    }

    /* Detect leaks */
    HashTable *leaks = detect_leaks(before, after);
    if (!leaks) {
        RETURN_FALSE;
    }

    /* Build return array */
    array_init(return_value);

    /* Potential leaks */
    zval potential_leaks;
    array_init(&potential_leaks);
    zval *leak;
    ZEND_HASH_FOREACH_VAL(leaks, leak) {
        zval_add_ref(leak);
        add_next_index_zval(&potential_leaks, leak);
    } ZEND_HASH_FOREACH_END();
    add_assoc_zval(return_value, "potential_leaks", &potential_leaks);

    /* Summary */
    zval summary;
    array_init(&summary);
    add_assoc_long(&summary, "leaked_objects", zend_hash_num_elements(leaks));
    size_t total_size = 0;
    ZEND_HASH_FOREACH_VAL(leaks, leak) {
        zval *size;
        if ((size = zend_hash_str_find(Z_ARRVAL_P(leak), "total_size", sizeof("total_size") - 1)) != NULL) {
            total_size += zval_get_long(size);
        }
    } ZEND_HASH_FOREACH_END();
    add_assoc_long(&summary, "leaked_memory", total_size);
    add_assoc_zval(return_value, "summary", &summary);

    zend_hash_destroy(leaks);
    FREE_HASHTABLE(leaks);
}
/* }}} */

/* {{{ proto memory_trace_export(int $id [, string $format])
   Exports snapshot data */
PHP_FUNCTION(memory_trace_export)
{
    zend_long id;
    zend_string *format = NULL;
    int format_type = EXPORT_FORMAT_JSON;

    ZEND_PARSE_PARAMETERS_START(1, 2)
        Z_PARAM_LONG(id)
        Z_PARAM_OPTIONAL
        Z_PARAM_STR_OR_NULL(format)
    ZEND_PARSE_PARAMETERS_END();

    memory_snapshot *snapshot = get_snapshot(id);
    if (!snapshot) {
        php_error_docref(NULL, E_WARNING, "Snapshot not found: " ZEND_LONG_FMT, id);
        RETURN_FALSE;
    }

    if (format) {
        if (zend_string_equals_literal_ci(format, "json")) {
            format_type = EXPORT_FORMAT_JSON;
        } else if (zend_string_equals_literal_ci(format, "php")) {
            format_type = EXPORT_FORMAT_PHP;
        } else if (zend_string_equals_literal_ci(format, "serialized")) {
            format_type = EXPORT_FORMAT_SERIALIZED;
        } else {
            php_error_docref(NULL, E_WARNING, "Invalid format: %s", ZSTR_VAL(format));
            RETURN_FALSE;
        }
    }

    zend_string *result = NULL;

    switch (format_type) {
        case EXPORT_FORMAT_JSON:
            result = export_snapshot_json(snapshot);
            break;
        case EXPORT_FORMAT_PHP:
            result = export_snapshot_php(snapshot);
            break;
        case EXPORT_FORMAT_SERIALIZED:
            result = export_snapshot_serialized(snapshot);
            break;
    }

    if (!result) {
        RETURN_FALSE;
    }

    RETURN_STR(result);
}
/* }}} */

/* {{{ proto memory_trace_clear([int $id])
   Clears snapshot(s) */
PHP_FUNCTION(memory_trace_clear)
{
    zend_long id = 0;

    ZEND_PARSE_PARAMETERS_START(0, 1)
        Z_PARAM_OPTIONAL
        Z_PARAM_LONG(id)
    ZEND_PARSE_PARAMETERS_END();

    if (id > 0) {
        memory_snapshot *snapshot = get_snapshot(id);
        if (!snapshot) {
            php_error_docref(NULL, E_WARNING, "Snapshot not found: " ZEND_LONG_FMT, id);
            RETURN_FALSE;
        }
        clear_snapshot(id);
    } else {
        clear_all_snapshots();
    }

    RETURN_TRUE;
}
/* }}} */

/* {{{ proto memory_trace_coroutine_snapshot([int $cid])
   Creates a coroutine snapshot */
PHP_FUNCTION(memory_trace_coroutine_snapshot)
{
    zend_long cid = -1;

    ZEND_PARSE_PARAMETERS_START(0, 1)
        Z_PARAM_OPTIONAL
        Z_PARAM_LONG(cid)
    ZEND_PARSE_PARAMETERS_END();

    if (!MEMORY_TRACE_G(swoole_enabled) || !is_swoole_loaded()) {
        php_error_docref(NULL, E_WARNING, "Swoole support is not available");
        RETURN_FALSE;
    }

    if (cid < 0) {
        cid = get_current_cid();
        if (cid < 0) {
            php_error_docref(NULL, E_WARNING, "Not in a coroutine context");
            RETURN_FALSE;
        }
    }

    memory_snapshot *snapshot = create_coroutine_snapshot(cid);
    if (!snapshot) {
        RETURN_FALSE;
    }

    uint32_t id = store_snapshot(snapshot);
    if (id == 0) {
        free_snapshot(snapshot);
        RETURN_FALSE;
    }

    TRACE_DEBUG("Created coroutine snapshot %u for CID %ld", id, cid);
    RETURN_LONG(id);
}
/* }}} */

/* {{{ proto memory_trace_coroutine_info()
   Gets coroutine information */
PHP_FUNCTION(memory_trace_coroutine_info)
{
    ZEND_PARSE_PARAMETERS_NONE();

    if (!MEMORY_TRACE_G(swoole_enabled) || !is_swoole_loaded()) {
        php_error_docref(NULL, E_WARNING, "Swoole support is not available");
        RETURN_FALSE;
    }

    HashTable *coroutines = get_all_coroutines();
    if (!coroutines) {
        RETURN_FALSE;
    }

    array_init(return_value);

    long cid;
    zval *info;
    ZEND_HASH_FOREACH_NUM_KEY_VAL(coroutines, cid, info) {
        zval_add_ref(info);
        add_index_zval(return_value, cid, info);
    } ZEND_HASH_FOREACH_END();

    zend_hash_destroy(coroutines);
    FREE_HASHTABLE(coroutines);
}
/* }}} */

/* {{{ arginfo */
ZEND_BEGIN_ARG_INFO_EX(arginfo_memory_trace_snapshot, 0, 0, 0)
    ZEND_ARG_TYPE_INFO_WITH_DEFAULT_VALUE(0, name, IS_STRING, 1, "null")
    ZEND_ARG_TYPE_INFO_WITH_DEFAULT_VALUE(0, options, IS_ARRAY, 1, "null")
ZEND_END_ARG_INFO()

ZEND_BEGIN_ARG_INFO_EX(arginfo_memory_trace_get_snapshot, 0, 0, 1)
    ZEND_ARG_TYPE_INFO(0, id, IS_LONG, 0)
ZEND_END_ARG_INFO()

ZEND_BEGIN_ARG_INFO_EX(arginfo_memory_trace_compare, 0, 0, 2)
    ZEND_ARG_TYPE_INFO(0, before_id, IS_LONG, 0)
    ZEND_ARG_TYPE_INFO(0, after_id, IS_LONG, 0)
ZEND_END_ARG_INFO()

ZEND_BEGIN_ARG_INFO_EX(arginfo_memory_trace_leaks, 0, 0, 2)
    ZEND_ARG_TYPE_INFO(0, before_id, IS_LONG, 0)
    ZEND_ARG_TYPE_INFO(0, after_id, IS_LONG, 0)
    ZEND_ARG_TYPE_INFO_WITH_DEFAULT_VALUE(0, options, IS_ARRAY, 1, "null")
ZEND_END_ARG_INFO()

ZEND_BEGIN_ARG_INFO_EX(arginfo_memory_trace_export, 0, 0, 1)
    ZEND_ARG_TYPE_INFO(0, id, IS_LONG, 0)
    ZEND_ARG_TYPE_INFO_WITH_DEFAULT_VALUE(0, format, IS_STRING, 1, "null")
ZEND_END_ARG_INFO()

ZEND_BEGIN_ARG_INFO_EX(arginfo_memory_trace_clear, 0, 0, 0)
    ZEND_ARG_TYPE_INFO_WITH_DEFAULT_VALUE(0, id, IS_LONG, 0, "null")
ZEND_END_ARG_INFO()

ZEND_BEGIN_ARG_INFO_EX(arginfo_memory_trace_coroutine_snapshot, 0, 0, 0)
    ZEND_ARG_TYPE_INFO_WITH_DEFAULT_VALUE(0, cid, IS_LONG, 0, "null")
ZEND_END_ARG_INFO()

ZEND_BEGIN_ARG_INFO_EX(arginfo_memory_trace_coroutine_info, 0, 0, 0)
ZEND_END_ARG_INFO()
/* }}} */

/* {{{ memory_trace_functions[] */
static const zend_function_entry memory_trace_functions[] = {
    PHP_FE(memory_trace_snapshot, arginfo_memory_trace_snapshot)
    PHP_FE(memory_trace_get_snapshot, arginfo_memory_trace_get_snapshot)
    PHP_FE(memory_trace_compare, arginfo_memory_trace_compare)
    PHP_FE(memory_trace_leaks, arginfo_memory_trace_leaks)
    PHP_FE(memory_trace_export, arginfo_memory_trace_export)
    PHP_FE(memory_trace_clear, arginfo_memory_trace_clear)
    PHP_FE(memory_trace_coroutine_snapshot, arginfo_memory_trace_coroutine_snapshot)
    PHP_FE(memory_trace_coroutine_info, arginfo_memory_trace_coroutine_info)
    PHP_FE_END
};
/* }}} */

/* {{{ php_memory_trace_init_globals */
static void php_memory_trace_init_globals(zend_memory_trace_globals *memory_trace_globals)
{
    memory_trace_globals->snapshots = NULL;
    memory_trace_globals->next_snapshot_id = 1;
    memory_trace_globals->max_snapshots = 10;
    memory_trace_globals->max_depth = 100;
    memory_trace_globals->max_string_length = 256;
    memory_trace_globals->track_resources = 1;
    memory_trace_globals->swoole_enabled = 1;
    memory_trace_globals->enabled = 1;
    memory_trace_globals->debug = 0;
}
/* }}} */

/* {{{ PHP_MINIT_FUNCTION */
PHP_MINIT_FUNCTION(memory_trace)
{
    ZEND_INIT_MODULE_GLOBALS(memory_trace, php_memory_trace_init_globals, NULL);

    REGISTER_INI_ENTRIES();

    /* Initialize snapshots hash table */
    MEMORY_TRACE_G(snapshots) = zend_new_array(16);

    /* Initialize async flags */
    MEMORY_TRACE_G(snapshot_requested) = 0;
    MEMORY_TRACE_G(master_pid) = 0;

    /* Setup signal handler if enabled */
    if (MEMORY_TRACE_G(signal_trigger)) {
        memory_trace_setup_signal_handler();
    }

    /* Create snapshot directory if needed */
    if (MEMORY_TRACE_G(snapshot_dir)) {
        struct stat st;
        if (stat(MEMORY_TRACE_G(snapshot_dir), &st) != 0) {
            mkdir(MEMORY_TRACE_G(snapshot_dir), 0755);
        }
    }

    TRACE_DEBUG("Module initialized");
    return SUCCESS;
}
/* }}} */

/* {{{ PHP_MSHUTDOWN_FUNCTION */
PHP_MSHUTDOWN_FUNCTION(memory_trace)
{
    /* Clean up signal handler */
    if (MEMORY_TRACE_G(signal_trigger)) {
        memory_trace_cleanup_signal_handler();
    }

    /* Clean up snapshots */
    if (MEMORY_TRACE_G(snapshots)) {
        clear_all_snapshots();
        zend_hash_destroy(MEMORY_TRACE_G(snapshots));
        FREE_HASHTABLE(MEMORY_TRACE_G(snapshots));
        MEMORY_TRACE_G(snapshots) = NULL;
    }

    /* Free snapshot dir string */
    if (MEMORY_TRACE_G(snapshot_dir)) {
        efree(MEMORY_TRACE_G(snapshot_dir));
        MEMORY_TRACE_G(snapshot_dir) = NULL;
    }

    UNREGISTER_INI_ENTRIES();

    TRACE_DEBUG("Module shutdown");
    return SUCCESS;
}
/* }}} */

/* {{{ PHP_RSHUTDOWN_FUNCTION */
PHP_RSHUTDOWN_FUNCTION(memory_trace)
{
    /* Process async snapshot at request end */
    if (MEMORY_TRACE_G(enabled) && MEMORY_TRACE_G(async_mode)) {
        memory_trace_process_async_snapshot();
        memory_trace_check_interval_snapshot();
    }

    return SUCCESS;
}
/* }}} */

/* {{{ PHP_MINFO_FUNCTION */
PHP_MINFO_FUNCTION(memory_trace)
{
    php_info_print_table_start();
    php_info_print_table_header(2, "Memory Trace support", "enabled");
    php_info_print_table_row(2, "Version", PHP_MEMORY_TRACE_VERSION);

    if (MEMORY_TRACE_G(snapshots)) {
        char snapshot_count[32];
        snprintf(snapshot_count, sizeof(snapshot_count), "%u", zend_hash_num_elements(MEMORY_TRACE_G(snapshots)));
        php_info_print_table_row(2, "Active snapshots", snapshot_count);
    }

    php_info_print_table_row(2, "Swoole support", MEMORY_TRACE_G(swoole_enabled) && is_swoole_loaded() ? "enabled" : "disabled");
    php_info_print_table_end();

    DISPLAY_INI_ENTRIES();
}
/* }}} */

/* {{{ memory_trace_module_entry */
zend_module_entry memory_trace_module_entry = {
    STANDARD_MODULE_HEADER,
    "memory_trace",
    memory_trace_functions,
    PHP_MINIT(memory_trace),
    PHP_MSHUTDOWN(memory_trace),
    NULL, /* RINIT */
    PHP_RSHUTDOWN(memory_trace), /* RSHUTDOWN - for async snapshot processing */
    PHP_MINFO(memory_trace),
    PHP_MEMORY_TRACE_VERSION,
    STANDARD_MODULE_PROPERTIES
};
/* }}} */

#ifdef COMPILE_DL_MEMORY_TRACE
#ifdef ZTS
ZEND_TSRMLS_CACHE_DEFINE()
#endif
ZEND_GET_MODULE(memory_trace)
#endif
