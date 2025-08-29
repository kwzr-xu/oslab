# 测试目录的Makefile
CC = gcc
CFLAGS = -std=c99 -Wall -Wextra -g -O2 -pthread
INCLUDES = -I. -I../include -I../framework
LIBS = -lpthread

# 源文件
SRCS = test.c ../src/pmm.c ../src/os.c
OBJS = $(SRCS:.c=.o)

# 目标文件
TARGET = test_pmm

# 默认目标
all: $(TARGET)

# 编译测试程序
$(TARGET): $(OBJS)
	$(CC) $(OBJS) -o $(TARGET) $(LIBS)

# 编译源文件
%.o: %.c
	$(CC) $(CFLAGS) $(INCLUDES) -DTEST -c $< -o $@

# 运行测试
test: $(TARGET)
	@echo "Running PMM tests..."
	@./$(TARGET)

# 清理
clean:
	rm -f $(OBJS) $(TARGET)

# 帮助
help:
	@echo "Available targets:"
	@echo "  all     - Build test program"
	@echo "  test    - Build and run tests"
	@echo "  clean   - Clean build files"
	@echo "  help    - Show this help"

.PHONY: all test clean help
