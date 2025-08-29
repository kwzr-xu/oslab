# L1 PMM实验的Makefile
NAME := l1-pmm
SRCS := pmm.c
include $(AM_HOME)/Makefile

# 设置实验模块为L1
export MODULE := L1

# 测试目标
.PHONY: test test-64 test-32 clean-all

# 测试64位版本
test-64: build/$(NAME)-x86_64-qemu
	@echo "Testing 64-bit version..."
	@make ARCH=x86_64-qemu run

# 测试32位版本  
test-32: build/$(NAME)-x86-qemu
	@echo "Testing 32-bit version..."
	@make ARCH=x86-qemu run

# 运行所有测试
test: test-64 test-32

# 清理所有编译文件
clean-all:
	@echo "Cleaning all build files..."
	@make clean
	@rm -rf build/
