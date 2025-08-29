NAME           := kernel
SRCS           := framework/main.c $(shell find -L ./src/ -name "*.c")
INC_PATH       := include/ framework/

export AM_HOME := $(PWD)/../abstract-machine
ifeq ($(ARCH),)
export ARCH    := x86_64-qemu
endif

include $(AM_HOME)/Makefile
include ../oslabs.mk
image: git

# 测试目标
.PHONY: test test-clean

# 运行测试
test:
	@echo "Building and running PMM tests..."
	@$(MAKE) -C test test

# 清理测试文件
test-clean:
	@echo "Cleaning test files..."
	@$(MAKE) -C test clean

# 完整清理
clean: test-clean
