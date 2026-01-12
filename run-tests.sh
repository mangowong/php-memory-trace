#!/bin/bash

# Test runner script for PHP Memory Trace Extension

set -e

echo "================================"
echo "PHP Memory Trace - Test Runner"
echo "================================"
echo ""

# Check PHP version
echo "PHP Version:"
php -v
echo ""

# Check if extension is loaded
if php -m | grep -q "memory_trace"; then
    echo "✓ memory_trace extension is loaded"
else
    echo "✗ memory_trace extension is NOT loaded"
    echo "Please install the extension first:"
    echo "  phpize"
    echo "  ./configure --enable-memory-trace"
    echo "  make"
    echo "  sudo make install"
    exit 1
fi

# Check Swoole
if php -m | grep -q "swoole"; then
    echo "✓ swoole extension is loaded"
    HAS_SWOOLE=1
else
    echo "⚠ swoole extension is NOT loaded (Swoole tests will be skipped)"
    HAS_SWOOLE=0
fi

echo ""
echo "Running tests..."
echo ""

# Run tests
if [ $HAS_SWOOLE -eq 1 ]; then
    php run-tests.php -p php tests/*.phpt
else
    php run-tests.php -p php tests/00*.phpt tests/004*.phpt tests/007*.phpt
fi

echo ""
echo "================================"
echo "Test run completed!"
echo "================================"
