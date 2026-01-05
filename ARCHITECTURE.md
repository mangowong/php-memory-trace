# PHP Memory Trace - 零侵入架构设计

## 🎯 设计目标

### 核心原则
1. **零业务侵入** - 不需要修改业务代码
2. **异步执行** - 不阻塞业务流程
3. **进程级分析** - 分析整个进程内存，而非单个协程
4. **Swoole 兼容** - 在协程环境下安全运行，不破坏协程调度

## 📐 新架构设计

### 1. 触发方式（零侵入）

#### 方式 A: 信号触发（推荐生产环境）
```bash
# 发送信号到进程，触发快照
kill -USR1 $(pgrep -f "php your_worker.php")
```

**优势**：
- ✅ 完全零侵入
- ✅ 不影响业务性能
- ✅ 可远程触发
- ✅ 适合长期运行的服务

#### 方式 B: 内存阈值自动触发
```ini
memory_trace.auto_snapshot_on_threshold=1
memory_trace.memory_threshold=500M
```

**优势**：
- ✅ 自动监控
- ✅ 及时发现泄漏
- ✅ 无需人工干预

#### 方式 C: 定时快照（监控模式）
```ini
memory_trace.auto_snapshot_interval=3600  # 每小时
```

**优势**：
- ✅ 长期监控
- ✅ 趋势分析
- ✅ 泄漏预警

### 2. 异步执行架构

```
┌─────────────────────────────────────────────────────────┐
│                    业务代码 (PHP)                         │
│                    $app->run();                           │
└─────────────────────────────────────────────────────────┘
                          ↓
                    (收到信号 SIGUSR1)
                          ↓
┌─────────────────────────────────────────────────────────┐
│              信号处理器 (非阻塞)                           │
│  - 标记需要快照                                          │
│  - 立即返回 (不阻塞业务)                                  │
└─────────────────────────────────────────────────────────┘
                          ↓
┌─────────────────────────────────────────────────────────┐
│          后台 Worker (异步执行)                           │
│  - 在请求间隙执行                                         │
│  - 或使用 Swoole Task Worker                             │
│  - 分片处理避免超时                                       │
└─────────────────────────────────────────────────────────┘
                          ↓
┌─────────────────────────────────────────────────────────┐
│               内存快照 & 分析                              │
│  - 深度遍历内存结构                                       │
│  - 对比历史快照                                          │
│  - 生成泄漏报告                                          │
└─────────────────────────────────────────────────────────┘
                          ↓
┌─────────────────────────────────────────────────────────┐
│               结果持久化                                   │
│  - 写入日志文件                                          │
│  - 发送到监控系统                                         │
│  - 触发告警                                              │
└─────────────────────────────────────────────────────────┘
```

### 3. Swoole 兼容策略

#### 问题分析
```php
// ❌ 原实现问题
function traverse_memory() {
    foreach ($objects as $obj) {
        // 如果这里触发协程切换，会导致数据不一致
        analyze_object($obj);
    }
}
```

#### 解决方案：协程锁定

```c
/* 协程安全遍历 */
static void safe_traverse_with_lock() {
#ifdef HAVE_SWOOLE
    if (is_in_coroutine()) {
        // 1. 获取当前协程
        swoole_coroutine_t *coroutine = swoole_coroutine_get_current();

        // 2. 标记为不可抢占
        coroutine->flags |= SWOOLE_COROUTINE_FLAG_NON_PREEMPTIVE;

        // 3. 执行遍历
        traverse_memory_internal();

        // 4. 恢复可抢占
        coroutine->flags &= ~SWOOLE_COROUTINE_FLAG_NON_PREEMPTIVE;
    } else {
        traverse_memory_internal();
    }
#else
    traverse_memory_internal();
#endif
}
```

### 4. 进程级分析（不是协程级）

#### 原理解释

```
PHP 进程内存布局:
┌──────────────────────────────────────────────┐
│  全局符号表 (EG(symbol_table))               │
│  - 超全局变量                                 │
│  - 全局变量                                   │
└──────────────────────────────────────────────┘
┌──────────────────────────────────────────────┐
│  常量池 (EG(zend_constants))                │
└──────────────────────────────────────────────┘
┌──────────────────────────────────────────────┐
│  对象存储 (zend_objects_store)               │
│  - 所有创建的对象（包括所有协程的）            │
│  - 这是进程级别的！                           │
└──────────────────────────────────────────────┘
┌──────────────────────────────────────────────┐
│  Swoole 协程上下文池                          │
│  - 每个协程的局部变量                         │
│  - 协程栈                                     │
└──────────────────────────────────────────────┘
```

**关键点**：对象存储在 `zend_objects_store` 中是**进程级别**的，所有协程共享！

#### 正确的分析方式

```c
/* 遍历进程中所有对象（包括所有协程创建的） */
static void traverse_process_objects() {
    // 1. 遍历全局对象存储
    zend_objects_store *store = &EG(objects_store);

    for (uint32_t i = 1; i <= store->top; i++) {
        zend_object *obj = store->object_buckets[i];

        if (obj && !obj->ce->type == ZEND_INTERNAL_CLASS) {
            // 2. 分析对象
            analyze_object(obj);

            // 3. 记录对象所属协程（如果有）
            if (is_in_coroutine()) {
                long cid = get_current_cid();
                record_object_coroutine(obj, cid);
            }
        }
    }
}
```

## 🔄 新 API 设计

### 方式 1: 信号触发（零侵入）

