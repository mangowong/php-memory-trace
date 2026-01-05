# PHP Memory Trace Extension - 技术规范文档

## 1. 架构设计

### 1.1 整体架构图

```
┌─────────────────────────────────────────────────────────────┐
│                        PHP 用户空间                            │
├─────────────────────────────────────────────────────────────┤
│  memory_trace_snapshot()                                     │
│  memory_trace_compare()                                      │
│  memory_trace_leaks()                                        │
│  memory_trace_export()                                       │
└─────────────────────────────────────────────────────────────┘
                              ↓
┌─────────────────────────────────────────────────────────────┐
│                      PHP Zend API                            │
├─────────────────────────────────────────────────────────────┤
│  memory_trace.so (扩展)                                      │
│  ┌─────────────────────────────────────────────────────┐   │
│  │  API 接口层                                          │   │
│  │  - PHP 函数注册                                     │   │
│  │  - 参数解析                                         │   │
│  │  - 返回值构造                                       │   │
│  └─────────────────────────────────────────────────────┘   │
│                              ↓                               │
│  ┌─────────────────────────────────────────────────────┐   │
│  │  核心功能层                                          │   │
│  │  - 符号表遍历器                                      │   │
│  │  - 对象分析器                                        │   │
│  │  - 资源追踪器                                        │   │
│  │  - 引用关系分析器                                    │   │
│  └─────────────────────────────────────────────────────┘   │
│                              ↓                               │
│  ┌─────────────────────────────────────────────────────┐   │
│  │  Swoole 协程适配层                                   │   │
│  │  - 协程检测                                          │   │
│  │  - 上下文隔离                                        │   │
│  │  - 安全锁机制                                        │   │
│  └─────────────────────────────────────────────────────┘   │
│                              ↓                               │
│  ┌─────────────────────────────────────────────────────┐   │
│  │  数据管理层                                          │   │
│  │  - 快照存储                                          │   │
│  │  - 内存池                                            │   │
│  │  - 数据导出                                          │   │
│  └─────────────────────────────────────────────────────┘   │
└─────────────────────────────────────────────────────────────┘
                              ↓
┌─────────────────────────────────────────────────────────────┐
│                    Swoole / PHP Runtime                      │
└─────────────────────────────────────────────────────────────┘
```

### 1.2 模块划分

#### 模块列表
```
php_memory_trace/
├── php_memory_trace.h          # 主头文件
├── php_memory_trace.c          # 主文件
├── config.m4                   # 构建配置
├── src/
│   ├── snapshot.c              # 快照管理
│   ├── snapshot.h
│   ├── traverser.c             # 内存遍历器
│   ├── traverser.h
│   ├── analyzer.c              # 分析器
│   ├── analyzer.h
│   ├── swoole_adapter.c        # Swoole 适配
│   ├── swoole_adapter.h
│   ├── export.c                # 数据导出
│   ├── export.h
│   ├── utils.c                 # 工具函数
│   └── utils.h
├── tests/
│   ├── basic.phpt
│   ├── objects.phpt
│   ├── resources.phpt
│   ├── swoole.phpt
│   └── leaks.phpt
└── examples/
    ├── simple_usage.php
    ├── swoole_usage.php
    └── leak_detection.php
```

## 2. 核心数据结构

### 2.1 快照管理

```c
/* 全局快照存储 */
typedef struct _memory_trace_globals {
    HashTable *snapshots;           // 所有快照
    uint32_t next_snapshot_id;      // 下一个快照 ID
    uint32_t max_snapshots;         // 最大快照数量
    uint32_t max_depth;             // 最大遍历深度
    uint32_t max_string_length;     // 最大字符串长度
    zend_bool track_resources;      // 是否追踪资源
    zend_bool swoole_enabled;       // 是否启用 Swoole 支持
    memory_pool *pool;              // 内存池
} memory_trace_globals;

/* 快照结构 */
typedef struct _memory_snapshot {
    uint32_t id;                    // 快照 ID
    time_t timestamp;               // 时间戳
    size_t total_memory;            // 总内存占用
    size_t php_memory;              // PHP 内存占用
    size_t system_memory;           // 系统内存占用

    HashTable *symbol_table;        // 符号表
    HashTable *objects;             // 对象列表
    HashTable *arrays;              // 数组列表
    HashTable *resources;           // 资源列表
    HashTable *strings;             // 字符串列表
    HashTable *call_stack;          // 调用栈

    zend_string *name;              // 快照名称
    zend_string *backtrace;         // 创建时的调用栈
} memory_snapshot;
```

