--TEST--
Memory Trace: Object tracking
--SKIPIF--
<?php if (!extension_loaded('memory_trace')) die('skip memory_trace extension not loaded'); ?>
--FILE--
<?php
echo "Test 1: Create objects and track them\n";

class TestClass {
    public $data;
    protected $protected_data;
    private $private_data;

    public function __construct($data) {
        $this->data = $data;
        $this->protected_data = "protected";
        $this->private_data = "private";
    }
}

$before = memory_trace_snapshot('before_objects');

// Create objects
$objects = [];
for ($i = 0; $i < 50; $i++) {
    $objects[] = new TestClass("data_$i");
}

$after = memory_trace_snapshot('after_objects');

// Check statistics
$after_info = memory_trace_get_snapshot($after);
echo "Objects count: " . $after_info['statistics']['objects']['count'] . "\n";
echo "Objects count >= 50: " . ($after_info['statistics']['objects']['count'] >= 50 ? 'yes' : 'no') . "\n";

// Compare
$diff = memory_trace_compare($before, $after);
echo "Memory growth: " . $diff['memory_growth']['total'] . " bytes\n";
echo "Has new items: " . (count($diff['new_items']) > 0 ? 'yes' : 'no') . "\n";

// Detect leaks
$leaks = memory_trace_leaks($before, $after);
echo "Potential leaks: " . count($leaks['potential_leaks']) . "\n";

// Clean up
memory_trace_clear($before);
memory_trace_clear($after);

echo "\nTest completed\n";

?>
--EXPECTF--
Test 1: Create objects and track them
Objects count: %d
Objects count >= 50: yes
Memory growth: %d bytes
Has new items: yes
Potential leaks: %d

Test completed
