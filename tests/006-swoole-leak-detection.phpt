--TEST--
Memory Trace: Swoole coroutine leak detection
--SKIPIF--
<?php
if (!extension_loaded('memory_trace')) die('skip memory_trace extension not loaded');
if (!extension_loaded('swoole')) die('skip swoole extension not loaded');
?>
--FILE--
<?php
echo "Test: Detect memory leaks in coroutines\n";

Co\run(function() {
    $before = memory_trace_snapshot('before_coroutines');

    // Create coroutines with potential leaks
    for ($i = 0; $i < 5; $i++) {
        go(function() use ($i) {
            static $leaked_data = [];

            for ($j = 0; $j < 50; $j++) {
                $obj = new stdClass();
                $obj->data = "leak_$j";
                $obj->coroutine = $i;
                $leaked_data[] = $obj;
            }

            Co::sleep(0.01);
        });
    }

    Co::sleep(0.2);

    $after = memory_trace_snapshot('after_coroutines');

    // Get info
    $info = memory_trace_coroutine_info();
    echo "Active coroutines: " . count($info) . "\n";

    // Detect leaks
    $leaks = memory_trace_leaks($before, $after);
    echo "Potential leaks detected: " . count($leaks['potential_leaks']) . "\n";
    echo "Leaked memory: " . $leaks['summary']['leaked_memory'] . " bytes\n";

    memory_trace_clear($before);
    memory_trace_clear($after);
});

echo "\nSwoole leak detection test completed\n";

?>
--EXPECTF--
Test: Detect memory leaks in coroutines
Active coroutines: %d
Potential leaks detected: %d
Leaked memory: %d bytes

Swoole leak detection test completed
