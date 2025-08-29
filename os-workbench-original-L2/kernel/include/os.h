#ifndef __OS_H__
#define __OS_H__

#include <common.h>

// 常量定义
#define STACK_SIZE 8192
#define MAX_TASK 64
#define MAX_CPU 8
#define K_TASK_NAME 32
#define K_LOCK_NAME 32
#define K_SEM_NAME 32

// 任务状态
#define TASK_RUNNABLE 0
#define TASK_RUNNING  1
#define TASK_BLOCKED  2
#define TASK_SLEEPING 3

// 前向声明
typedef struct task task_t;
typedef struct spinlock spinlock_t;
typedef struct semaphore sem_t;
typedef struct irq_handler irq_handler_t;

// 任务结构体
struct task {
    char name[K_TASK_NAME];           // 任务名称
    Context *context;                  // 任务上下文
    uint8_t stack[STACK_SIZE];        // 任务栈
    int state;                        // 任务状态
    int cpu_id;                       // 运行在哪个CPU上
    task_t *next;                     // 链表指针
    void *arg;                        // 任务参数
    void (*entry)(void *arg);         // 任务入口函数
};

// 自旋锁结构体
struct spinlock {
    int locked;                       // 锁状态
    char name[K_LOCK_NAME];           // 锁名称
    int cpu_id;                       // 持有锁的CPU ID
    int nest_level;                   // 嵌套级别
};

// 信号量结构体
struct semaphore {
    char name[K_SEM_NAME];            // 信号量名称
    int value;                        // 信号量值
    spinlock_t lock;                  // 保护信号量的锁
    task_t *wait_list;                // 等待队列
    int wait_count;                   // 等待的任务数量
};

// 中断处理器结构体
struct irq_handler {
    int seq;                          // 序列号
    int event;                        // 事件类型
    handler_t handler;                // 处理函数
    irq_handler_t *next;              // 链表指针
};

// 全局变量声明
extern task_t *current_task[MAX_CPU];     // 每个CPU的当前任务
extern task_t *task_list[MAX_TASK];       // 任务列表
extern int task_count;                    // 任务总数
extern spinlock_t task_lock;              // 任务管理锁
extern irq_handler_t *irq_handlers;      // 中断处理器链表

// 函数声明
void push_off(void);                      // 关闭中断
void pop_off(void);                       // 恢复中断
int holding(spinlock_t *lk);              // 检查是否持有锁

#endif // __OS_H__
