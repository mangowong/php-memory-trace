#include "export.h"
#include "utils.h"

/* Export snapshot as JSON */
zend_string* export_snapshot_json(memory_snapshot *snapshot)
{
    if (!snapshot) {
        return NULL;
    }

    smart_str json = {0};

    smart_str_appendc(&json, '{');

    /* Basic info */
    smart_str_appendc(&json, '"');
    smart_str_appends(&json, "id");
    smart_str_appendc(&json, '"');
    smart_str_appendc(&json, ':');
    smart_str_append_unsigned(&json, snapshot->id);
    smart_str_appendc(&json, ',');

    smart_str_appendc(&json, '"');
    smart_str_appends(&json, "timestamp");
    smart_str_appendc(&json, '"');
    smart_str_appendc(&json, ':');
    smart_str_append_unsigned(&json, snapshot->timestamp);
    smart_str_appendc(&json, ',');

    smart_str_appendc(&json, '"');
    smart_str_appends(&json, "total_memory");
    smart_str_appendc(&json, '"');
    smart_str_appendc(&json, ':');
    smart_str_append_unsigned(&json, snapshot->total_memory);
    smart_str_appendc(&json, ',');

    /* Name */
    smart_str_appendc(&json, '"');
    smart_str_appends(&json, "name");
    smart_str_appendc(&json, '"');
    smart_str_appendc(&json, ':');
    if (snapshot->name) {
        smart_str_appendc(&json, '"');
        smart_str_append(&json, snapshot->name);
        smart_str_appendc(&json, '"');
    } else {
        smart_str_appends(&json, "null");
    }
    smart_str_appendc(&json, ',');

    /* Statistics */
    smart_str_appendc(&json, '"');
    smart_str_appends(&json, "statistics");
    smart_str_appendc(&json, '"');
    smart_str_appendc(&json, ':');
    smart_str_appendc(&json, '{');

    smart_str_appendc(&json, '"');
    smart_str_appends(&json, "objects");
    smart_str_appendc(&json, '"');
    smart_str_appendc(&json, ':');
    smart_str_append_unsigned(&json, zend_hash_num_elements(&snapshot->objects));
    smart_str_appendc(&json, ',');

    smart_str_appendc(&json, '"');
    smart_str_appends(&json, "arrays");
    smart_str_appendc(&json, '"');
    smart_str_appendc(&json, ':');
    smart_str_append_unsigned(&json, zend_hash_num_elements(&snapshot->arrays));
    smart_str_appendc(&json, ',');

    smart_str_appendc(&json, '"');
    smart_str_appends(&json, "resources");
    smart_str_appendc(&json, '"');
    smart_str_appendc(&json, ':');
    smart_str_append_unsigned(&json, zend_hash_num_elements(&snapshot->resources));

    smart_str_appendc(&json, '}');
    smart_str_appendc(&json, '}');

    if (json.s) {
        smart_str_0(&json);
        return json.s;
    }

    return NULL;
}

/* Export snapshot as PHP code */
zend_string* export_snapshot_php(memory_snapshot *snapshot)
{
    if (!snapshot) {
        return NULL;
    }

    smart_str php = {0};

    smart_str_appends(&php, "<?php\nreturn ");

    /* Start array */
    smart_str_appendc(&php, '[');

    /* ID */
    smart_str_appends(&php, "'id' => ");
    smart_str_append_unsigned(&php, snapshot->id);
    smart_str_appends(&php, ",\n");

    /* Timestamp */
    smart_str_appends(&php, "'timestamp' => ");
    smart_str_append_unsigned(&php, snapshot->timestamp);
    smart_str_appends(&php, ",\n");

    /* Total memory */
    smart_str_appends(&php, "'total_memory' => ");
    smart_str_append_unsigned(&php, snapshot->total_memory);
    smart_str_appends(&php, ",\n");

    /* Name */
    smart_str_appends(&php, "'name' => ");
    if (snapshot->name) {
        smart_str_appendc(&php, '\'');
        smart_str_append(&php, snapshot->name);
        smart_str_appendc(&php, '\'');
    } else {
        smart_str_appends(&php, "null");
    }
    smart_str_appends(&php, ",\n");

    /* Statistics */
    smart_str_appends(&php, "'statistics' => [\n");
    smart_str_appends(&php, "  'objects' => ");
    smart_str_append_unsigned(&php, zend_hash_num_elements(&snapshot->objects));
    smart_str_appends(&php, ",\n");
    smart_str_appends(&php, "  'arrays' => ");
    smart_str_append_unsigned(&php, zend_hash_num_elements(&snapshot->arrays));
    smart_str_appends(&php, ",\n");
    smart_str_appends(&php, "  'resources' => ");
    smart_str_append_unsigned(&php, zend_hash_num_elements(&snapshot->resources));
    smart_str_appends(&php, ",\n");
    smart_str_appends(&php, "],\n");

    smart_str_appends(&php, "];\n");

    if (php.s) {
        smart_str_0(&php);
        return php.s;
    }

    return NULL;
}

