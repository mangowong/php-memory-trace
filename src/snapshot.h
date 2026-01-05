#ifndef MEMORY_SNAPSHOT_H
#define MEMORY_SNAPSHOT_H

#include "php_memory_trace.h"

/* Forward declarations */
typedef struct _memory_item memory_item;
typedef struct _traversal_context traversal_context;

/* Memory snapshot structure */
typedef struct _memory_snapshot {
    uint32_t id;
    time_t timestamp;
    size_t total_memory;
    size_t php_memory;
    size_t system_memory;

    HashTable *symbol_table;
    HashTable *objects;
    HashTable *arrays;
    HashTable *resources;
    HashTable *strings;
    HashTable *call_stack;

    zend_string *name;
    zend_string *backtrace;

    zend_bool is_valid;
} memory_snapshot;

/* Memory item structure */
struct _memory_item {
    zend_string *name;
    zend_uchar type;
    size_t size;
    uint32_t refcount;
    void *ptr;
    zend_long handle;
    zend_string *class_name;
    zend_string *filename;
    int lineno;

    HashTable *children;
    struct _memory_item *parent;
};

/* Coroutine snapshot for Swoole */
typedef struct _coroutine_snapshot {
    long cid;
    memory_snapshot *snapshot;
    zend_string *function;
    time_t start_time;
    zend_bool is_finished;
} coroutine_snapshot;

/* Function prototypes */

/* Snapshot lifecycle */
memory_snapshot* create_snapshot(zend_string *name);
void free_snapshot(memory_snapshot *snapshot);
uint32_t store_snapshot(memory_snapshot *snapshot);
memory_snapshot* get_snapshot(uint32_t id);
void clear_snapshot(uint32_t id);
void clear_all_snapshots(void);

/* Snapshot operations */
zend_bool snapshot_capture_symbols(memory_snapshot *snapshot, int max_depth);
zend_bool snapshot_capture_objects(memory_snapshot *snapshot, int max_depth);
zend_bool snapshot_capture_resources(memory_snapshot *snapshot);
zend_bool snapshot_capture_arrays(memory_snapshot *snapshot, int max_depth);

/* Snapshot info array */
void snapshot_to_array(memory_snapshot *snapshot, zval *return_value);

#endif /* MEMORY_SNAPSHOT_H */
