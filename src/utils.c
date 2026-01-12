#include "utils.h"

/* Build formatted string */
zend_string* build_formatted_string(const char *fmt, ...)
{
    char *buf;
    va_list args;
    size_t len;

    va_start(args, fmt);
    len = vspprintf(&buf, 0, fmt, args);
    va_end(args);

    zend_string *str = zend_string_init(buf, len, 0);
    efree(buf);

    return str;
}

/* Truncate string */
zend_string* truncate_string(zend_string *str, size_t max_len)
{
    if (!str) {
        return NULL;
    }

    if (ZSTR_LEN(str) <= max_len) {
        zend_string_addref(str);
        return str;
    }

    zend_string *truncated = zend_string_alloc(max_len, 0);
    memcpy(ZSTR_VAL(truncated), ZSTR_VAL(str), max_len);
    ZSTR_VAL(truncated)[max_len] = '\0';

    return truncated;
}

/* Hash table merge */
void hash_table_merge(HashTable *target, HashTable *source)
{
    zval *val;
    zend_string *key;

    ZEND_HASH_FOREACH_STR_KEY_VAL(source, key, val) {
        if (key) {
            zval_add_ref(val);
            zend_hash_add_new(target, key, val);
        } else {
            zval_add_ref(val);
            zend_hash_next_index_insert(target, val);
        }
    } ZEND_HASH_FOREACH_END();
}

/* Get total size of hash table */
size_t hash_table_total_size(HashTable *ht)
{
    if (!ht) {
        return 0;
    }

    size_t size = sizeof(HashTable);
    size += ht->nTableSize * sizeof(Bucket);

    return size;
}

/* Capture backtrace */
zend_string* capture_backtrace(void)
{
    zend_execute_data *ptr = EG(current_execute_data);
    int depth = 0;
    int max_depth = 20;

    smart_str str = {0};

    while (ptr && depth < max_depth) {
        const zend_function *func = ptr->func;
        if (!func) {
            ptr = ptr->prev_execute_data;
            continue;
        }

        if (func->type == ZEND_USER_FUNCTION || func->common.function_name) {
            if (depth > 0) {
                smart_str_appends(&str, "\n");
            }

            if (func->common.function_name) {
                smart_str_append(&str, func->common.function_name);
            } else {
                smart_str_appends(&str, "unknown");
            }

            smart_str_appends(&str, "()");

            if (func->type == ZEND_USER_FUNCTION && func->op_array.filename) {
                smart_str_appends(&str, " @ ");
                smart_str_append(&str, func->op_array.filename);
                smart_str_appends(&str, ":");
                smart_str_append_unsigned(&str, ptr->opline->lineno);
            }
        }

        depth++;
        ptr = ptr->prev_execute_data;
    }

    if (str.s) {
        smart_str_0(&str);
        return str.s;
    }

    return NULL;
}

/* Format backtrace frame */
zend_string* format_backtrace_frame(const char *function, const char *file, int lineno)
{
    smart_str str = {0};

    if (function) {
        smart_str_appends(&str, function);
        smart_str_appends(&str, "()");
    }

    if (file) {
        smart_str_appends(&str, " @ ");
        smart_str_appends(&str, file);
        smart_str_appends(&str, ":");
        smart_str_append_unsigned(&str, lineno);
    }

    if (str.s) {
        smart_str_0(&str);
        return str.s;
    }

    return NULL;
}

/* Validate and get snapshot */
memory_snapshot* validate_and_get_snapshot(zend_long id)
{
    if (id <= 0) {
        php_error_docref(NULL, E_WARNING, "Invalid snapshot ID: " ZEND_LONG_FMT, id);
        return NULL;
    }

    memory_snapshot *snapshot = get_snapshot(id);
    if (!snapshot) {
        php_error_docref(NULL, E_WARNING, "Snapshot not found: " ZEND_LONG_FMT, id);
        return NULL;
    }

    return snapshot;
}

/* Check snapshot limit */
zend_bool check_snapshot_limit(void)
{
    if (MEMORY_TRACE_G(max_snapshots) > 0 &&
        zend_hash_num_elements(MEMORY_TRACE_G(snapshots)) >=
        MEMORY_TRACE_G(max_snapshots)) {
        php_error_docref(NULL, E_WARNING,
                        "Maximum snapshot limit reached: %d",
                        MEMORY_TRACE_G(max_snapshots));
        return 0;
    }
    return 1;
}

/* Safe emalloc */
void* safe_emalloc(size_t size)
{
    void *ptr = emalloc(size);
    if (!ptr) {
        php_error_docref(NULL, E_ERROR, "Failed to allocate %zu bytes", size);
    }
    return ptr;
}

/* Safe efree */
void safe_efree(void *ptr)
{
    if (ptr) {
        efree(ptr);
    }
}

/* Print zval info (debug) */
void print_zval_info(zval *zv)
{
    if (!zv) {
        TRACE_DEBUG("zval: NULL");
        return;
    }

    switch (Z_TYPE_P(zv)) {
        case IS_NULL:
            TRACE_DEBUG("zval: NULL");
            break;
        case IS_FALSE:
            TRACE_DEBUG("zval: false");
            break;
        case IS_TRUE:
            TRACE_DEBUG("zval: true");
            break;
        case IS_LONG:
            TRACE_DEBUG("zval: long(" ZEND_LONG_FMT ")", Z_LVAL_P(zv));
            break;
        case IS_DOUBLE:
            TRACE_DEBUG("zval: double(%f)", Z_DVAL_P(zv));
            break;
        case IS_STRING:
            TRACE_DEBUG("zval: string(%d) \"%.*s\"", Z_STRLEN_P(zv),
                       (int)MIN(Z_STRLEN_P(zv), 50), Z_STRVAL_P(zv));
            break;
        case IS_ARRAY:
            TRACE_DEBUG("zval: array(%d)", zend_hash_num_elements(Z_ARRVAL_P(zv)));
            break;
        case IS_OBJECT:
            TRACE_DEBUG("zval: object(%s)", ZSTR_VAL(Z_OBJCE_P(zv)->name));
            break;
        case IS_RESOURCE:
            TRACE_DEBUG("zval: resource(" ZEND_LONG_FMT ")", Z_RES_HANDLE_P(zv));
            break;
        default:
            TRACE_DEBUG("zval: unknown type %d", Z_TYPE_P(zv));
            break;
    }
}

/* Print hash table info (debug) */
void print_hash_table_info(HashTable *ht)
{
    if (!ht) {
        TRACE_DEBUG("HashTable: NULL");
        return;
    }

    TRACE_DEBUG("HashTable: %d elements, size %d",
               zend_hash_num_elements(ht), ht->nTableSize);
}
