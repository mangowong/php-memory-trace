--TEST--
Memory Trace: Export functionality
--SKIPIF--
<?php if (!extension_loaded('memory_trace')) die('skip memory_trace extension not loaded'); ?>
--FILE--
<?php
echo "Test 1: Export as JSON\n";

$sid = memory_trace_snapshot('test_export');
$json = memory_trace_export($sid, 'json');

var_dump(strlen($json) > 0);
var_dump(strpos($json, '{"id":') !== false);
var_dump(strpos($json, '"statistics"') !== false);

echo "\nTest 2: Export as PHP\n";
$php = memory_trace_export($sid, 'php');

var_dump(strlen($php) > 0);
var_dump(strpos($php, '<?php') !== false);
var_dump(strpos($php, 'return') !== false);

echo "\nTest 3: Export as serialized\n";
$serialized = memory_trace_export($sid, 'serialized');

var_dump(strlen($serialized) > 0);
$data = unserialize($serialized);
var_dump(is_array($data));
var_dump(isset($data['id']));
var_dump(isset($data['statistics']));

memory_trace_clear($sid);

echo "\nExport test completed\n";

?>
--EXPECTF--
Test 1: Export as JSON
bool(true)
bool(true)
bool(true)

Test 2: Export as PHP
bool(true)
bool(true)
bool(true)

Test 3: Export as serialized
bool(true)
bool(true)
bool(true)
bool(true)

Export test completed
