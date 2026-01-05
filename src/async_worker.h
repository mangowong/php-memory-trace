#ifndef MEMORY_ASYNC_WORKER_H
#define MEMORY_ASYNC_WORKER_H

#include "php_memory_trace.h"

/* Signal handler setup */
int memory_trace_setup_signal_handler(void);
void memory_trace_cleanup_signal_handler(void);

/* Async processing */
void memory_trace_async_worker(void);
int memory_trace_process_async_snapshot(void);
int memory_trace_check_interval_snapshot(void);

#endif /* MEMORY_ASYNC_WORKER_H */
