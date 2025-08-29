// 测试用的am.h - 模拟AbstractMachine环境
#ifndef AM_H__
#define AM_H__

#include <stdint.h>
#include <stddef.h>
#include <stdbool.h>

// 内存区域结构
typedef struct {
    void *start, *end;
} Area;

// 堆区变量
extern Area heap;

// 函数声明
void putch(char ch);
void halt(int code);
bool ioe_init(void);
void ioe_read(int reg, void *buf);
void ioe_write(int reg, void *buf);
bool cte_init(void *(*handler)(void *ev, void *ctx));
void yield(void);
bool ienabled(void);
void iset(bool enable);
void *kcontext(void *kstack, void (*entry)(void *), void *arg);
bool vme_init(void *(*pgalloc)(int), void (*pgfree)(void *));
void protect(void *as);
void unprotect(void *as);
void map(void *as, void *vaddr, void *paddr, int prot);
void *ucontext(void *as, void *kstack, void (*entry)(void *));
bool mpe_init(void (*entry)());
int cpu_count(void);
int cpu_current(void);
int atomic_xchg(int *addr, int newval);

// 宏定义
#define __ISA__ "x86_64"
#define __ISA_X86_64__

#endif