### 2.2 内存条目

```c
/* 通用内存条目 */
typedef struct _memory_item {
    zend_string *name;              // 名称
    zend_uchar type;                // 类型 (IS_STRING, IS_ARRAY, etc.)
    size_t size;                    // 大小（字节）
    uint32_t refcount;              // 引用计数
    void *ptr;                      // 指针地址
    zend_long handle;               // 句柄（资源/对象）
    zend_string *class_name;        // 类名（对象）
    zend_string *filename;          // 定义位置
    int lineno;                     // 行号

    HashTable *children;            // 子项（用于对象属性、数组元素）
    struct _memory_item *parent;    // 父项（用于引用回溯）
} memory_item;
```

### 2.3 Swoole 协程支持

```c
/* 协程快照 */
typedef struct _coroutine_snapshot {
    long cid;                       // 协程 ID
    memory_snapshot *snapshot;      // 协程的内存快照
    zend_string *function;          // 协程入口函数
    time_t start_time;              // 创建时间
    zend_bool is_finished;          // 是否已完成
} coroutine_snapshot;

/* 协程上下文 */
typedef struct _coroutine_context {
    long cid;
    void *context;                  // Swoole 协程上下文
    HashTable *local_variables;     // 协程局部变量
} coroutine_context;
```

### 2.4 遍历上下文

```c
/* 遍历上下文 */
typedef struct _traversal_context {
    int depth;                      // 当前深度
    int max_depth;                  // 最大深度
    size_t total_size;              // 总大小
    uint32_t total_items;           // 总条目数

    HashTable *visited;             // 已访问的指针（防止循环）
    HashTable *result;              // 结果集合

    memory_snapshot *snapshot;      // 所属快照
    zend_bool skip_internal;        // 是否跳过内部类
    zend_bool skip_builtin;         // 是否跳过内置函数

    // 选项
    uint32_t flags;                 // 遍历标志
    #define TRACE_INCLUDE_PROPERTIES  (1<<0)
    #define TRACE_INCLUDE_PRIVATE     (1<<1)
    #define TRACE_INCLUDE_PROTECTED   (1<<2)
    #define TRACE_INCLUDE_STATIC      (1<<3)
} traversal_context;
```

## 3. API 规范

### 3.1 PHP 函数接口

#### 3.1.1 创建快照

```php
/**
 * 创建内存快照
 *
 * @param string|null $name 快照名称
 * @param array $options 选项 {
 *   @var bool $include_symbols 是否包含符号表 (default: true)
 *   @var bool $include_objects 是否包含对象 (default: true)
 *   @var bool $include_resources 是否包含资源 (default: true)
 *   @var int $max_depth 最大遍历深度 (default: 100)
 *   @var bool $capture_backtrace 是否捕获调用栈 (default: true)
 * }
 * @return int|false 快照 ID，失败返回 false
 */
function memory_trace_snapshot(?string $name = null, array $options = []): int|false;
```

**实现要点：**
```c
PHP_FUNCTION(memory_trace_snapshot)
{
    zend_string *name = NULL;
    zval *options = NULL;

    ZEND_PARSE_PARAMETERS_START(0, 2)
        Z_PARAM_OPTIONAL
        Z_PARAM_STR_OR_NULL(name)
        Z_PARAM_ARRAY_OR_NULL(options)
    ZEND_PARSE_PARAMETERS_END();

    // 1. 获取选项
    zend_bool include_symbols = 1;
    zend_bool include_objects = 1;
    zend_bool include_resources = 1;
    zend_long max_depth = 100;
    zend_bool capture_backtrace = 1;

    if (options) {
        // 解析选项数组
    }

    // 2. 创建快照
    memory_snapshot *snapshot = create_snapshot(name);

    // 3. 执行遍历
    if (include_symbols) {
        traverse_symbol_table(snapshot, max_depth);
    }

    if (include_objects) {
        traverse_objects(snapshot, max_depth);
    }

    if (include_resources) {
        traverse_resources(snapshot);
    }

    if (capture_backtrace) {
        snapshot->backtrace = capture_backtrace();
    }

    // 4. 存储快照
    uint32_t id = store_snapshot(snapshot);

    RETURN_LONG(id);
}
```

#### 3.1.2 获取快照信息

