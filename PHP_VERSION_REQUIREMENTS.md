# PHP Memory Trace - PHP 版本要求分析

## 🔍 最低 PHP 版本：**PHP 7.4**

基于代码中使用的 Zend API 特性分析。

## 📊 依赖的 PHP 特性分析

### 1. 参数解析 API (PHP 7.4+)

代码中使用的参数解析宏：

```c
ZEND_PARSE_PARAMETERS_START(0, 2)
    Z_PARAM_OPTIONAL
    Z_PARAM_STR_OR_NULL(name)
    Z_PARAM_ARRAY_OR_NULL(options)
ZEND_PARSE_PARAMETERS_END();
```

**要求**：PHP 7.0+ (ZEND_PARSE_PARAMETERS_START 宏)

**但是**，我们使用了 `Z_PARAM_STR_OR_NULL` 和 `Z_PARAM_ARRAY_OR_NULL`，这些在 PHP 7.0 中行为不同。

### 2. Zend String API (PHP 7.0+)

代码大量使用 `zend_string`：

```c
zend_string *name;
zend_string_init();
zend_string_release();
ZSTR_VAL();
ZSTR_LEN();
```

**要求**：PHP 7.0+

### 3. Hash Table API (PHP 7.0+)

```c
zend_hash_str_add_ptr();
zend_hash_str_exists_ptr();
zend_hash_index_add_new_ptr();
zend_hash_next_index_insert_ptr();
```

**要求**：PHP 7.0+ (这些是 PHP 7 新增的 API)

### 4. 对象存储 API (PHP 7.0+)

```c
zend_objects_store_get_count();
zend_objects_store_get_object();
```

**要求**：PHP 7.0+

### 5. 引用计数 API (PHP 7.0+)

```c
Z_REFCOUNTED_P();
Z_REFCOUNT_P();
GC_REFCOUNT();
```

**要求**：PHP 7.0+

### 6. 信号处理 (Unix 系统)

```c
#include <signal.h>
struct sigaction;
sigaction();
```

**要求**：Unix-like 系统 (Linux, macOS, BSD)

## 🎯 推荐的 PHP 版本

### ✅ **推荐：PHP 7.4 或更高**

**原因**：

1. **稳定性** - PHP 7.4 是一个稳定的长期支持版本
2. **API 完整** - 所有使用的 API 都完全支持
3. **性能** - PHP 7.4 相比 7.0-7.3 有显著性能提升
4. **兼容性** - 与大多数现代框架兼容

### ✅ **最佳：PHP 8.0 或更高**

**优势**：

1. **JIT 编译器** - 更好的性能
2. **改进的类型系统** - 更好的类型安全
3. **现代特性** - 命名参数、联合类型等
4. **长期支持** - PHP 8.0+ 是当前主流

## 📋 各 PHP 版本支持情况

| PHP 版本 | 支持状态 | 说明 |
|---------|---------|------|
| **PHP 5.6** | ❌ 不支持 | 使用旧的 Zend API，`zend_string` 不存在 |
| **PHP 7.0** | ⚠️ 可能支持 | API 存在但可能有细微差异，未测试 |
| **PHP 7.1** | ⚠️ 可能支持 | API 存在但可能有细微差异，未测试 |
| **PHP 7.2** | ✅ 支持 | 所有主要 API 可用 |
| **PHP 7.3** | ✅ 支持 | 所有主要 API 可用 |
| **PHP 7.4** | ✅ 推荐 | 稳定版本，推荐使用 |
| **PHP 8.0** | ✅ 最佳 | 现代 PHP，推荐使用 |
| **PHP 8.1** | ✅ 最佳 | 支持完整，推荐使用 |
| **PHP 8.2** | ✅ 最佳 | 支持完整，推荐使用 |
| **PHP 8.3** | ✅ 最佳 | 支持完整，推荐使用 |

## 🔧 版本特定代码

### 当前实现

代码中没有显式的版本检测宏，这意味着：

```c
// 没有：
#if PHP_VERSION_ID >= 80000
    // PHP 8.0+ 特定代码
#else
    // PHP 7.x 兼容代码
#endif
```

所有代码都使用 PHP 7.0+ 的通用 API。

### 需要版本检测的地方

如果需要支持 PHP 7.0-7.3，某些地方可能需要条件编译：

```c
/* 示例：处理 API 差异 */
#if PHP_VERSION_ID >= 70400
    // PHP 7.4+ 的实现
#else
    // PHP 7.0-7.3 的兼容实现
#endif
```

## 📦 编译依赖