/* Export snapshot as serialized */
zend_string* export_snapshot_serialized(memory_snapshot *snapshot)
{
    if (!snapshot) {
        return NULL;
    }

    /* Build array */
    zval array;
    array_init(&array);

    add_assoc_long(&array, "id", snapshot->id);
    add_assoc_long(&array, "timestamp", snapshot->timestamp);
    add_assoc_long(&array, "total_memory", snapshot->total_memory);

    if (snapshot->name) {
        add_assoc_str(&array, "name", snapshot->name);
    } else {
        add_assoc_null(&array, "name");
    }

    /* Statistics */
    zval stats;
    array_init(&stats);
    add_assoc_long(&stats, "objects", zend_hash_num_elements(&snapshot->objects));
    add_assoc_long(&stats, "arrays", zend_hash_num_elements(&snapshot->arrays));
    add_assoc_long(&stats, "resources", zend_hash_num_elements(&snapshot->resources));
    add_assoc_zval(&array, "statistics", &stats);

    /* Serialize */
    php_serialize_data_t var_hash;
    php_serialize_data_init(&var_hash);

    smart_str buf = {0};
    php_var_serialize(&buf, &array, &var_hash);

    php_serialize_data_destroy(&var_hash);
    zval_ptr_dtor(&array);

    if (buf.s) {
        smart_str_0(&buf);
        return buf.s;
    }

    return NULL;
}

/* Export comparison result as JSON */
zend_string* export_comparison_json(comparison_result *result)
{
    if (!result) {
        return NULL;
    }

    smart_str json = {0};
    smart_str_appendc(&json, '{');

    /* Memory growth */
    smart_str_appendc(&json, '"');
    smart_str_appends(&json, "memory_growth");
    smart_str_appendc(&json, '"');
    smart_str_appendc(&json, ':');
    smart_str_appendc(&json, '{');

    smart_str_appendc(&json, '"');
    smart_str_appends(&json, "total");
    smart_str_appendc(&json, '"');
    smart_str_appendc(&json, ':');
    smart_str_append_unsigned(&json, result->total_growth);
    smart_str_appendc(&json, ',');

    smart_str_appendc(&json, '"');
    smart_str_appends(&json, "objects");
    smart_str_appendc(&json, '"');
    smart_str_appendc(&json, ':');
    smart_str_append_unsigned(&json, result->objects_growth);
    smart_str_appendc(&json, ',');

    smart_str_appendc(&json, '"');
    smart_str_appends(&json, "arrays");
    smart_str_appendc(&json, '"');
    smart_str_appendc(&json, ':');
    smart_str_append_unsigned(&json, result->arrays_growth);
    smart_str_appendc(&json, ',');

    smart_str_appendc(&json, '"');
    smart_str_appends(&json, "resources");
    smart_str_appendc(&json, '"');
    smart_str_appendc(&json, ':');
    smart_str_append_unsigned(&json, result->resources_growth);

    smart_str_appendc(&json, '}');
    smart_str_appendc(&json, '}');

    if (json.s) {
        smart_str_0(&json);
        return json.s;
    }

    return NULL;
}

/* Export leaks as JSON */
zend_string* export_leaks_json(HashTable *leaks)
{
    if (!leaks) {
        return NULL;
    }

    smart_str json = {0};
    smart_str_appendc(&json, '[');

    zval *leak;
    zend_bool first = 1;

    ZEND_HASH_FOREACH_VAL(leaks, leak) {
        if (!first) {
            smart_str_appendc(&json, ',');
        }
        first = 0;

        /* Convert leak array to JSON */
        smart_str json_item;
        json_item.s = NULL;
        php_json_encode(&json_item, leak, PHP_JSON_UNESCAPED_SLASHES);

        if (json_item.s) {
            smart_str_appends(&json, ZSTR_VAL(json_item.s));
            zend_string_release(json_item.s);
        }
    } ZEND_HASH_FOREACH_END();

    smart_str_appendc(&json, ']');

    if (json.s) {
        smart_str_0(&json);
        return json.s;
    }

    return NULL;
}

/* Format size in human readable format */
zend_string* format_size(size_t size)
{
    const char *units[] = {"B", "KB", "MB", "GB", "TB"};
    int unit_index = 0;
    double size_d = (double)size;

    while (size_d >= 1024 && unit_index < 4) {
        size_d /= 1024;
        unit_index++;
    }

    char buf[64];
    snprintf(buf, sizeof(buf), "%.2f %s", size_d, units[unit_index]);

    return zend_string_init(buf, strlen(buf), 0);
}

/* Escape JSON string */
zend_string* escape_json_string(zend_string *str)
{
    if (!str) {
        return NULL;
    }

    smart_str escaped = {0};

    const char *src = ZSTR_VAL(str);
    size_t len = ZSTR_LEN(str);

    for (size_t i = 0; i < len; i++) {
        switch (src[i]) {
            case '"':
                smart_str_appends(&escaped, "\\\"");
                break;
            case '\\':
                smart_str_appends(&escaped, "\\\\");
                break;
            case '\n':
                smart_str_appends(&escaped, "\\n");
                break;
            case '\r':
                smart_str_appends(&escaped, "\\r");
                break;
            case '\t':
                smart_str_appends(&escaped, "\\t");
                break;
            default:
                smart_str_appendc(&escaped, src[i]);
                break;
        }
    }

    if (escaped.s) {
        smart_str_0(&escaped);
        return escaped.s;
    }

    return zend_string_init("", 0, 0);
}