```php
/**
 * 获取快照详细信息
 *
 * @param int $id 快照 ID
 * @return array|false 快照信息数组，失败返回 false
 */
function memory_trace_get_snapshot(int $id): array|false;
```

**返回结构：**
```php
[
    'id' => 1,
    'name' => 'before_request',
    'timestamp' => 1672531200,
    'total_memory' => 2097152,  // 字节
    'php_memory' => 1048576,
    'system_memory' => 1048576,
    'statistics' => [
        'objects' => [
            'count' => 150,
            'total_size' => 524288,
            'by_class' => [
                'stdClass' => ['count' => 50, 'size' => 1200],
                'DateTime' => ['count' => 10, 'size' => 560],
            ]
        ],
        'arrays' => [
            'count' => 200,
            'total_size' => 262144,
        ],
        'resources' => [
            'count' => 5,
            'by_type' => [
                'stream' => 3,
                'curl' => 2,
            ]
        ]
    ]
]
```

#### 3.1.3 对比快照

```php
/**
 * 对比两个快照
 *
 * @param int $before_id 之前的快照 ID
 * @param int $after_id 之后的快照 ID
 * @return array|false 对比结果
 */
function memory_trace_compare(int $before_id, int $after_id): array|false;
```

**返回结构：**
```php
[
    'memory_growth' => [
        'total' => 524288,  // 增长的字节数
        'objects' => 327680,
        'arrays' => 196608,
    ],
    'new_items' => [
        'objects' => [
            ['class' => 'MyClass', 'count' => 10, 'size' => 560],
        ],
        'arrays' => [...],
    ],
    'deleted_items' => [...],
    'increased_items' => [
        ['type' => 'object', 'class' => 'stdClass', 'before' => 10, 'after' => 20],
    ],
    'decreased_items' => [...],
]
```

#### 3.1.4 泄漏检测

```php
/**
 * 检测内存泄漏
 *
 * @param int $before_id 开始快照 ID
 * @param int $after_id 结束快照 ID
 * @param array $options 选项 {
 *   @var int $threshold 增长阈值（字节）
 *   @var bool $check_refcount 检查引用计数
 *   @var bool $find_unreachable 查找不可达对象
 * }
 * @return array|false 泄漏报告
 */
function memory_trace_leaks(int $before_id, int $after_id, array $options = []): array|false;
```

**返回结构：**
```php
[
    'potential_leaks' => [
        [
            'type' => 'object',
            'class' => 'MyClass',
            'count' => 100,  // 泄漏的对象数量
            'total_size' => 56000,
            'refcount' => 1,  // 引用计数（可能泄漏）
            'location' => [
                'file' => '/path/to/file.php',
                'line' => 42,
                'function' => 'createObject',
            ],
            'backtrace' => [...],
        ]
    ],
    'summary' => [
        'leaked_objects' => 150,
        'leaked_memory' => 1048576,
        'suspicious_refs' => 50,
    ]
]
```

#### 3.1.5 Swoole 协程支持

```php
/**
 * 获取协程内存快照
 *
 * @param int|null $cid 协程 ID，null 表示当前协程
 * @return int|false 快照 ID
 */
function memory_trace_coroutine_snapshot(?int $cid = null): int|false;

/**
 * 获取所有协程信息
 *
 * @return array 协程信息列表
 */
function memory_trace_coroutine_info(): array;
// 返回: [
//     ['cid' => 1, 'status' => 'running', 'memory' => 1024, 'elapsed' => 100],
//     ['cid' => 2, 'status' => 'waiting', 'memory' => 2048, 'elapsed' => 50],
// ]
```

### 3.2 INI 配置选项

```ini
[MemoryTrace]
; 启用扩展
memory_trace.enabled=1

; 最大快照数量
memory_trace.max_snapshots=10

; 默认最大遍历深度
memory_trace.max_depth=100

; 最大字符串长度（截断）
memory_trace.max_string_length=256

; 是否追踪资源
memory_trace.track_resources=1

; 是否启用 Swoole 协程支持
memory_trace.swoole_coroutine_enabled=1

; 快照自动清理（0=禁用，>0=秒数）
memory_trace.auto_cleanup=0

; 是否在请求结束时自动清理
memory_trace.auto_cleanup_on_shutdown=0

; 调试模式
memory_trace.debug=0
```

## 4. 核心算法

### 4.1 内存遍历算法

#### 4.1.1 符号表遍历

