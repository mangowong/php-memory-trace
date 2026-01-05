<?php
/**
 * Simple usage example for php-memory-trace extension
 */

// Check if extension is loaded
if (!extension_loaded('memory_trace')) {
    die("memory_trace extension is not loaded\n");
}

echo "PHP Memory Trace - Simple Usage Example\n";
echo "========================================\n\n";

// Example 1: Basic snapshot creation
echo "1. Creating a basic snapshot:\n";
$before = memory_trace_snapshot('before_operations');
echo "   Snapshot ID: $before\n";
echo "   Memory usage: " . memory_get_usage(true) . " bytes\n\n";

// Example 2: Create some data structures
echo "2. Creating data structures...\n";
$objects = [];
for ($i = 0; $i < 100; $i++) {
    $obj = new stdClass();
    $obj->id = $i;
    $obj->data = str_repeat('x', 100);
    $objects[] = $obj;
}
$largeArray = range(1, 1000);
echo "   Created 100 objects and 1 large array\n\n";

// Example 3: Create after snapshot
echo "3. Creating after snapshot:\n";
$after = memory_trace_snapshot('after_operations');
echo "   Snapshot ID: $after\n";
echo "   Memory usage: " . memory_get_usage(true) . " bytes\n\n";

// Example 4: Get snapshot details
echo "4. Getting snapshot details:\n";
$afterInfo = memory_trace_get_snapshot($after);
echo "   Snapshot name: " . $afterInfo['name'] . "\n";
echo "   Total memory: " . number_format($afterInfo['total_memory']) . " bytes\n";
echo "   Objects count: " . $afterInfo['statistics']['objects']['count'] . "\n";
echo "   Arrays count: " . $afterInfo['statistics']['arrays']['count'] . "\n\n";

// Example 5: Compare snapshots
echo "5. Comparing snapshots:\n";
$diff = memory_trace_compare($before, $after);
echo "   Memory growth: " . number_format($diff['memory_growth']['total']) . " bytes\n";
echo "   Objects growth: " . number_format($diff['memory_growth']['objects']) . " bytes\n";
echo "   Arrays growth: " . number_format($diff['memory_growth']['arrays']) . " bytes\n\n";

// Example 6: Detect potential leaks
echo "6. Detecting potential leaks:\n";
$leaks = memory_trace_leaks($before, $after);
echo "   Potential leaks found: " . count($leaks['potential_leaks']) . "\n";
if (!empty($leaks['potential_leaks'])) {
    foreach ($leaks['potential_leaks'] as $leak) {
        echo "   - Type: {$leak['type']}, ";
        if (isset($leak['class'])) {
            echo "Class: {$leak['class']}, ";
        }
        echo "Count: {$leak['count']}, Size: {$leak['total_size']} bytes\n";
    }
}
echo "\n";

// Example 7: Export snapshot data
echo "7. Exporting snapshot data:\n";
$exported = memory_trace_export($after, 'json');
echo "   Exported data length: " . strlen($exported) . " bytes\n\n";

// Example 8: Clean up
echo "8. Cleaning up snapshots:\n";
memory_trace_clear($before);
echo "   Cleared snapshot $before\n";
memory_trace_clear($after);
echo "   Cleared snapshot $after\n";

echo "\nExample completed successfully!\n";
