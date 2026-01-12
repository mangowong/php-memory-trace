<?php
/**
 * Swoole coroutine usage example for php-memory-trace extension
 */

if (!extension_loaded('memory_trace')) {
    die("memory_trace extension is not loaded\n");
}

if (!extension_loaded('swoole')) {
    die("swoole extension is not loaded\n");
}

echo "PHP Memory Trace - Swoole Coroutine Example\n";
echo "============================================\n\n";

// Example 1: Basic coroutine snapshot
echo "1. Basic coroutine snapshot:\n";
Co\run(function() {
    $cid = Co::getCid();
    echo "   Current coroutine ID: $cid\n";

    // Create snapshot in coroutine
    $snapshotId = memory_trace_coroutine_snapshot();
    echo "   Snapshot ID: $snapshotId\n\n";

    // Create some data
    $data = [];
    for ($i = 0; $i < 50; $i++) {
        $data[] = new stdClass();
    }

    // Create another snapshot
    $snapshotId2 = memory_trace_coroutine_snapshot();
    echo "   Second snapshot ID: $snapshotId2\n\n";

    // Get coroutine info
    $info = memory_trace_coroutine_info();
    echo "   Coroutine info:\n";
    foreach ($info as $coro) {
        echo "   - CID: {$coro['cid']}, Status: {$coro['status']}, Memory: {$coro['memory']}\n";
    }
});

// Example 2: Multiple coroutines
echo "\n2. Multiple coroutines:\n";
Co\run(function() {
    $coroutines = [];

    for ($i = 0; $i < 3; $i++) {
        $coroutines[] = go(function() use ($i) {
            $cid = Co::getCid();
            echo "   Coroutine $i started (CID: $cid)\n";

            // Create local data
            $localData = array_fill(0, 100, "data-$i");

            // Take snapshot
            $sid = memory_trace_coroutine_snapshot($cid);
            echo "   Coroutine $i snapshot ID: $sid\n";

            // Simulate work
            Co::sleep(0.01);

            echo "   Coroutine $i completed\n";
        });
    }

    // Wait for all coroutines to complete
    Co::sleep(0.1);
});

// Example 3: Leak detection in coroutines
echo "\n3. Leak detection in coroutines:\n";
Co\run(function() {
    $before = memory_trace_snapshot('before_coroutines');

    // Create coroutines with potential leaks
    $coroutines = [];
    for ($i = 0; $i < 5; $i++) {
        $coroutines[] = go(function() use ($i) {
            // Simulate data accumulation
            static $leakedData = [];

            for ($j = 0; $j < 100; $j++) {
                $obj = new stdClass();
                $obj->data = "leak-$j";
                $leakedData[] = $obj;
            }

            Co::sleep(0.01);
        });
    }

    Co::sleep(0.2);

    $after = memory_trace_snapshot('after_coroutines');

    // Detect leaks
    $leaks = memory_trace_leaks($before, $after);
    echo "   Potential leaks: " . count($leaks['potential_leaks']) . "\n";
    echo "   Leaked memory: " . number_format($leaks['summary']['leaked_memory']) . " bytes\n";

    memory_trace_clear($before);
    memory_trace_clear($after);
});

// Example 4: Coroutine-specific snapshots
echo "\n4. Coroutine-specific snapshots:\n";
Co\run(function() {
    $cid = Co::getCid();

    // Create initial data
    $initialData = range(1, 100);
    $sid1 = memory_trace_coroutine_snapshot($cid);
    echo "   Initial snapshot: $sid1\n";

    // Add more data
    $moreData = array_fill(0, 200, 'test');
    $sid2 = memory_trace_coroutine_snapshot($cid);
    echo "   After adding data: $sid2\n";

    // Compare
    $diff = memory_trace_compare($sid1, $sid2);
    echo "   Memory growth: " . number_format($diff['memory_growth']['total']) . " bytes\n";
});

echo "\nSwoole example completed!\n";