```c
/* 遍历符号表 */
static void traverse_symbol_table(memory_snapshot *snapshot, int max_depth)
{
    traversal_context ctx;
    init_traversal_context(&ctx, snapshot, max_depth);

    // 获取全局符号表
    HashTable *symbol_table = zend_rebuild_symbol_table();
    if (!symbol_table) {
        return;
    }

    // 遍历每个符号
    zval *zv;
    zend_string *key;

    ZEND_HASH_FOREACH_STR_KEY_VAL(symbol_table, key, zv) {
        if (key) {
            memory_item *item = create_memory_item_from_zval(zv, key, &ctx);
            if (item) {
                zend_hash_add_new_ptr(snapshot->symbol_table, key, item);
            }
        }
    } ZEND_HASH_FOREACH_END();

    free_traversal_context(&ctx);
}
```

#### 4.1.2 对象遍历

```c
/* 遍历所有对象 */
static void traverse_objects(memory_snapshot *snapshot, int max_depth)
{
    traversal_context ctx;
    init_traversal_context(&ctx, snapshot, max_depth);

    // 遍历对象存储
    uint32_t count = zend_objects_store_get_count();

    for (uint32_t i = 1; i <= count; i++) {
        zend_object *obj = zend_objects_store_get_object(i);

        if (!obj || obj->ce->type == ZEND_INTERNAL_CLASS) {
            continue; // 跳过内部类
        }

        memory_item *item = traverse_object(obj, &ctx);
        if (item) {
            zend_hash_index_add_new_ptr(snapshot->objects, i, item);
        }
    }

    free_traversal_context(&ctx);
}

/* 遍历单个对象 */
static memory_item* traverse_object(zend_object *obj, traversal_context *ctx)
{
    // 检查循环引用
    if (is_visited(ctx, obj)) {
        return NULL;
    }
    mark_visited(ctx, obj);

    // 创建对象条目
    memory_item *item = create_memory_item();
    item->type = IS_OBJECT;
    item->ptr = obj;
    item->handle = obj->handle;
    item->class_name = obj->ce->name;
    item->refcount = GC_REFCOUNT(obj);
    item->size = calculate_object_size(obj);

    // 遍历属性
    if (ctx->depth < ctx->max_depth) {
        ctx->depth++;
        item->children = traverse_properties(obj, ctx);
        ctx->depth--;
    }

    return item;
}

/* 计算对象大小 */
static size_t calculate_object_size(zend_object *obj)
{
    size_t size = sizeof(zend_object);

    // 加上属性大小
    size += obj->properties ? zend_array_size(obj->properties) : 0;

    // 加上自定义属性
    if (obj->properties) {
        zval *prop;
        ZEND_HASH_FOREACH_VAL(obj->properties, prop) {
            size += calculate_zval_size(prop);
        } ZEND_HASH_FOREACH_END();
    }

    return size;
}
```

#### 4.1.3 数组遍历

```c
/* 遍历数组 */
static void traverse_array(HashTable *ht, memory_item *item, traversal_context *ctx)
{
    if (!ht || is_visited(ctx, ht)) {
        return;
    }
    mark_visited(ctx, ht);

    item->children = zend_new_array(zend_hash_num_elements(ht));

    zval *zv;
    ZEND_HASH_FOREACH_VAL(ht, zv) {
        memory_item *child = create_memory_item_from_zval(zv, NULL, ctx);

        if (child) {
            zend_hash_next_index_insert_ptr(item->children, child);
            item->size += child->size;
        }
    } ZEND_HASH_FOREACH_END();
}
```

#### 4.1.4 循环引用检测

```c
/* 访问标记机制 */
static void mark_visited(traversal_context *ctx, void *ptr)
{
    // 使用指针地址作为 key
    char key[sizeof(void*)];
    memcpy(key, &ptr, sizeof(void*));
    zend_hash_str_add_ptr(ctx->visited, key, sizeof(void*), ptr);
}

static zend_bool is_visited(traversal_context *ctx, void *ptr)
{
    char key[sizeof(void*)];
    memcpy(key, &ptr, sizeof(void*));
    return zend_hash_str_exists_ptr(ctx->visited, key, sizeof(void*)) != 0;
}
```

### 4.2 泄漏检测算法

#### 4.2.1 引用计数分析

