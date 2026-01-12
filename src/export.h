#ifndef MEMORY_EXPORT_H
#define MEMORY_EXPORT_H

#include "php_memory_trace.h"
#include "snapshot.h"

/* Export formats */
#define EXPORT_FORMAT_JSON  1
#define EXPORT_FORMAT_PHP   2
#define EXPORT_FORMAT_SERIALIZED 3

/* Function prototypes */

/* Export snapshot to various formats */
zend_string* export_snapshot_json(memory_snapshot *snapshot);
zend_string* export_snapshot_php(memory_snapshot *snapshot);
zend_string* export_snapshot_serialized(memory_snapshot *snapshot);

/* Export comparison result */
zend_string* export_comparison_json(comparison_result *result);

/* Export leak report */
zend_string* export_leaks_json(HashTable *leaks);

/* Utility */
zend_string* format_size(size_t size);
zend_string* escape_json_string(zend_string *str);

#endif /* MEMORY_EXPORT_H */
