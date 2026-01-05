PHP_ARG_WITH([memory_trace],
  [whether to enable memory_trace support],
  [AS_HELP_STRING([--enable-memory-trace],
    [Enable memory trace support])],
  [no])

if test "$PHP_MEMORY_TRACE" != "no"; then
  PHP_NEW_EXTENSION(memory_trace,
    php_memory_trace.c \
    src/snapshot.c \
    src/traverser.c \
    src/analyzer.c \
    src/swoole_adapter.c \
    src/export.c \
    src/utils.c \
    src/async_worker.c,
    $ext_shared)

  PHP_ADD_BUILD_DIR($ext_builddir/src, 1)
fi