```c
/* 分析引用计数异常 */
static void analyze_refcount_anomalies(memory_snapshot *before,
                                       memory_snapshot *after,
                                       HashTable *leaks)
{
    // 对比两个快照中的对象
    zend_string *key;
    zval *item_before, *item_after;

    ZEND_HASH_FOREACH_STR_KEY_VAL(after->objects, key, item_after) {
        memory_item *after_item = (memory_item*)Z_PTR_P(item_after);

        // 检查是否是新增对象
        item_before = zend_hash_str_find_ptr(before->objects, ZSTR_VAL(key), ZSTR_LEN(key));
        if (!item_before) {
            // 新增对象，检查引用计数
            if (after_item->refcount > 1) {
                // 可能的泄漏
                add_to_leaks(leaks, after_item, "high_refcount");
            }
        } else {
            // 已存在对象，检查引用计数增长
            memory_item *before_item = (memory_item*)Z_PTR_P(item_before);
            if (after_item->refcount > before_item->refcount) {
                add_to_leaks(leaks, after_item, "refcount_increased");
            }
        }
    } ZEND_HASH_FOREACH_END();
}
```

#### 4.2.2 不可达对象检测

```c
/* 查找不可达对象 */
static void find_unreachable_objects(memory_snapshot *snapshot, HashTable *unreachable)
{
    HashTable *reachable = zend_new_array(zend_hash_num_elements(snapshot->objects));

    // 从符号表开始，标记所有可达对象
    mark_reachable_from_symbol_table(snapshot, reachable);

    // 遍历所有对象，找出未被标记的
    zval *item;
    ZEND_HASH_FOREACH_PTR(snapshot->objects, item) {
        memory_item *obj_item = (memory_item*)Z_PTR_P(item);

        if (!zend_hash_exists_ptr(reachable, obj_item->ptr)) {
            // 不可达对象
            zend_hash_add_new_ptr(unreachable, obj_item->ptr, obj_item);
        }
    } ZEND_HASH_FOREACH_END();

    zend_hash_destroy(reachable);
}

static void mark_reachable_from_symbol_table(memory_snapshot *snapshot,
                                             HashTable *reachable)
{
    // 递归标记从符号表可达的所有对象
    zval *item;
    ZEND_HASH_FOREACH_PTR(snapshot->symbol_table, item) {
        mark_reachable_recursive((memory_item*)Z_PTR_P(item), reachable);
    } ZEND_HASH_FOREACH_END();
}
```

#### 4.2.3 增长分析

```c
/* 分析内存增长 */
static void analyze_memory_growth(memory_snapshot *before,
                                  memory_snapshot *after,
                                  HashTable *growth)
{
    // 统计各类对象的增长
    growth_by_class(before, after, growth);
    growth_by_type(before, after, growth);
}

static void growth_by_class(memory_snapshot *before,
                            memory_snapshot *after,
                            HashTable *growth)
{
    HashTable *class_stats = zend_new_array(8);

    // 统计 after 中每个类的数量
    zval *item;
    ZEND_HASH_FOREACH_PTR(after->objects, item) {
        memory_item *obj = (memory_item*)Z_PTR_P(item);
        const char *class_name = ZSTR_VAL(obj->class_name);

        zval *count = zend_hash_str_find_indirect(class_stats,
                                                  class_name,
                                                  strlen(class_name));
        if (count) {
            Z_LVAL_P(count)++;
        } else {
            zval new_count;
            ZVAL_LONG(&new_count, 1);
            zend_hash_str_add_new(class_stats, class_name, strlen(class_name), &new_count);
        }
    } ZEND_HASH_FOREACH_END();

    // 与 before 对比
    // ... (实现对比逻辑)
}
```

### 4.3 Swoole 协程适配

#### 4.3.1 协程检测

```c
/* 检测 Swoole 扩展 */
static zend_bool is_swoole_loaded(void)
{
    return zend_hash_str_exists(&module_registry, "swoole",
                               sizeof("swoole") - 1);
}

/* 检测是否在协程中 */
static zend_bool is_in_coroutine(void)
{
    if (!is_swoole_loaded()) {
        return 0;
    }

    // 调用 swoole_coroutine::getcid()
    zval function_name, retval;
    ZVAL_STRING(&function_name, "swoole_coroutine::getcid");

    call_user_function_ex(CG(function_table), NULL, &function_name,
                         &retval, 0, NULL, 0, NULL);

    zval_ptr_dtor(&function_name);

    zend_bool in_coro = (Z_TYPE(retval) == IS_LONG && Z_LVAL(retval) > 0);
    zval_ptr_dtor(&retval);

    return in_coro;
}
```

