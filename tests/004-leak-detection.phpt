--TEST--
Memory Trace: Leak detection
--SKIPIF--
<?php if (!extension_loaded('memory_trace')) die('skip memory_trace extension not loaded'); ?>
--FILE--
<?php
echo "Test 1: Circular reference detection\n";

class Node {
    public $data;
    public $next;

    public function __construct($data) {
        $this->data = $data;
        $this->next = null;
    }
}

$before = memory_trace_snapshot('before_circular');

// Create circular references
$node1 = new Node('node1');
$node2 = new Node('node2');
$node1->next = $node2;
$node2->next = $node1; // Circular

$nodes = [];
for ($i = 0; $i < 20; $i++) {
    $node = new Node("node_$i");
    $node->next = $node; // Self-reference
    $nodes[] = $node;
}

$after = memory_trace_snapshot('after_circular');

// Detect leaks
$leaks = memory_trace_leaks($before, $after);
echo "Potential leaks found: " . count($leaks['potential_leaks']) . "\n";

if (count($leaks['potential_leaks']) > 0) {
    $leak = $leaks['potential_leaks'][0];
    echo "First leak type: " . $leak['type'] . "\n";
    if (isset($leak['class'])) {
        echo "First leak class: " . $leak['class'] . "\n";
    }
}

memory_trace_clear($before);
memory_trace_clear($after);

echo "\nTest 2: Static variable leak\n";

function accumulate() {
    static $data = [];
    for ($i = 0; $i < 50; $i++) {
        $data[] = new stdClass();
    }
    return count($data);
}

$before2 = memory_trace_snapshot('before_static');

for ($i = 0; $i < 5; $i++) {
    accumulate();
}

$after2 = memory_trace_snapshot('after_static');

$leaks2 = memory_trace_leaks($before2, $after2);
echo "Static accumulation leaks: " . count($leaks2['potential_leaks']) . "\n";

memory_trace_clear($before2);
memory_trace_clear($after2);

echo "\nLeak detection test completed\n";

?>
--EXPECTF--
Test 1: Circular reference detection
Potential leaks found: %d
First leak type: object
First leak class: Node

Test 2: Static variable leak
Static accumulation leaks: %d

Leak detection test completed
