# 测试目录的Makefile
CC = gcc
CFLAGS = -std=c99 -Wall -Wextra -g -O2 -pthread
INCLUDES = -I. -I../include -I../framework
LIBS = -lpthread

# 源文件
SRCS = test_kmt.c
OBJS = $(SRCS:.c=.o)

# 目标文件
TARGET = test_kmt

# 编译测试程序
$(TARGET): $(OBJS)
	$(CC) $(OBJS) -o $(TARGET) $(LIBS)

# 运行测试
test: $(TARGET)
	@echo "Running KMT tests..."
	@./$(TARGET)

# 清理
clean:
	rm -f $(OBJS) $(TARGET)

.PHONY: test clean
