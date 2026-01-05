#ifndef PHP_MEMORY_TRACE_H
#define PHP_MEMORY_TRACE_H

#ifdef HAVE_CONFIG_H
#include "config.h"
#endif

#include "php.h"
#include "php_ini.h"
#include "ext/standard/info.h"
#include "zend_extensions.h"

extern zend_module_entry memory_trace_module_entry;
#define phpext_memory_trace_ptr &memory_trace_module_entry

#define PHP_MEMORY_TRACE_VERSION "1.0.0-dev"

#ifdef PHP_WIN32
#   define PHP_MEMORY_TRACE_API __declspec(dllexport)
#elif defined(__GNUC__) && __GNUC__ >= 4
#   define PHP_MEMORY_TRACE_API __attribute__((visibility("default")))
#else
#   define PHP_MEMORY_TRACE_API
#endif

#ifdef ZTS
#include "TSRM.h"
#endif

/* Core data structures */
#include "src/snapshot.h"
#include "src/traverser.h"
#include "src/analyzer.h"
#include "src/swoole_adapter.h"
#include "src/export.h"
#include "src/utils.h"

/* Global variables */
ZEND_BEGIN_MODULE_GLOBALS(memory_trace)
    HashTable *snapshots;
    uint32_t next_snapshot_id;
    uint32_t max_snapshots;
    uint32_t max_depth;
    uint32_t max_string_length;
    zend_bool track_resources;
    zend_bool swoole_enabled;
    zend_bool enabled;
    zend_bool debug;
ZEND_END_MODULE_GLOBALS(memory_trace)

ZEND_EXTERN_MODULE_GLOBALS(memory_trace)

#ifdef ZTS
#define MEMORY_TRACE_G(v) TSRMG(memory_trace_globals_id, zend_memory_trace_globals *, v)
#else
#define MEMORY_TRACE_G(v) (memory_trace_globals.v)
#endif

/* Utility macros */
#define TRACE_DEBUG(fmt, ...) \
    if (MEMORY_TRACE_G(debug)) { \
        php_error_docref(NULL, E_NOTICE, "[MemoryTrace] " fmt, ##__VA_ARGS__); \
    }

#define TRACE_ERROR(fmt, ...) \
    php_error_docref(NULL, E_WARNING, "[MemoryTrace ERROR] " fmt, ##__VA_ARGS__)

#endif /* PHP_MEMORY_TRACE_H */