#### 4.3.2 协程上下文隔离

```c
/* 获取当前协程 ID */
static long get_current_cid(void)
{
    zval function_name, retval;
    ZVAL_STRING(&function_name, "swoole_coroutine::getcid");

    call_user_function(CG(function_table), NULL, &function_name, &retval, 0, NULL);

    zval_ptr_dtor(&function_name);

    long cid = (Z_TYPE(retval) == IS_LONG) ? Z_LVAL(retval) : -1;
    zval_ptr_dtor(&retval);

    return cid;
}

/* 遍历协程变量 */
static void traverse_coroutine_locals(long cid, memory_snapshot *snapshot)
{
    // 获取协程上下文
    zval function_name, retval;
    zval params[1];

    ZVAL_STRING(&function_name, "swoole_coroutine::getContext");
    ZVAL_LONG(&params[0], cid);

    call_user_function(CG(function_table), NULL, &function_name,
                      &retval, 1, params);

    zval_ptr_dtor(&function_name);
    zval_ptr_dtor(&params[0]);

    if (Z_TYPE(retval) == IS_OBJECT) {
        // 遍历协程上下文中的变量
        traverse_context_object(&retval, snapshot);
    }

    zval_ptr_dtor(&retval);
}
```

#### 4.3.3 协程安全机制

```c
/* 协程安全的快照 */
static void safe_snapshot_create(memory_snapshot *snapshot)
{
#ifdef HAVE_SWOOLE
    if (is_in_coroutine()) {
        // 使用 Swoole 的锁机制
        swoole_coroutine_lock lock;

        // 在遍历过程中禁止协程切换
        swoole_coroutine_lock(&lock);

        // 执行快照
        create_snapshot_internal(snapshot);

        swoole_coroutine_unlock(&lock);
    } else {
        create_snapshot_internal(snapshot);
    }
#else
    create_snapshot_internal(snapshot);
#endif
}
```

## 5. 性能优化策略

### 5.1 内存池实现

```c
#define MEMORY_POOL_BLOCK_SIZE (64 * 1024)  // 64KB 块

typedef struct _memory_pool_block {
    void *ptr;
    size_t used;
    size_t size;
    struct _memory_pool_block *next;
} memory_pool_block;

typedef struct _memory_pool {
    memory_pool_block *blocks;
    memory_pool_block *current;
    size_t total_allocated;
} memory_pool;

static void* pool_alloc(memory_pool *pool, size_t size)
{
    if (pool->current->used + size > pool->current->size) {
        // 分配新块
        memory_pool_block *block = emalloc(sizeof(memory_pool_block));
        block->size = (size > MEMORY_POOL_BLOCK_SIZE) ?
                      size : MEMORY_POOL_BLOCK_SIZE;
        block->ptr = emalloc(block->size);
        block->used = 0;
        block->next = NULL;

        pool->current->next = block;
        pool->current = block;
    }

    void *ptr = (char*)pool->current->ptr + pool->current->used;
    pool->current->used += size;
    pool->total_allocated += size;

    return ptr;
}

static void pool_free(memory_pool *pool)
{
    memory_pool_block *block = pool->blocks;
    while (block) {
        memory_pool_block *next = block->next;
        efree(block->ptr);
        efree(block);
        block = next;
    }
    pool->blocks = NULL;
    pool->current = NULL;
}
```

### 5.2 延迟计算

```c
/* 延迟计算详细信息 */
typedef struct _lazy_snapshot {
    memory_snapshot snapshot;

    zend_bool details_computed;
    HashTable *detailed_objects;
    HashTable *detailed_arrays;
} lazy_snapshot;

static void compute_details_on_demand(lazy_snapshot *lazy)
{
    if (lazy->details_computed) {
        return;
    }

    // 按需计算详细信息
    lazy->detailed_objects = compute_detailed_objects(&lazy->snapshot);
    lazy->detailed_arrays = compute_detailed_arrays(&lazy->snapshot);

    lazy->details_computed = 1;
}
```

### 5.3 增量处理

```c
/* 分批处理 */
#define BATCH_SIZE 1000

static void process_in_batches(HashTable *ht,
                               void (*processor)(zval*, void*),
                               void *data)
{
    int i = 0;
    zval *zv;

    ZEND_HASH_FOREACH_PTR(ht, zv) {
        processor(zv, data);

        if (++i >= BATCH_SIZE) {
            i = 0;
            // 让出控制权
#ifdef HAVE_SWOOLE
            if (is_in_coroutine()) {
                swoole_coroutine_yield();
            }
#endif
        }
    } ZEND_HASH_FOREACH_END();
}
```