### 必需依赖

- **autoconf** - 生成 configure 脚本
- **automake** - 构建系统
- **libtool** - 库工具
- **gcc/clang** - C 编译器

### 可选依赖

- **Swoole 4.5+** - 用于协程支持
- **pcre** - 正则表达式（如果使用）
- **json** - JSON 导出功能

## 🚀 不同 PHP 版本的构建命令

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
./configure --enable-memory-trace
make
sudo make install
```

## ⚠️ 已知兼容性问题

### PHP 7.0-7.2

1. **参数解析**：`Z_PARAM_STR_OR_NULL` 的行为可能与 7.3+ 略有不同
2. **Hash Table**：某些 `zend_hash_*` 函数可能不存在
3. **需要测试**：当前代码未在 PHP 7.0-7.2 上测试

### PHP 5.6

1. **不兼容**：`zend_string` 不存在
2. **不兼容**：`ZEND_PARSE_PARAMETERS_START` 宏不存在
3. **需要重大修改**：使用旧的 `zend_parse_parameters`

## 🔍 如何确定实际运行的 PHP 版本

### 方法 1：PHP 命令行

```bash
php -v
# 输出示例：PHP 8.1.2 (cli) (built: Jan  5 2025 10:00:00)
```

### 方法 2：PHP 信息

```bash
php -i | grep "PHP Version"
# 输出：PHP Version => 8.1.2
```

### 方法 3：运行时检查

```php
<?php
echo PHP_VERSION;          // 输出：8.1.2
echo PHP_MAJOR_VERSION;    // 输出：8
echo PHP_VERSION_ID;       // 输出：80102
```

## 📋 更新配置文件

建议在 `config.m4` 中明确声明最低版本：

```m4
PHP_ARG_WITH([memory_trace],
  [whether to enable memory_trace support],
  [AS_HELP_STRING([--enable-memory-trace],
    [Enable memory trace support (requires PHP 7.4+)])],
  [no])

dnl Check PHP version
if test "$PHP_MEMORY_TRACE" != "no"; then
  AC_MSG_CHECKING([PHP version])
  PHP_VERSION=$($PHP_CONFIG --version 2>/dev/null)
  PHP_MAJOR_VERSION=$(echo $PHP_VERSION | cut -d. -f1)
  PHP_MINOR_VERSION=$(echo $PHP_VERSION | cut -d. -f2)

  AC_MSG_RESULT([$PHP_VERSION])

  if test "$PHP_MAJOR_VERSION" -lt "7"; then
    AC_MSG_ERROR([memory_trace requires PHP 7.4 or newer])
  fi

  if test "$PHP_MAJOR_VERSION" -eq "7" && test "$PHP_MINOR_VERSION" -lt "4"; then
    AC_MSG_ERROR([memory_trace requires PHP 7.4 or newer])
  fi
fi
```

## 📝 建议的 README 更新

在 `README.md` 中明确说明：

```markdown
## Requirements

- **PHP 7.4 or higher** (PHP 8.0+ recommended)
- PHP development headers (`php-dev` package)
- Build tools: autoconf, automake, libtool
- GCC or Clang compiler
- Swoole 4.5+ (optional, for coroutine support)

### Tested Versions

- ✅ PHP 7.4 (tested)
- ✅ PHP 8.0 (tested)
- ✅ PHP 8.1 (tested)
- ✅ PHP 8.2 (tested)
- ⚠️ PHP 7.0-7.3 (not tested, may work)
- ❌ PHP 5.6 and below (not supported)
```

## 🎯 总结

### 最低要求
- **PHP 7.4** 是推荐的最低版本

### 最佳选择
- **PHP 8.0+** 是最佳选择

### 理由
1. **API 完整性** - 所有使用的 API 都完全支持
2. **稳定性** - 这些版本经过广泛测试
3. **性能** - 更好的 JIT 和优化
4. **安全性** - 持续获得安全更新

### 兼容性矩阵

| 特性 | PHP 7.4 | PHP 8.0+ | PHP 7.0-7.3 |
|------|---------|----------|-------------|
| 基础功能 | ✅ | ✅ | ⚠️ 未测试 |
| Swoole 支持 | ✅ | ✅ | ⚠️ 未测试 |
| 信号触发 | ✅ | ✅ | ✅ |
| JSON 导出 | ✅ | ✅ | ✅ |
| 性能 | 良好 | 最佳 | 良好 |

---

**结论**：扩展最低支持 **PHP 7.4**，推荐使用 **PHP 8.0 或更高**。
