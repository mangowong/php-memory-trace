<?php
/**
 * Memory leak detection example for php-memory-trace extension
 */

if (!extension_loaded('memory_trace')) {
    die("memory_trace extension is not loaded\n");
}

echo "PHP Memory Trace - Leak Detection Example\n";
echo "=========================================\n\n";

// Example 1: Object leak due to circular reference
echo "1. Detecting circular reference leak:\n";

class Node {
    public $data;
    public $next;

    public function __construct($data) {
        $this->data = $data;
        $this->next = null;
    }

    public function setNext(Node $node) {
        $this->next = $node;
    }
}

$before = memory_trace_snapshot('before_circular');

// Create circular reference
$node1 = new Node('Node 1');
$node2 = new Node('Node 2');
$node3 = new Node('Node 3');

$node1->setNext($node2);
$node2->setNext($node3);
$node3->setNext($node1); // Circular reference

// Create many nodes with circular references
$nodes = [];
for ($i = 0; $i < 100; $i++) {
    $node = new Node("Node $i");
    $node->setNext($node); // Self-reference
    $nodes[] = $node;
}

$after = memory_trace_snapshot('after_circular');

$leaks = memory_trace_leaks($before, $after);
echo "   Potential leaks: " . count($leaks['potential_leaks']) . "\n";
if (!empty($leaks['potential_leaks'])) {
    $leak = $leaks['potential_leaks'][0];
    echo "   - Class: {$leak['class']}, Count: {$leak['count']}\n";
    echo "   - Possible cause: Circular references\n";
}

memory_trace_clear($before);
memory_trace_clear($after);
echo "\n";

// Example 2: Static variable leak
echo "2. Detecting static variable leak:\n";

function accumulateData() {
    static $data = [];
    for ($i = 0; $i < 100; $i++) {
        $obj = new stdClass();
        $obj->value = $i;
        $data[] = $obj;
    }
    return count($data);
}

$before = memory_trace_snapshot('before_static');

for ($i = 0; $i < 10; $i++) {
    accumulateData();
}

$after = memory_trace_snapshot('after_static');

$leaks = memory_trace_leaks($before, $after);
echo "   Static data accumulations detected\n";
echo "   Objects created: " . $leaks['summary']['leaked_objects'] . "\n";

memory_trace_clear($before);
memory_trace_clear($after);
echo "\n";

// Example 3: Global variable leak
echo "3. Detecting global variable leak:\n";

$before = memory_trace_snapshot('before_global');

// Create global variables
$GLOBALS['leaked_objects'] = [];
for ($i = 0; $i < 200; $i++) {
    $obj = new stdClass();
    $obj->id = $i;
    $obj->data = str_repeat('x', 100);
    $GLOBALS['leaked_objects'][] = $obj;
}

$after = memory_trace_snapshot('after_global');

$diff = memory_trace_compare($before, $after);
echo "   Global variable leak detected:\n";
echo "   - Memory growth: " . number_format($diff['memory_growth']['total']) . " bytes\n";
echo "   - New objects: " . count($diff['new_items']['objects']) . "\n";

memory_trace_clear($before);
memory_trace_clear($after);
echo "\n";

// Example 4: Closure leak
echo "4. Detecting closure leak:\n";

$before = memory_trace_snapshot('before_closure');

$closures = [];
for ($i = 0; $i < 50; $i++) {
    $closures[] = function() use ($i) {
        $data = array_fill(0, 100, $i);
        return $data;
    };
}

$after = memory_trace_snapshot('after_closure');

$diff = memory_trace_compare($before, $after);
echo "   Closure leak detected:\n";
echo "   - Memory growth: " . number_format($diff['memory_growth']['total']) . " bytes\n";

memory_trace_clear($before);
memory_trace_clear($after);
echo "\n";

// Example 5: Real-world scenario - Cache without eviction
echo "5. Cache without eviction leak:\n";

class Cache {
    private $cache = [];

    public function set($key, $value) {
        $this->cache[$key] = $value;
    }

    public function get($key) {
        return $this->cache[$key] ?? null;
    }
}

$before = memory_trace_snapshot('before_cache');

$cache = new Cache();
// Simulate cache filling without eviction
for ($i = 0; $i < 1000; $i++) {
    $obj = new stdClass();
    $obj->largeData = str_repeat('data', 100);
    $cache->set("key_$i", $obj);
}

$after = memory_trace_snapshot('after_cache');

$leaks = memory_trace_leaks($before, $after);
echo "   Cache leak detected:\n";
echo "   - Leaked objects: " . $leaks['summary']['leaked_objects'] . "\n";
echo "   - Leaked memory: " . number_format($leaks['summary']['leaked_memory']) . " bytes\n";
echo "   - Recommendation: Implement cache eviction policy\n";

memory_trace_clear($before);
memory_trace_clear($after);
echo "\n";

// Example 6: Monitoring memory over time
echo "6. Monitoring memory over time:\n";

$snapshots = [];
for ($i = 0; $i < 5; $i++) {
    // Simulate work
    $data = [];
    for ($j = 0; $j < 100 * ($i + 1); $j++) {
        $data[] = new stdClass();
    }

    $snapshots[] = memory_trace_snapshot("iteration_$i");
    echo "   Iteration $i: Snapshot " . $snapshots[$i] . " created\n";
}

// Compare first and last
$leaks = memory_trace_leaks($snapshots[0], $snapshots[4]);
echo "\n   Memory trend analysis:\n";
echo "   - Total growth: " . number_format($leaks['summary']['leaked_memory']) . " bytes\n";
echo "   - Growth rate: " . number_format($leaks['summary']['leaked_memory'] / 4) . " bytes/iteration\n";

// Clean up
foreach ($snapshots as $id) {
    memory_trace_clear($id);
}

echo "\nLeak detection examples completed!\n";