## 6. 测试策略

### 6.1 单元测试

```php
--TEST--
Memory Trace: Basic snapshot creation
--FILE--
<?php
$id1 = memory_trace_snapshot('before');
var_dump($id1);

$data = memory_trace_get_snapshot($id1);
var_dump($data['name']);

$id2 = memory_trace_snapshot('after');
var_dump($id2);

$diff = memory_trace_compare($id1, $id2);
var_dump(isset($diff['memory_growth']));

?>
--EXPECTF--
int(1)
string(6) "before"
int(2)
bool(true)
```

### 6.2 对象泄漏测试

```php
--TEST--
Memory Trace: Object leak detection
--FILE--
<?php
class MyClass {
    public $data;
}

$id1 = memory_trace_snapshot('before');

// 创建一些对象
$objects = [];
for ($i = 0; $i < 100; $i++) {
    $objects[] = new MyClass();
}

$id2 = memory_trace_snapshot('after');

$leaks = memory_trace_leaks($id1, $id2);
var_dump($leaks['potential_leaks'][0]['class']);
var_dump($leaks['potential_leaks'][0]['count'] >= 100);

?>
--EXPECTF--
string(7) "MyClass"
bool(true)
```

### 6.3 Swoole 协程测试

```php
--TEST--
Memory Trace: Swoole coroutine support
--SKIPIF--
<?php if (!extension_loaded('swoole')) die('skip swoole extension not loaded'); ?>
--FILE--
<?php
Co\run(function () {
    $cid = Co::getCid();
    $id = memory_trace_coroutine_snapshot($cid);
    var_dump($id > 0);

    $info = memory_trace_coroutine_info();
    var_dump(count($info) >= 1);
});

?>
--EXPECTF--
bool(true)
bool(true)
```

## 7. 安全考虑

### 7.1 输入验证

```c
/* 验证快照 ID */
static memory_snapshot* validate_and_get_snapshot(zend_long id)
{
    if (id <= 0) {
        php_error_docref(NULL, E_WARNING, "Invalid snapshot ID: " ZEND_LONG_FMT, id);
        return NULL;
    }

    memory_snapshot *snapshot = zend_hash_index_find_ptr(MEMORY_TRACE_G(snapshots), id);
    if (!snapshot) {
        php_error_docref(NULL, E_WARNING, "Snapshot not found: " ZEND_LONG_FMT, id);
        return NULL;
    }

    return snapshot;
}

/* 验证深度限制 */
static void validate_depth_limit(zend_long depth)
{
    if (depth < 0 || depth > MEMORY_TRACE_G(max_depth)) {
        php_error_docref(NULL, E_WARNING,
                        "Depth limit out of range, using default: %d",
                        MEMORY_TRACE_G(max_depth));
    }
}
```

### 7.2 资源限制

```c
/* 检查快照数量限制 */
static zend_bool check_snapshot_limit(void)
{
    if (MEMORY_TRACE_G(max_snapshots) > 0 &&
        zend_hash_num_elements(MEMORY_TRACE_G(snapshots)) >=
        MEMORY_TRACE_G(max_snapshots)) {
        php_error_docref(NULL, E_WARNING,
                        "Maximum snapshot limit reached: %d",
                        MEMORY_TRACE_G(max_snapshots));
        return 0;
    }
    return 1;
}
```

### 7.3 内存安全

```c
/* 安全的字符串截断 */
static zend_string* safe_string_truncate(zend_string *str, size_t max_len)
{
    if (ZSTR_LEN(str) <= max_len) {
        zend_string_addref(str);
        return str;
    }

    zend_string *truncated = zend_string_alloc(max_len, 0);
    memcpy(ZSTR_VAL(truncated), ZSTR_VAL(str), max_len);
    ZSTR_VAL(truncated)[max_len] = '\0';

    return truncated;
}

/* 防止段错误 */
static void safe_dereference(zval *zv)
{
    if (!zv) {
        return;
    }

    // 检查类型有效性
    if (Z_TYPE_P(zv) < IS_UNDEF || Z_TYPE_P(zv) > IS_PTR) {
        php_error_docref(NULL, E_WARNING, "Invalid zval type detected");
        return;
    }

    // 继续处理...
}
```

