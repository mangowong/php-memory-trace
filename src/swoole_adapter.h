#ifndef MEMORY_SWOOLE_ADAPTER_H
#define MEMORY_SWOOLE_ADAPTER_H

#include "php_memory_trace.h"
#include "snapshot.h"

/* Swoole detection */
zend_bool is_swoole_loaded(void);
zend_bool is_in_coroutine(void);
long get_current_cid(void);

/* Coroutine operations */
HashTable* get_all_coroutines(void);
memory_snapshot* create_coroutine_snapshot(long cid);
void traverse_coroutine_locals(long cid, memory_snapshot *snapshot);

/* Coroutine safety */
void lock_coroutine_context(void);
void unlock_coroutine_context(void);

#endif /* MEMORY_SWOOLE_ADAPTER_H */
