#ifdef HAVE_CONFIG_H
#include "config.h"
#endif

#include "php.h"
#include "php_memory_trace.h"
#include "snapshot.h"
#include "traverser.h"
#include "analyzer.h"
#include "export.h"
#include "swoole_adapter.h"
#include "utils.h"

#include <signal.h>
#include <unistd.h>
#include <sys/types.h>
#include <sys/time.h>
#include <time.h>

/* Signal handler - sets flag only, returns immediately */
void memory_trace_signal_handler(int sig)
{
    /* Only set flag, don't do any work */
    MEMORY_TRACE_G(snapshot_requested) = 1;
}

/* Async snapshot worker - does the actual work */
void memory_trace_async_worker(void)
{
    /* Create snapshot with automatic naming */
    char name[128];
    struct timeval tv;
    gettimeofday(&tv, NULL);
    snprintf(name, sizeof(name), "auto_%ld", tv.tv_sec);

    zend_string *snapshot_name = zend_string_init(name, strlen(name), 0);
    memory_snapshot *snapshot = create_snapshot(snapshot_name);
    zend_string_release(snapshot_name);

    if (!snapshot) {
        TRACE_ERROR("Failed to create snapshot in async worker");
        MEMORY_TRACE_G(snapshot_requested) = 0;
        return;
    }

    TRACE_DEBUG("Async worker: creating snapshot %u", snapshot->id);

    /* Capture with coroutine-safe traversal */
    zend_bool in_coroutine = is_in_coroutine();

    if (in_coroutine) {
        TRACE_DEBUG("Async worker: in coroutine, using safe traversal");
    }

    /* Capture symbols */
    if (!snapshot_capture_symbols(snapshot, MEMORY_TRACE_G(max_depth))) {
        TRACE_ERROR("Failed to capture symbols");
    }

    /* Capture objects - process-level, not coroutine-specific */
    if (!snapshot_capture_objects(snapshot, MEMORY_TRACE_G(max_depth))) {
        TRACE_ERROR("Failed to capture objects");
    }

    /* Capture resources */
    if (!snapshot_capture_resources(snapshot)) {
        TRACE_ERROR("Failed to capture resources");
    }

    /* Store snapshot */
    uint32_t id = store_snapshot(snapshot);

    TRACE_DEBUG("Async worker: snapshot %u created successfully", id);

    /* Save to file if directory configured */
    if (MEMORY_TRACE_G(snapshot_dir)) {
        char filepath[512];
        snprintf(filepath, sizeof(filepath), "%s/snapshot_%u.json",
                MEMORY_TRACE_G(snapshot_dir), id);

        /* Export and save */
        zend_string *json_data = export_snapshot_json(snapshot);
        if (json_data) {
            FILE *fp = fopen(filepath, "w");
            if (fp) {
                fwrite(ZSTR_VAL(json_data), 1, ZSTR_LEN(json_data), fp);
                fclose(fp);
                TRACE_DEBUG("Snapshot saved to %s", filepath);
            } else {
                TRACE_ERROR("Failed to open %s for writing", filepath);
            }
            zend_string_release(json_data);
        }
    }

    MEMORY_TRACE_G(snapshot_requested) = 0;
}

/* Process async snapshot - called during request shutdown */
int memory_trace_process_async_snapshot(void)
{
    if (!MEMORY_TRACE_G(snapshot_requested)) {
        return 0;
    }

    TRACE_DEBUG("Processing async snapshot request");

    /* Check memory threshold */
    if (MEMORY_TRACE_G(auto_snapshot_on_threshold) && MEMORY_TRACE_G(memory_threshold) > 0) {
        size_t current_memory = zend_memory_usage(0);

        if (current_memory < MEMORY_TRACE_G(memory_threshold)) {
            TRACE_DEBUG("Memory %zu below threshold %zu, skipping snapshot",
                       current_memory, MEMORY_TRACE_G(memory_threshold));
            MEMORY_TRACE_G(snapshot_requested) = 0;
            return 0;
        }
    }

    /* Execute snapshot */
    zend_try {
        memory_trace_async_worker();
    } zend_catch {
        TRACE_ERROR("Exception during async snapshot");
        MEMORY_TRACE_G(snapshot_requested) = 0;
        zend_bailout();
    } zend_end_try();

    return 1;
}

/* Check if async snapshot should be triggered based on interval */
int memory_trace_check_interval_snapshot(void)
{
    static time_t last_snapshot_time = 0;
    time_t current_time = time(NULL);

    if (MEMORY_TRACE_G(auto_snapshot_interval) <= 0) {
        return 0;
    }

    if (current_time - last_snapshot_time >= MEMORY_TRACE_G(auto_snapshot_interval)) {
        last_snapshot_time = current_time;
        MEMORY_TRACE_G(snapshot_requested) = 1;
        return 1;
    }

    return 0;
}

/* Setup signal handler */
int memory_trace_setup_signal_handler(void)
{
    if (!MEMORY_TRACE_G(signal_trigger)) {
        return 0;
    }

#ifdef HAVE_SWOOLE
    /* Don't use signals in Swoole context - it has its own mechanism */
    if (is_swoole_loaded() && is_in_coroutine()) {
        TRACE_DEBUG("Swoole detected, skipping signal handler setup");
        return 0;
    }
#endif

    struct sigaction sa;
    sigemptyset(&sa.sa_mask);
    sa.sa_handler = memory_trace_signal_handler;
    sa.sa_flags = SA_RESTART;

    if (sigaction(MEMORY_TRACE_G(snapshot_signal), &sa, NULL) < 0) {
        TRACE_ERROR("Failed to setup signal handler for signal %d",
                   MEMORY_TRACE_G(snapshot_signal));
        return 0;
    }

    TRACE_DEBUG("Signal handler setup for signal %d (SIGUSR%d)",
               MEMORY_TRACE_G(snapshot_signal),
               MEMORY_TRACE_G(snapshot_signal) == 10 ? 1 : 2);

    MEMORY_TRACE_G(master_pid) = getpid();

    return 1;
}

/* Cleanup signal handler */
void memory_trace_cleanup_signal_handler(void)
{
    if (!MEMORY_TRACE_G(signal_trigger)) {
        return;
    }

    struct sigaction sa;
    sigemptyset(&sa.sa_mask);
    sa.sa_handler = SIG_DFL;
    sa.sa_flags = 0;

    sigaction(MEMORY_TRACE_G(snapshot_signal), &sa, NULL);

    TRACE_DEBUG("Signal handler cleaned up");
}
