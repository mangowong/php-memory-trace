# Installation Guide

## Prerequisites

- PHP 7.4 or higher (PHP 8.0+ recommended)
- PHP development headers (`php-dev` package)
- Build tools: `autoconf`, `automake`, `libtool`
- GCC or Clang compiler
- Swoole 4.5+ (optional, for coroutine support)

## Installation Steps

### 1. Install Prerequisites

**Ubuntu/Debian:**
```bash
sudo apt-get update
sudo apt-get install php-dev php-pear build-essential libtool autoconf automake
```

**CentOS/RHEL:**
```bash
sudo yum install php-devel php-pear gcc make autoconf automake libtool
```

**macOS:**
```bash
brew install php autoconf automake libtool
```

### 2. Build the Extension

```bash
# Clone the repository
git clone https://github.com/mangowong/php-memory-trace.git
cd php-memory-trace

# Prepare build environment
phpize

# Configure
./configure --enable-memory-trace

# Build
make

# Install (requires root privileges)
sudo make install
```

### 3. Configure PHP

Add the extension to your PHP configuration:

**Option 1: System-wide (recommended for development)**
```bash
echo "extension=memory_trace.so" | sudo tee -a /etc/php/8.1/cli/php.ini
# Adjust path based on your PHP installation
```

**Option 2: Per-directory**
```bash
echo "extension=memory_trace.so" > /path/to/your/project/memory_trace.ini
```

**Option 3: Command line**
```bash
php -d extension=memory_trace.so your_script.php
```

### 4. Verify Installation

```bash
# Check if extension is loaded
php -m | grep memory_trace

# View extension info
php --ri memory_trace

# Test basic functionality
php -r "var_dump(function_exists('memory_trace_snapshot'));"
```

Expected output:
```
memory_trace

memory_trace

memory_trace support => enabled
Version => 1.0.0-dev
...
bool(true)
```

## Configuration

Edit your `php.ini` to configure the extension:

```ini
[memory_trace]
; Enable the extension
memory_trace.enabled=1

; Maximum number of snapshots to keep in memory (default: 10)
memory_trace.max_snapshots=10

; Default maximum traversal depth (default: 100)
memory_trace.max_depth=100

; Maximum string length to capture in bytes (default: 256)
memory_trace.max_string_length=256

; Track resources like files and connections (default: 1)
memory_trace.track_resources=1

; Enable Swoole coroutine support (default: 1)
memory_trace.swoole_coroutine_enabled=1

; Enable debug output (default: 0)
memory_trace.debug=0
```

## Building for Different PHP Versions

### PHP 7.4
```bash
phpize74
./configure --with-php-config=/usr/bin/php-config74
make
sudo make install
```

### PHP 8.0
```bash
phpize80
./configure --with-php-config=/usr/bin/php-config80
make
sudo make install
```

### PHP 8.1+
```bash
phpize
./configure --with-php-config=/usr/bin/php-config
make
sudo make install
```

## Troubleshooting

### Extension not loading

**Problem:** `php -m` doesn't show `memory_trace`

**Solutions:**
1. Check extension file exists:
   ```bash
   php -i | grep extension_dir
   ls -la $(php-config --extension-dir)/memory_trace.so
   ```

2. Check PHP error log:
   ```bash
   php -i | grep error_log
   tail -f /path/to/error.log
   ```

3. Verify dependencies:
   ```bash
   php -i | grep PHP Version
   ldconfig -p | grep php
   ```

### Compilation errors

**Problem:** `make` fails with errors

**Solutions:**
1. Install PHP development headers:
   ```bash
   sudo apt-get install php-dev  # Ubuntu/Debian
   sudo yum install php-devel    # CentOS/RHEL
   ```

2. Check PHP version compatibility:
   ```bash
   php -v
   # Must be PHP 7.4 or higher
   ```

3. Clean and rebuild:
   ```bash
   phpize --clean
   phpize
   ./configure --enable-memory-trace
   make clean
   make
   ```

### Swoole issues

**Problem:** Swoole functions not working

**Solutions:**
1. Verify Swoole is loaded:
   ```bash
   php -m | grep swoole
   ```

2. Install Swoole if needed:
   ```bash
   pecl install swoole
   ```

3. Check Swoole version:
   ```bash
   php --ri swoole
   # Must be 4.5 or higher
   ```

### Segmentation faults

**Problem:** Script crashes with segfault

**Solutions:**
1. Reduce `max_depth`:
   ```ini
   memory_trace.max_depth=50
   ```

2. Disable debugging:
   ```ini
   memory_trace.debug=0
   ```

3. Check for conflicts:
   ```bash
   php -m | grep -E "xdebug|blackfire|tideways"
   # Disable other profiling extensions
   ```

4. Run with debug info:
   ```bash
   gdb --args php your_script.php
   (gdb) run
   (gdb) bt  # Get backtrace
   ```

## Development Setup

For development and testing:

```bash
# Clone repository
git clone https://github.com/mangowong/php-memory-trace.git
cd php-memory-trace

# Setup build environment
phpize
./configure --enable-memory-trace --enable-debug
make

# Run tests
make test
# Or
./run-tests.sh

# Install locally (without system-wide)
php -d extension=modules/memory_trace.so your_script.php
```

## Uninstallation

To remove the extension:

```bash
# Remove extension file
sudo rm $(php-config --extension-dir)/memory_trace.so

# Remove from php.ini
sudo editor /etc/php/8.1/cli/php.ini
# Delete line: extension=memory_trace.so

# Verify
php -m | grep memory_trace  # Should show nothing
```

## Next Steps

After installation:

1. Read the [README.md](README.md) for usage examples
2. Check [examples/](examples/) directory for code samples
3. Run the test suite to verify functionality
4. Configure php.ini settings for your environment

## Support

- **Issues**: [GitHub Issues](https://github.com/mangowong/php-memory-trace/issues)
- **Documentation**: [README.md](README.md)
- **Examples**: [examples/](examples/)
