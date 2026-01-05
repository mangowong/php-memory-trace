#ifndef MEMORY_UTILS_H
#define MEMORY_UTILS_H

#include "php_memory_trace.h"

/* String utilities */
zend_string* build_formatted_string(const char *fmt, ...);
zend_string* truncate_string(zend_string *str, size_t max_len);

/* Hash table utilities */
void hash_table_merge(HashTable *target, HashTable *source);
size_t hash_table_total_size(HashTable *ht);

/* Backtrace utilities */
zend_string* capture_backtrace(void);
zend_string* format_backtrace_frame(const char *function, const char *file, int lineno);

/* Validation */
memory_snapshot* validate_and_get_snapshot(zend_long id);
zend_bool check_snapshot_limit(void);

/* Memory management */
void* safe_emalloc(size_t size);
void safe_efree(void *ptr);

/* Debug utilities */
void print_zval_info(zval *zv);
void print_hash_table_info(HashTable *ht);

#endif /* MEMORY_UTILS_H */
