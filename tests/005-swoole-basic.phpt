--TEST--
Memory Trace: Swoole basic integration
--SKIPIF--
<?php
if (!extension_loaded('memory_trace')) die('skip memory_trace extension not loaded');
if (!extension_loaded('swoole')) die('skip swoole extension not loaded');
?>
--FILE--
<?php
echo "Test 1: Check Swoole availability\n";
$info = memory_trace_coroutine_info();
var_dump($info);

echo "\nTest 2: Create snapshot in coroutine\n";
Co\run(function() {
    $cid = Co::getCid();
    echo "Current CID: $cid\n";

    $sid = memory_trace_coroutine_snapshot();
    var_dump($sid > 0);

    if ($sid > 0) {
        $data = memory_trace_get_snapshot($sid);
        var_dump(isset($data['id']));
        memory_trace_clear($sid);
    }
});

echo "\nTest 3: Multiple coroutines\n";
Co\run(function() {
    $cids = [];

    for ($i = 0; $i < 3; $i++) {
        go(function() use ($i, &$cids) {
            $cid = Co::getCid();
            $cids[] = $cid;

            $data = array_fill(0, 50, "coroutine_$i");

            $sid = memory_trace_coroutine_snapshot($cid);
            echo "Coroutine $i (CID: $cid) snapshot ID: $sid\n";

            if ($sid > 0) {
                memory_trace_clear($sid);
            }
        });
    }

    Co::sleep(0.1);
});

echo "\nSwoole basic test completed\n";

?>
--EXPECTF--
Test 1: Check Swoole availability
array(0) {
}

Test 2: Create snapshot in coroutine
Current CID: %d
bool(true)
bool(true)

Test 3: Multiple coroutines
Coroutine 0 (CID: %d) snapshot ID: %d
Coroutine 1 (CID: %d) snapshot ID: %d
Coroutine 2 (CID: %d) snapshot ID: %d

Swoole basic test completed
