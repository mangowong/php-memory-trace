#ifndef MEMORY_ANALYZER_H
#define MEMORY_ANALYZER_H

#include "php_memory_trace.h"
#include "snapshot.h"

/* Comparison result structure */
typedef struct _comparison_result {
    size_t total_growth;
    size_t objects_growth;
    size_t arrays_growth;
    size_t resources_growth;

    HashTable *new_items;
    HashTable *deleted_items;
    HashTable *increased_items;
    HashTable *decreased_items;
} comparison_result;

/* Leak detection structure */
typedef struct _leak_info {
    zend_string *type;
    zend_string *class_name;
    uint32_t count;
    size_t total_size;
    uint32_t refcount;
    zend_string *location;
    zend_string *backtrace;
} leak_info;

/* Function prototypes */

/* Snapshot comparison */
comparison_result* compare_snapshots(memory_snapshot *before, memory_snapshot *after);
void free_comparison_result(comparison_result *result);

/* Leak detection */
HashTable* detect_leaks(memory_snapshot *before, memory_snapshot *after);
HashTable* find_unreachable_objects(memory_snapshot *snapshot);
HashTable* analyze_refcount_anomalies(memory_snapshot *before, memory_snapshot *after);

/* Analysis helpers */
void analyze_growth_by_class(memory_snapshot *before, memory_snapshot *after, zval *result);
void analyze_growth_by_type(memory_snapshot *before, memory_snapshot *after, zval *result);
void mark_reachable_objects(memory_snapshot *snapshot, HashTable *reachable);

#endif /* MEMORY_ANALYZER_H */
