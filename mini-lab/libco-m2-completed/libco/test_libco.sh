#!/bin/bash

echo "=== M2 协程库测试 ==="
echo ""

echo "1. 测试64位版本..."
cd tests
LD_LIBRARY_PATH=.. ./libco-test-64
echo ""

echo "2. 测试32位版本..."
LD_LIBRARY_PATH=.. ./libco-test-32
echo ""

echo "=== 测试完成 ==="
