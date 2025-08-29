# test.sh - 测试脚本
#!/bin/bash

echo "=== L0 Image Display Test ==="
echo ""

echo "1. Testing 64-bit compilation..."
make clean
make ARCH=x86_64-qemu
if [ $? -eq 0 ]; then
    echo "✓ 64-bit compilation successful"
else
    echo "✗ 64-bit compilation failed"
    exit 1
fi

echo ""
echo "2. Testing 32-bit compilation..."
make clean
make ARCH=x86-qemu
if [ $? -eq 0 ]; then
    echo "✓ 32-bit compilation successful"
else
    echo "✗ 32-bit compilation failed"
    exit 1
fi

echo ""
echo "3. Testing 64-bit run..."
make clean
make ARCH=x86_64-qemu
make ARCH=x86_64-qemu run mainargs="L0 Test 64-bit"

echo ""
echo "4. Testing 32-bit run..."
make clean
make ARCH=x86-qemu
make ARCH=x86-qemu run mainargs="L0 Test 32-bit"

echo ""
echo "=== All tests completed ==="