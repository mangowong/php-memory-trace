# PHP Memory Trace Extension - 开发计划

## 项目概述

开发一个 PHP 扩展，用于分析进程的 PHP 内存快照数据结构，类似于 [php-meminfo](https://github.com/Wordi/php-meminfo)，同时支持 Swoole 协程模式运行，主要用于分析和定位进程内存泄漏。

## 核心目标

1. **内存快照生成**: 捕获当前进程的完整内存状态
2. **数据结构分析**: 分析 PHP 变量、对象、资源等的内存占用
3. **Swoole 协程支持**: 兼容 Swoole 协程环境，避免协程切换冲突
4. **泄漏检测**: 对比多个快照，识别内存泄漏点
5. **性能优化**: 最小化对生产环境性能的影响

## 开发阶段

### 第一阶段：基础架构搭建 (Week 1-2)

#### 1.1 扩展骨架构建
- [ ] 使用 `ext_skel` 生成扩展骨架
- [ ] 配置 `config.m4` 构建脚本
- [ ] 实现基础的 `MINIT`、`MSHUTDOWN`、`RINIT`、`RSHUTDOWN` 钩子

#### 1.2 核心数据结构设计
```c
// 内存快照信息结构
typedef struct _memory_snapshot {
    uint32_t snapshot_id;
    time_t timestamp;
    size_t total_memory;
    HashTable *variables;       // 变量列表
    HashTable *objects;         // 对象列表
    HashTable *resources;       // 资源列表
    HashTable *arrays;          // 数组列表
    HashTable *call_stack;      // 调用栈
} memory_snapshot;

// 内存条目结构
typedef struct _memory_item {
    zend_string *name;
    zend_uchar type;
    size_t size;
    uint32_t refcount;
    zend_long handle;
    void *ptr;
} memory_item;
```

#### 1.3 Swoole 兼容性检测
- [ ] 检测 Swoole 扩展是否加载
- [ ] 检测当前是否在协程环境
- [ ] 实现协程安全的内存访问机制

### 第二阶段：内存遍历核心功能 (Week 3-4)

#### 2.1 符号表遍历
```c
// 遍历全局符号表
void traverse_symbol_table(HashTable *symbol_table, memory_snapshot *snapshot);

// 遍历超全局变量
void traverse_superglobals(memory_snapshot *snapshot);
```

#### 2.2 对象遍历机制
- [ ] 实现 `zend_objects_store` 遍历
- [ ] 获取对象类名、属性、方法
- [ ] 计算对象实际内存占用
- [ ] 处理循环引用

#### 2.3 资源类型识别
- [ ] 识别常见资源类型（文件、数据库连接、socket等）
- [ ] 记录资源创建位置（调用栈）
- [ ] 追踪资源生命周期

#### 2.4 数组深度遍历
- [ ] 递归遍历多维数组
- [ ] 设置递归深度限制（防止栈溢出）
- [ ] 处理自引用数组

### 第三阶段：Swoole 协程支持 (Week 5-6)

#### 3.1 协程上下文隔离
```c
// 协程相关的内存快照
typedef struct _coroutine_memory_snapshot {
    long coroutine_id;
    memory_snapshot *snapshot;
} coroutine_memory_snapshot;

// 获取当前协程 ID
long get_current_coroutine_id(void);

// 遍历所有协程的内存
void traverse_all_coroutines(HashTable *snapshots);
```

#### 3.2 协程安全机制
- [ ] 使用 `swoole_coroutine_context()` 获取协程上下文
- [ ] 避免在遍历过程中触发协程切换
- [ ] 使用内存池减少频繁分配

#### 3.3 协程泄漏检测
- [ ] 检测僵尸协程
- [ ] 分析协程内存占用
- [ ] 追踪协程创建和销毁

### 第四阶段：内存泄漏分析 (Week 7-8)

#### 4.1 快照对比功能
```c
// 对比两个快照
HashTable* compare_snapshots(memory_snapshot *snapshot1,
                             memory_snapshot *snapshot2);

// 识别增长的内存
HashTable* find_memory_growth(HashTable *comparison);
```

#### 4.2 引用链追踪
- [ ] 实现引用回溯算法
- [ ] 生成变量引用树
- [ ] 识别"孤岛"对象（无法访问但仍占用内存）

#### 4.3 热点分析
- [ ] 统计相同类实例数量
- [ ] 识别异常大的变量
- [ ] 分析资源持有情况

### 第五阶段：API 接口设计 (Week 9)

#### 5.1 PHP 函数接口
```php
// 创建内存快照
function memory_trace_snapshot(string $name = null): int|false;

// 获取快照信息
function memory_trace_get_snapshot(int $id): array|false;

// 对比两个快照
function memory_trace_compare(int $id1, int $id2): array|false;

// 获取内存泄漏报告
function memory_trace_leaks(int $before_id, int $after_id): array|false;

// 导出快照数据
function memory_trace_export(int $id, string $format = 'json'): string|false;

// 清理快照
function memory_trace_clear(int $id = null): bool;

// Swoole 协程相关
function memory_trace_coroutine_snapshot(int $coroutine_id = null): int|false;

function memory_trace_coroutine_info(): array;
```

#### 5.2 配置选项 (php.ini)
```ini
memory_trace.enabled=1
memory_trace.max_snapshots=10
memory_trace.max_depth=100
memory_trace.max_string_length=256
memory_trace.track_resources=1
memory_trace.swoole_coroutine_enabled=1
```

### 第六阶段：性能优化 (Week 10)

#### 6.1 性能优化策略
- [ ] 延迟计算（按需计算详细信息）
- [ ] 内存池技术（减少 malloc/free）
- [ ] 增量遍历（分批次处理）
- [ ] 缓存机制（避免重复计算）

#### 6.2 降低生产环境影响
- [ ] 异步快照生成
- [ ] 采样模式（不每次都完整遍历）
- [ ] 内存阈值触发（只分析超过阈值的）

### 第七阶段：测试与文档 (Week 11-12)

#### 7.1 单元测试
```php
// 测试用例覆盖
- 基础类型遍历测试
- 对象遍历测试
- 循环引用处理测试
- 资源追踪测试
- Swoole 协程测试
- 泄漏检测测试
```

#### 7.2 集成测试
- [ ] Swoole HTTP Server 集成测试
- [ ] 长时间运行测试
- [ ] 内存泄漏模拟测试

#### 7.3 文档编写
- [ ] README.md（安装、使用示例）
- [ ] API 文档
- [ ] 故障排查指南
- [ ] 性能调优建议

## 技术要点

### 1. Zend API 核心知识

#### 1.1 内存管理
```c
// Zend 内存分配
void *emalloc(size_t size);
void *erealloc(void *ptr, size_t size);
void efree(void *ptr);

// 持久化内存（跨请求）
void *pemalloc(size_t size, int persistent);
void *perealloc(void *ptr, size_t size, int persistent);
void pefree(void *ptr, int persistent);
```

#### 1.2 数据结构访问
```c
// 访问全局符号表
zend_compiler_globals *compiler_globals;
zend_executor_globals *executor_globals;

// 遍历 HashTable
ZEND_HASH_FOREACH_PTR(ht, ptr) {
    // 处理每个元素
} ZEND_HASH_FOREACH_END();

// zval 操作
zval *zv;
ZVAL_LONG(zv, 42);
ZVAL_STRING(zv, "hello");

// 获取类型
zend_uchar type = Z_TYPE_P(zv);

// 获取引用计数
uint32_t refcount = Z_REFCOUNTED_P(zv) ? Z_REFCOUNT_P(zv) : 1;
```

### 2. Swoole 协程集成

#### 2.1 协程检测
```c
// 检测是否在协程环境
static int is_in_coroutine(void) {
    return zend_hash_str_exists(CG(function_table), "swoole_coroutine_exists",
                               sizeof("swoole_coroutine_exists") - 1);
}

// 获取当前协程 ID
static long get_current_cid(void) {
    zval *cid;
    zval function_name;
    zval params[1] = {0};
    zval retval;

    ZVAL_STRING(&function_name, "swoole_coroutine::getcid");
    call_user_function(CG(function_table), NULL, &function_name, &retval, 0, params);
    zval_ptr_dtor(&function_name);

    if (Z_TYPE(retval) == IS_LONG) {
        return Z_LVAL(retval);
    }
    return -1;
}
```

#### 2.2 协程上下文保护
```c
// 使用 Swoole 的协程 API
#ifdef HAVE_SWOOLE
#include "swoole_coroutine_api.h"
#endif

// 安全遍历 - 禁止协程切换
void safe_traverse(void) {
#ifdef HAVE_SWOOLE
    swoole_coroutine_t *coroutine = swoole_coroutine_get_current();
    if (coroutine) {
        // 增加计数，防止协程切换
        coroutine->defer_task_count++;
    }
#endif

    // 执行遍历逻辑

#ifdef HAVE_SWOOLE
    if (coroutine) {
        coroutine->defer_task_count--;
    }
#endif
}
```

### 3. 内存大小计算

#### 3.1 精确计算
```c
// 计算 zval 占用内存
static size_t calculate_zval_size(zval *zv) {
    size_t size = sizeof(zval);

    if (Z_TYPE_P(zv) == IS_STRING) {
        size += Z_STRLEN_P(zv) + 1; // +1 for null terminator
    } else if (Z_TYPE_P(zv) == IS_ARRAY) {
        size += calculate_array_size(Z_ARRVAL_P(zv));
    } else if (Z_TYPE_P(zv) == IS_OBJECT) {
        size += calculate_object_size(Z_OBJ_P(zv));
    }
    // ... 其他类型

    return size;
}

// 计算数组大小
static size_t calculate_array_size(HashTable *ht) {
    size_t size = sizeof(HashTable);
    size += ht->nTableSize * sizeof(Bucket);

    zval *zv;
    ZEND_HASH_FOREACH_VAL(ht, zv) {
        size += calculate_zval_size(zv);
    } ZEND_HASH_FOREACH_END();

    return size;
}
```

### 4. 循环引用检测

```c
// 使用访问标记避免无限循环
typedef struct _traversal_context {
    HashTable *visited;  // 已访问的指针地址
    int depth;
    int max_depth;
} traversal_context;

static void traverse_with_cycle_check(zval *zv, traversal_context *ctx) {
    // 检查深度
    if (ctx->depth > ctx->max_depth) {
        return;
    }

    // 检查是否已访问
    void *ptr = Z_COUNTED_P(zv);
    if (zend_hash_str_exists_ptr(ctx->visited, (char*)&ptr, sizeof(void*))) {
        return; // 循环引用
    }

    // 标记为已访问
    zend_hash_str_add_ptr(ctx->visited, (char*)&ptr, sizeof(void*), ptr);

    ctx->depth++;
    // 实际遍历逻辑...
    ctx->depth--;
}
```

### 5. 泄漏检测算法

```c
// 引用计数分析
static void analyze_refcount_leaks(memory_snapshot *snapshot) {
    zval *item;
    ZEND_HASH_FOREACH_PTR(snapshot->objects, item) {
        zend_object *obj = Z_OBJ_P(item);

        // 检查 refcount 是否异常
        uint32_t refcount = GC_REFCOUNT(obj);

        // 如果 refcount 大于预期，可能存在泄漏
        // 需要追踪所有引用来源
    } ZEND_HASH_FOREACH_END();
}

// 根引用分析（找出从全局可达的变量）
static void find_root_references(memory_snapshot *snapshot) {
    // 从符号表开始，标记所有可达对象
    // 未被标记的对象即为泄漏候选
}
```

### 6. 性能优化技巧

#### 6.1 增量处理
```c
// 分块处理大量数据
#define BATCH_SIZE 1000

static void process_in_batches(HashTable *ht) {
    int i = 0;
    zval *zv;

    ZEND_HASH_FOREACH_PTR(ht, zv) {
        process_item(zv);

        if (++i >= BATCH_SIZE) {
            i = 0;
            // 让出控制权，允许协程切换
#ifdef HAVE_SWOOLE
            swoole_coroutine_yield();
#endif
        }
    } ZEND_HASH_FOREACH_END();
}
```

#### 6.2 内存池
```c
// 简单内存池实现
typedef struct _memory_pool {
    void *chunks;
    size_t chunk_size;
    size_t used;
} memory_pool;

static void* pool_alloc(memory_pool *pool, size_t size) {
    if (pool->used + size > pool->chunk_size) {
        // 分配新块
        pool->chunks = erealloc(pool->chunks, pool->chunk_size * 2);
        pool->chunk_size *= 2;
    }

    void *ptr = (char*)pool->chunks + pool->used;
    pool->used += size;
    return ptr;
}
```

### 7. 调试与故障排查

#### 7.1 调试宏
```c
#ifdef DEBUG_MEMORY_TRACE
#define TRACE_MSG(fmt, ...) \
    php_error_docref(NULL, E_NOTICE, "[MemoryTrace] " fmt, ##__VA_ARGS__)
#else
#define TRACE_MSG(fmt, ...) do {} while(0)
#endif
```

#### 7.2 内存泄漏自检
```c
// 确保扩展自身不泄漏
static void self_check(void) {
    // 在请求前后记录内存使用
    static size_t last_memory = 0;

    size_t current_memory = zend_memory_usage(0);
    if (last_memory > 0 && current_memory > last_memory) {
        TRACE_MSG("Possible internal leak: %zu -> %zu",
                  last_memory, current_memory);
    }
    last_memory = current_memory;
}
```

## 依赖关系

### 必需依赖
- PHP 7.4+ 或 PHP 8.0+ (推荐 8.1+)
- Zend API
- 构建工具: autoconf, automake, libtool

### 可选依赖
- Swoole 扩展 4.5+ (协程支持)
- json 扩展 (数据导出)
- pcre 扩展 (模式匹配)

## 兼容性考虑

### PHP 版本兼容
```c
// 使用版本宏处理 API 差异
#if PHP_VERSION_ID >= 80000
    // PHP 8.0+ 特定代码
#else
    // PHP 7.x 兼容代码
#endif
```

### 线程安全
```c
// ZTS (Zend Thread Safety) 支持
#ifdef ZTS
    void ***tsrm_ls;
    TSRMLS_FETCH();
    // 使用 TSRMLS_C/TSRMLS_CC 传递
#endif
```

## 安全考虑

1. **内存访问安全**
   - 空指针检查
   - 边界检查
   - 防止段错误

2. **资源限制**
   - 最大快照数量限制
   - 递归深度限制
   - 字符串截断长度

3. **权限控制**
   - 只在生产环境启用时添加密码保护
   - 敏感信息脱敏（如密码、密钥）

## 发布计划

### Alpha 版本 (Week 8)
- 基础快照功能
- 简单的内存分析
- 文档完善

### Beta 版本 (Week 10)
- Swoole 协程支持
- 泄漏检测功能
- 性能优化

### 稳定版 (Week 12)
- 完整测试覆盖
- 生产环境验证
- 性能基准测试

## 参考资源

- [PHP Internals Book](https://www.phpinternalsbook.com/)
- [Zend Engine API](https://www.zend.com/)
- [php-meminfo 源码](https://github.com/Wordi/php-meminfo)
- [Swoole Internals](https://github.com/swoole/swoole-src)
- [Xdebug Profiler](https://xdebug.org/docs/profiler)

## 项目里程碑

- [x] 项目初始化
- [ ] Week 2: 完成基础架构
- [ ] Week 4: 完成核心遍历功能
- [ ] Week 6: 完成 Swoole 协程支持
- [ ] Week 8: 完成泄漏检测
- [ ] Week 10: 完成 API 设计
- [ ] Week 12: Alpha 版本发布
- [ ] Week 14: Beta 版本发布
- [ ] Week 16: 稳定版发布
