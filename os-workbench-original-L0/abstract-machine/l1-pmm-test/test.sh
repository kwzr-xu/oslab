#!/bin/bash

# L1 PMM实验测试脚本

echo "=== L1 PMM 实验测试脚本 ==="
echo ""

# 设置颜色输出
RED='\033[0;31m'
GREEN='\033[0;32m'
YELLOW='\033[1;33m'
NC='\033[0m' # No Color

# 检查是否在正确的目录
if [ ! -f "Makefile" ] || [ ! -f "pmm.c" ]; then
    echo -e "${RED}错误：请在l1-pmm-test目录下运行此脚本${NC}"
    exit 1
fi

echo -e "${YELLOW}开始编译L1 PMM实验...${NC}"
echo ""

# 清理之前的编译文件
echo "1. 清理之前的编译文件..."
make clean
echo ""

# 编译64位版本
echo "2. 编译64位版本..."
if make ARCH=x86_64-qemu; then
    echo -e "${GREEN}✓ 64位版本编译成功${NC}"
else
    echo -e "${RED}✗ 64位版本编译失败${NC}"
    exit 1
fi
echo ""

# 编译32位版本
echo "3. 编译32位版本..."
if make ARCH=x86-qemu; then
    echo -e "${GREEN}✓ 32位版本编译成功${NC}"
else
    echo -e "${RED}✗ 32位版本编译失败${NC}"
    exit 1
fi
echo ""

# 检查生成的文件
echo "4. 检查生成的文件..."
ls -la build/
echo ""

# 运行64位测试
echo "5. 运行64位版本测试..."
echo "按任意键开始64位测试..."
read -n 1 -s
make ARCH=x86_64-qemu run
echo ""

# 运行32位测试
echo "6. 运行32位版本测试..."
echo "按任意键开始32位测试..."
read -n 1 -s
make ARCH=x86-qemu run
echo ""

echo -e "${GREEN}=== 所有测试完成 ===${NC}"
echo ""
echo "测试结果："
echo "- 64位版本：build/l1-pmm-x86_64-qemu"
echo "- 32位版本：build/l1-pmm-x86-qemu"
echo "- ELF文件：build/l1-pmm-x86_64-qemu.elf, build/l1-pmm-x86-qemu.elf"
echo ""
echo "如需重新运行测试，请执行："
echo "  make test-64    # 测试64位版本"
echo "  make test-32    # 测试32位版本"
echo "  make test       # 测试所有版本"
