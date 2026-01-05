--TEST--
Memory Trace: Array tracking
--SKIPIF--
<?php if (!extension_loaded('memory_trace')) die('skip memory_trace extension not loaded'); ?>
--FILE--
<?php
echo "Test: Array tracking\n";

$before = memory_trace_snapshot('before_arrays');

// Create various arrays
$linear_array = range(1, 1000);
$assoc_array = [];
for ($i = 0; $i < 100; $i++) {
    $assoc_array["key_$i"] = "value_$i";
}
$multi_dim = [];
for ($i = 0; $i < 10; $i++) {
    $multi_dim[$i] = range(1, 50);
}

$after = memory_trace_snapshot('after_arrays');

// Get info
$after_info = memory_trace_get_snapshot($after);
echo "Arrays count: " . $after_info['statistics']['arrays']['count'] . "\n";

// Compare
$diff = memory_trace_compare($before, $after);
echo "Array memory growth: " . $diff['memory_growth']['arrays'] . " bytes\n";

// Clean up
memory_trace_clear($before);
memory_trace_clear($after);

echo "Test completed\n";

?>
--EXPECTF--
Test: Array tracking
Arrays count: %d
Array memory growth: %d bytes
Test completed