```bash
# 终端 1: 启动服务
php worker.php

# 终端 2: 触发快照
kill -USR1 $(pgrep -f "php worker.php")
```

配置：
```ini
[memory_trace]
; 启用信号触发
memory_trace.signal_trigger=1
; 使用的信号 (USR1 或 USR2)
memory_trace.snapshot_signal=10
; 快照保存路径
memory_trace.snapshot_dir=/tmp/memory_traces
```

### 方式 2: 定时监控

```ini
; 自动快照间隔（秒）
memory_trace.auto_snapshot_interval=3600

; 内存阈值（超过时自动快照）
memory_trace.memory_threshold=500M

; 保留最近 N 个快照
memory_trace.max_snapshots=10
```

### 方式 3: API 触发（可选，用于调试）

```php
// 仍然保留 API，但标记为 ASYNC
memory_trace_snapshot_async(function($snapshot_id) {
    // 快照完成后的回调
    error_log("Snapshot $snapshot_id completed");
});

// 或者
memory_trace_trigger_snapshot([
    'async' => true,
    'on_complete' => function($id) {
        // 回调
    }
]);
```

## 📊 性能优化

### 1. 分片处理

```c
/* 避免单次处理时间过长 */
static void process_in_chunks() {
    int chunk_size = 1000;
    int processed = 0;
    int total = get_total_objects();

    while (processed < total) {
        // 处理一个分片
        process_chunk(processed, chunk_size);

        // 让出控制权（允许协程切换）
#ifdef HAVE_SWOOLE
        if (is_in_coroutine()) {
            swoole_coroutine_yield();
        }
#endif

        processed += chunk_size;
    }
}
```

### 2. 延迟计算

```c
/* 快照时只收集基础信息，详细分析按需进行 */
typedef struct _lazy_snapshot {
    // 基础信息（快照时收集）
    uint32_t id;
    time_t timestamp;
    size_t total_memory;
    uint32_t object_count;

    // 详细信息（需要时才计算）
    HashTable *detailed_objects;  // NULL 表示未计算
    HashTable *leak_info;         // NULL 表示未计算
    zend_bool details_computed;
} lazy_snapshot;
```

### 3. 内存估算（避免完整遍历）

```c
/* 快速估算内存使用 */
static size_t estimate_memory_usage() {
    size_t total = 0;

    // 从 Zend 获取统计信息
    total += zend_memory_usage(0);

    // 估算对象数量 * 平均大小
    uint32_t obj_count = zend_objects_store_get_count();
    total += obj_count * 256;  // 平均每个对象 256 字节

    return total;
}
```

## 🛡️ 稳定性保障

### 1. 超时保护

```ini
memory_trace.max_execution_time=30  # 最大执行时间（秒）
memory_trace.max_objects=100000      # 最大对象数
```

### 2. 错误恢复

```c
/* 任何错误都不应该导致业务崩溃 */
static void safe_snapshot_create() {
    zend_try {
        create_snapshot_internal();
    } zend_catch {
        // 记录错误但不传播
        error_log("Memory trace snapshot failed, continuing...");
        zend_bailout();
    } zend_end_try();
}
```

### 3. 资源限制

```c
/* 限制自身内存使用 */
#define MAX_SNAPSHOT_MEMORY (100 * 1024 * 1024)  // 100MB

static void check_memory_limit() {
    size_t usage = zend_memory_usage(1);

    if (usage > MAX_SNAPSHOT_MEMORY) {
        // 停止收集，释放已收集数据
        cleanup_partial_snapshot();
        error_log("Memory trace exceeded limit, aborting");
    }
}
```

## 📈 使用场景

### 场景 1: 生产环境监控（零侵入）

```bash
# 1. 启动时配置
php -d memory_trace.auto_snapshot_interval=3600 \
    -d memory_trace.memory_threshold=500M \
    worker.php

# 2. 运维定期检查快照
ls -lh /tmp/memory_traces/
```

### 场景 2: 问题排查（主动触发）

```bash
# 发现内存异常时，发送信号
kill -USR1 $(pgrep -f "php worker.php")

# 查看生成的报告
cat /tmp/memory_traces/snapshot_20250105_143026.json
```

### 场景 3: 开发调试（API 方式）

```php
// 开发环境可以显式调用
if (getenv('APP_ENV') === 'development') {
    $id = memory_trace_snapshot('debug_point');
    // ... 业务代码 ...
    memory_trace_analyze_and_show($id);
}
```

## 🎯 实现优先级

### Phase 1: 核心重构（必须）
1. ✅ 信号触发机制
2. ✅ 异步快照执行
3. ✅ 协程安全的遍历
4. ✅ 进程级对象分析

### Phase 2: 性能优化（重要）
1. 分片处理
2. 延迟计算
3. 内存估算
4. 资源限制

### Phase 3: 高级特性（可选）
1. 定时快照
2. 自动阈值
3. 报告导出
4. 监控集成

## 🔧 兼容性

| 特性 | 原实现 | 新实现 |
|------|--------|--------|
| 业务侵入 | ❌ 需要修改代码 | ✅ 零侵入（信号触发）|
| 性能影响 | ❌ 同步阻塞 | ✅ 异步执行 |
| Swoole 兼容 | ⚠️ 协程级分析 | ✅ 进程级+协程安全 |
| 生产可用 | ⚠️ 有风险 | ✅ 安全可靠 |
| 监控友好 | ❌ 需要主动调用 | ✅ 自动监控 |

---

**总结**：新架构实现真正的**零侵入、生产级别**的内存分析工具！
