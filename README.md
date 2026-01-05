# PHP Memory Trace

[![License](https://img.shields.io/badge/license-MIT-blue.svg)](LICENSE)
[![PHP Version](https://img.shields.io/badge/php-%3E%3D7.3-brightgreen.svg)](https://php.net)
[![Swoole](https://img.shields.io/badge/swoole-%3E%3D4.4-orange.svg)](https://www.swoole.com)

A powerful PHP extension for analyzing memory usage and detecting memory leaks in PHP applications, with full support for Swoole coroutine environments.

## Features

- **Memory Snapshots**: Capture complete memory state at any point in time
- **Detailed Analysis**: Analyze variables, objects, arrays, and resources
- **Leak Detection**: Identify memory leaks by comparing snapshots
- **Swoole Support**: Full compatibility with Swoole coroutine environments
- **Performance Optimized**: Minimal impact on production performance
- **Flexible Export**: Export data in JSON, PHP, or serialized formats

## Requirements

- **PHP 7.3 or higher** (PHP 8.0+ recommended)
- GCC or Clang compiler
- Swoole 4.4+ (optional, for coroutine support)

## Installation

### From Source

```bash
# Clone the repository
git clone https://github.com/mangowong/php-memory-trace.git
cd php-memory-trace

# Prepare build environment
phpize

# Configure and build
./configure --enable-memory-trace
make

# Install (requires root privileges)
sudo make install

# Add extension to php.ini
echo "extension=memory_trace.so" | sudo tee -a /etc/php/8.1/cli/php.ini
```

### Verify Installation

```bash
php -m | grep memory_trace
php --ri memory_trace
```

## Configuration

Add these options to your `php.ini`:

```ini
[memory_trace]
; Enable the extension
memory_trace.enabled=1

; Maximum number of snapshots to keep in memory
memory_trace.max_snapshots=10

; Default maximum traversal depth
memory_trace.max_depth=100

; Maximum string length to capture (bytes)
memory_trace.max_string_length=256

; Track resources (files, connections, etc.)
memory_trace.track_resources=1

; Enable Swoole coroutine support
memory_trace.swoole_coroutine_enabled=1

; Debug mode
memory_trace.debug=0
```

## Usage

### Basic Memory Snapshot

```php
<?php
// Create a snapshot before operations
$before = memory_trace_snapshot('before');

// Perform operations
$data = [];
for ($i = 0; $i < 1000; $i++) {
    $data[] = new stdClass();
}

// Create a snapshot after operations
$after = memory_trace_snapshot('after');

// Compare snapshots
$diff = memory_trace_compare($before, $after);
echo "Memory growth: " . $diff['memory_growth']['total'] . " bytes\n";

// Clean up
memory_trace_clear($before);
memory_trace_clear($after);
?>
```

### Detecting Memory Leaks

```php
<?php
$before = memory_trace_snapshot('start');

// Your application code
function processData() {
    static $cache = [];
    for ($i = 0; $i < 100; $i++) {
        $obj = new stdClass();
        $obj->data = "Item $i";
        $cache[] = $obj;
    }
}

// Run multiple times
for ($i = 0; $i < 10; $i++) {
    processData();
}

$after = memory_trace_snapshot('end');

// Detect leaks
$leaks = memory_trace_leaks($before, $after);
if (!empty($leaks['potential_leaks'])) {
    echo "Potential memory leaks detected:\n";
    foreach ($leaks['potential_leaks'] as $leak) {
        echo "- {$leak['class']}: {$leak['count']} instances\n";
    }
}
?>
```

### Swoole Coroutine Support

```php
<?php
use Swoole\Coroutine as Co;

Co\run(function() {
    // Get current coroutine ID
    $cid = Co::getCid();

    // Create snapshot for this coroutine
    $sid = memory_trace_coroutine_snapshot($cid);

    // Create some data
    $data = array_fill(0, 100, new stdClass());

    // Another snapshot
    $sid2 = memory_trace_coroutine_snapshot($cid);

    // Compare
    $diff = memory_trace_compare($sid, $sid2);
    echo "Coroutine memory growth: " . $diff['memory_growth']['total'] . " bytes\n";

    // Get info about all coroutines
    $info = memory_trace_coroutine_info();
    foreach ($info as $coro) {
        echo "Coroutine {$coro['cid']}: {$coro['memory']} bytes\n";
    }
});
?>
```

### Exporting Data

```php
<?php
$sid = memory_trace_snapshot('export_me');

// Export as JSON
$json = memory_trace_export($sid, 'json');
file_put_contents('snapshot.json', $json);

// Export as PHP array
$php = memory_trace_export($sid, 'php');
file_put_contents('snapshot.php', $php);
?>
```

## API Reference

### Functions

#### `memory_trace_snapshot(?string $name = null, array $options = []): int|false`

Creates a memory snapshot.

**Parameters:**
- `$name`: Optional name for the snapshot
- `$options`: Array of options
  - `include_symbols`: Include symbol table (default: true)
  - `include_objects`: Include objects (default: true)
  - `include_resources`: Include resources (default: true)
  - `max_depth`: Maximum traversal depth (default: 100)

**Returns:** Snapshot ID or false on failure

---

#### `memory_trace_get_snapshot(int $id): array|false`

Gets snapshot information.

**Returns:** Array with snapshot details or false on failure

---

#### `memory_trace_compare(int $before_id, int $after_id): array|false`

Compares two snapshots.

**Returns:** Array with comparison results including:
- `memory_growth`: Total and type-specific growth
- `new_items`: Items created between snapshots
- `deleted_items`: Items removed between snapshots
- `increased_items`: Items with increased count
- `decreased_items`: Items with decreased count

---

#### `memory_trace_leaks(int $before_id, int $after_id, array $options = []): array|false`

Detects memory leaks by comparing snapshots.

**Returns:** Array with leak information including:
- `potential_leaks`: Array of potential leak details
- `summary`: Summary statistics

---

#### `memory_trace_export(int $id, string $format = 'json'): string|false`

Exports snapshot data.

**Parameters:**
- `$format`: Export format ('json', 'php', 'serialized')

**Returns:** Exported data string or false on failure

---

#### `memory_trace_clear(int $id = null): bool`

Clears snapshot(s). If ID is null, clears all snapshots.

---

#### `memory_trace_coroutine_snapshot(?int $cid = null): int|false`

Creates a memory snapshot for a coroutine.

**Parameters:**
- `$cid`: Coroutine ID (null for current coroutine)

**Returns:** Snapshot ID or false on failure

---

#### `memory_trace_coroutine_info(): array`

Gets information about all coroutines.

**Returns:** Array of coroutine information

## Examples

See the `examples/` directory for more examples:

- `simple_usage.php`: Basic usage examples
- `swoole_usage.php`: Swoole coroutine examples
- `leak_detection.php`: Memory leak detection scenarios

## Performance Considerations

1. **Snapshot Overhead**: Creating snapshots has performance overhead, especially for large memory structures
2. **Max Snapshots**: Limit the number of snapshots stored in memory
3. **Depth Limit**: Adjust `max_depth` to balance detail vs. performance
4. **Production Use**: Use sparingly in production; consider sampling strategies

## Troubleshooting

### Extension not loading

```bash
# Check if extension is loaded
php -m | grep memory_trace

# Check PHP errors
php -i | grep memory_trace
```

### Segmentation faults

- Ensure you're using a compatible PHP version
- Check for conflicts with other debugging extensions (xdebug, etc.)
- Reduce `max_depth` to prevent stack overflow

### Swoole issues

- Verify Swoole extension is loaded before memory_trace
- Check Swoole version compatibility (>= 4.5)

## Development

See [DEVELOPMENT_PLAN.md](DEVELOPMENT_PLAN.md) for detailed development roadmap and [TECHNICAL_SPECS.md](TECHNICAL_SPECS.md) for technical specifications.

## Contributing

Contributions are welcome! Please:

1. Fork the repository
2. Create a feature branch
3. Add tests for new functionality
4. Ensure all tests pass
5. Submit a pull request

## Testing

```bash
# Run tests
make test

# Run specific test
make test TESTS=tests/basic.phpt
```

## Benchmarks

Based on testing with 10,000 objects:

- Snapshot creation: ~50ms
- Memory overhead: ~5MB per snapshot
- Comparison operation: ~20ms

*Benchmarks vary based on complexity of data structures*

## License

This project is licensed under the MIT License - see the [LICENSE](LICENSE) file for details.

## Credits

- Inspired by [php-meminfo](https://github.com/Wordi/php-meminfo)
- Built with Zend API
- Special support for [Swoole](https://www.swoole.com)

## Support

- **Issues**: [GitHub Issues](https://github.com/mangowong/php-memory-trace/issues)
- **Documentation**: [GitHub Wiki](https://github.com/mangowong/php-memory-trace/wiki)
- **Discussions**: [GitHub Discussions](https://github.com/mangowong/php-memory-trace/discussions)

## Links

- [PHP Documentation](https://www.php.net/docs.php)
- [Zend Engine API](https://www.zend.com/)
- [Swoole Documentation](https://www.swoole.com/docs/)
- [PHP Internals Book](https://www.phpinternalsbook.com/)