## 8. 文档规范

### 8.1 PHPDoc 注释

```php
/**
 * Create a memory snapshot
 *
 * Creates a snapshot of the current memory state, including all variables,
 * objects, arrays, and resources in the current scope.
 *
 * @param string|null $name Optional name for the snapshot
 * @param array $options Options for snapshot creation {
 *   @var bool $include_symbols Include symbol table (default: true)
 *   @var bool $include_objects Include all objects (default: true)
 *   @var bool $include_resources Include all resources (default: true)
 *   @var int $max_depth Maximum traversal depth (default: 100)
 *   @var bool $capture_backtrace Capture call stack (default: true)
 * }
 *
 * @return int|false Snapshot ID on success, false on failure
 *
 * @example
 * $id = memory_trace_snapshot('before_operation');
 * // ... perform operations ...
 * $after_id = memory_trace_snapshot('after_operation');
 * $diff = memory_trace_compare($id, $after_id);
 */
function memory_trace_snapshot(?string $name = null, array $options = []): int|false;
```

### 8.2 C 代码注释

```c
/**
 * Traverse symbol table and collect memory information
 *
 * This function iterates through the global symbol table and creates
 * memory_item entries for each variable found.
 *
 * @param snapshot The snapshot to store collected information
 * @param max_depth Maximum recursion depth for nested structures
 *
 * @return void
 *
 * @note This function may allocate significant memory for large symbol tables
 * @warning Not safe to call from multiple threads concurrently
 */
static void traverse_symbol_table(memory_snapshot *snapshot, int max_depth);
```

## 9. 开发工具

### 9.1 调试宏

```c
#ifdef MEMORY_TRACE_DEBUG
#define TRACE_DEBUG(fmt, ...) \
    php_error_docref(NULL, E_NOTICE, "[MemoryTrace] " fmt, ##__VA_ARGS__)
#define TRACE_ERROR(fmt, ...) \
    php_error_docref(NULL, E_WARNING, "[MemoryTrace ERROR] " fmt, ##__VA_ARGS__)
#else
#define TRACE_DEBUG(fmt, ...) do {} while(0)
#define TRACE_ERROR(fmt, ...) \
    php_error_docref(NULL, E_WARNING, "[MemoryTrace] " fmt, ##__VA_ARGS__)
#endif

/* 性能测量 */
#ifdef MEMORY_TRACE_BENCHMARK
#define BENCHMARK_START() \
    double _benchmark_start = microtime(true)

#define BENCHMARK_END(label) \
    do { \
        double _benchmark_end = microtime(true); \
        TRACE_DEBUG("%s took %.6f seconds", label, \
                   _benchmark_end - _benchmark_start); \
    } while(0)
#else
#define BENCHMARK_START() do {} while(0)
#define BENCHMARK_END(label) do {} while(0)
#endif
```

### 9.2 内存泄漏检测

```c
/* 自身内存泄漏检测 */
#ifdef MEMORY_TRACE_SELF_CHECK
static void self_memory_check(void)
{
    static size_t baseline = 0;
    static zend_bool initialized = 0;

    size_t current = zend_memory_usage(0);

    if (!initialized) {
        baseline = current;
        initialized = 1;
    } else if (current > baseline) {
        size_t leaked = current - baseline;
        TRACE_ERROR("Potential internal leak: %zu bytes (baseline: %zu, current: %zu)",
                   leaked, baseline, current);
    }
}
#endif
```

## 10. 版本兼容性

### 10.1 PHP 版本检测

```c
/* PHP 版本兼容宏 */
#if PHP_VERSION_ID >= 80000
    #define ZSTR_RELEASE(zstr) zend_string_release(zstr)
#else
    #define ZSTR_RELEASE(zstr) zend_string_release((zstr))
#endif

/* API 差异处理 */
static void php_memory_trace_zval_ptr_dtor(zval *zv)
{
#if PHP_VERSION_ID >= 80000
    zval_ptr_dtor(zv);
#else
    zval_ptr_dtor(zv);
#endif
}
```

### 10.2 条件编译

```c
#ifdef HAVE_SWOOLE
    // Swoole 相关代码
#else
    // 不支持 Swoole 时的替代实现
#endif

#ifdef ZTS
    // 线程安全相关代码
    TSRMLS_FETCH();
#endif
```

---

**文档版本**: 1.0
**最后更新**: 2024-01-05
**维护者**: PHP Memory Trace Development Team
