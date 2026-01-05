PHP_ARG_WITH([memory_trace],
  [whether to enable memory_trace support],
  [AS_HELP_STRING([--enable-memory-trace],
    [Enable memory trace support (requires PHP 7.4+)])],
  [no])

if test "$PHP_MEMORY_TRACE" != "no"; then
  dnl Check PHP version
  AC_MSG_CHECKING([PHP version])

  PHP_VERSION=$($PHP_CONFIG --version 2>/dev/null)
  PHP_MAJOR_VERSION=$(echo $PHP_VERSION | cut -d. -f1)
  PHP_MINOR_VERSION=$(echo $PHP_VERSION | cut -d. -f2)

  AC_MSG_RESULT([$PHP_VERSION])

  if test "$PHP_MAJOR_VERSION" -lt "7"; then
    AC_MSG_ERROR([memory_trace extension requires PHP 7.4 or newer])
  fi

  if test "$PHP_MAJOR_VERSION" -eq "7" && test "$PHP_MINOR_VERSION" -lt "4"; then
    AC_MSG_ERROR([memory_trace extension requires PHP 7.4 or newer])
  fi

  AC_MSG_WARN([Using PHP $PHP_VERSION - PHP 8.0+ is recommended])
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
