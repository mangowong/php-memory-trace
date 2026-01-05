--TEST--
Memory Trace: Basic snapshot creation
--SKIPIF--
<?php if (!extension_loaded('memory_trace')) die('skip memory_trace extension not loaded'); ?>
--FILE--
<?php
// Test 1: Basic snapshot creation
echo "Test 1: Basic snapshot creation\n";
$id1 = memory_trace_snapshot('before');
var_dump($id1);
echo "\n";

// Test 2: Get snapshot info
echo "Test 2: Get snapshot info\n";
$data = memory_trace_get_snapshot($id1);
var_dump(isset($data['id']));
var_dump(isset($data['name']));
var_dump($data['name']);
echo "\n";

// Test 3: Create second snapshot
echo "Test 3: Create second snapshot\n";
$objects = [];
for ($i = 0; $i < 10; $i++) {
    $objects[] = new stdClass();
}
$id2 = memory_trace_snapshot('after');
var_dump($id2);
echo "\n";

// Test 4: Compare snapshots
echo "Test 4: Compare snapshots\n";
$diff = memory_trace_compare($id1, $id2);
var_dump(isset($diff['memory_growth']));
var_dump(isset($diff['memory_growth']['total']));
var_dump($diff['memory_growth']['total'] > 0);
echo "\n";

// Test 5: Clear snapshots
echo "Test 5: Clear snapshots\n";
$result = memory_trace_clear($id1);
var_dump($result);
$result = memory_trace_clear($id2);
var_dump($result);

?>
--EXPECTF--
Test 1: Basic snapshot creation
int(1)

Test 2: Get snapshot info
bool(true)
bool(true)
string(6) "before"

Test 3: Create second snapshot
int(2)

Test 4: Compare snapshots
bool(true)
bool(true)
bool(true)

Test 5: Clear snapshots
bool(true)
bool(true)
