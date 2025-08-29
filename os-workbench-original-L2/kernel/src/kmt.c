#include <os.h>
#include <limits.h>

// 全局变量定义
task_t *current_task[MAX_CPU] = {NULL};
task_t *task_list[MAX_TASK] = {NULL};
int task_count = 0;
spinlock_t task_lock;
extern irq_handler_t *irq_handlers;  // 声明为外部变量

// 空闲任务
static task_t *idle_task[MAX_CPU] = {NULL};

// 中断嵌套级别和中断状态
static int interrupt_nest_level[MAX_CPU] = {0};
static int interrupt_enabled[MAX_CPU] = {0};

// 调试宏定义
#ifdef DEBUG_LOCAL
#define TRACE_ENTRY printf("[TRACE] %s: entry\n", __func__)
#define TRACE_EXIT printf("[TRACE] %s: exit\n", __func__)
#else
#define TRACE_ENTRY ((void)0)
#define TRACE_EXIT ((void)0)
#endif

// 中断控制函数
void push_off(void) {
    int old = ienabled();
    iset(false);
    int cpu = cpu_current();
    if (interrupt_nest_level[cpu] == 0) {
        interrupt_enabled[cpu] = old;
    }
    interrupt_nest_level[cpu]++;
}

void pop_off(void) {
    int cpu = cpu_current();
    if (interrupt_nest_level[cpu] < 1) {
        panic("pop_off() called without push_off()");
    }
    interrupt_nest_level[cpu]--;
    if (interrupt_nest_level[cpu] == 0 && interrupt_enabled[cpu]) {
        iset(true);
    }
}

int holding(spinlock_t *lk) {
    push_off();
    int r = (lk->locked && lk->cpu_id == cpu_current());
    pop_off();
    return r;
}

// 自旋锁实现
void kmt_spin_init(spinlock_t *lk, const char *name) {
    lk->locked = 0;
    lk->cpu_id = -1;
    lk->nest_level = 0;
    strncpy(lk->name, name, K_LOCK_NAME - 1);
    lk->name[K_LOCK_NAME - 1] = '\0';
}

void kmt_spin_lock(spinlock_t *lk) {
    TRACE_ENTRY;
    push_off();
    
    // 如果已经持有锁，增加嵌套级别
    if (lk->cpu_id == cpu_current()) {
        lk->nest_level++;
        TRACE_EXIT;
        return;
    }
    
    // 自旋等待锁释放
    while (atomic_xchg(&lk->locked, 1) != 0) {
        // 自旋等待
    }
    
    lk->cpu_id = cpu_current();
    lk->nest_level = 1;
    TRACE_EXIT;
}

void kmt_spin_unlock(spinlock_t *lk) {
    if (!holding(lk)) {
        panic("spin_unlock: not holding lock");
    }
    
    lk->nest_level--;
    if (lk->nest_level == 0) {
        lk->cpu_id = -1;
        lk->locked = 0;
    }
    
    pop_off();
}

// 信号量实现
void kmt_sem_init(sem_t *sem, const char *name, int value) {
    strncpy(sem->name, name, K_SEM_NAME - 1);
    sem->name[K_SEM_NAME - 1] = '\0';
    sem->value = value;
    kmt_spin_init(&sem->lock, name);
    sem->wait_list = NULL;
    sem->wait_count = 0;
}

void kmt_sem_wait(sem_t *sem) {
    TRACE_ENTRY;
    kmt_spin_lock(&sem->lock);
    
    sem->value--;
    if (sem->value < 0) {
        // 没有资源，需要等待
        int cpu = cpu_current();
        if (current_task[cpu]) {
            // 将当前任务加入等待队列
            current_task[cpu]->next = sem->wait_list;
            sem->wait_list = current_task[cpu];
            sem->wait_count++;
            
            // 标记任务为阻塞状态
            current_task[cpu]->state = TASK_BLOCKED;
        }
        kmt_spin_unlock(&sem->lock);
        
        // 如果P操作失败，不能继续执行，需要让出CPU
        if (sem->value < 0) {
            yield();  // 引发上下文切换
        }
    } else {
        kmt_spin_unlock(&sem->lock);
    }
    
    TRACE_EXIT;
}

void kmt_sem_signal(sem_t *sem) {
    TRACE_ENTRY;
    kmt_spin_lock(&sem->lock);
    
    sem->value++;
    if (sem->value <= 0 && sem->wait_count > 0) {
        // 唤醒一个等待的任务
        task_t *woken_task = sem->wait_list;
        sem->wait_list = woken_task->next;
        sem->wait_count--;
        
        // 将任务标记为可运行
        woken_task->state = TASK_RUNNABLE;
        woken_task->next = NULL;
    }
    
    kmt_spin_unlock(&sem->lock);
    TRACE_EXIT;
}

// 任务管理实现
int kmt_create(task_t *task, const char *name, void (*entry)(void *arg), void *arg) {
    TRACE_ENTRY;
    kmt_spin_lock(&task_lock);
    
    if (task_count >= MAX_TASK) {
        kmt_spin_unlock(&task_lock);
        return -1;  // 任务数量已达上限
    }
    
    // 初始化任务结构
    strncpy(task->name, name, K_TASK_NAME - 1);
    task->name[K_TASK_NAME - 1] = '\0';
    task->entry = entry;
    task->arg = arg;
    task->state = TASK_RUNNABLE;
    task->cpu_id = -1;
    task->next = NULL;
    
    // 创建任务上下文
    Area stack = {(void *)task->stack, (void *)(task->stack + STACK_SIZE)};
    task->context = kcontext(stack, entry, arg);
    
    // 添加到任务列表
    task_list[task_count] = task;
    task_count++;
    
    kmt_spin_unlock(&task_lock);
    TRACE_EXIT;
    return 0;
}

void kmt_teardown(task_t *task) {
    TRACE_ENTRY;
    kmt_spin_lock(&task_lock);
    
    // 从任务列表中移除
    for (int i = 0; i < task_count; i++) {
        if (task_list[i] == task) {
            // 移动后面的任务
            for (int j = i; j < task_count - 1; j++) {
                task_list[j] = task_list[j + 1];
            }
            task_count--;
            break;
        }
    }
    
    kmt_spin_unlock(&task_lock);
    TRACE_EXIT;
}

// 空闲任务函数
static void idle_thread(void *arg) {
    while (1) {
        yield();
    }
}

// 中断处理函数
static Context *kmt_context_save(Event ev, Context *ctx) {
    TRACE_ENTRY;
    int cpu = cpu_current();
    
    if (current_task[cpu]) {
        // 保存当前任务的上下文
        current_task[cpu]->context = ctx;
    }
    
    TRACE_EXIT;
    return NULL;
}

static Context *kmt_schedule(Event ev, Context *ctx) {
    TRACE_ENTRY;
    int cpu = cpu_current();
    
    // 如果没有当前任务，使用空闲任务
    if (!current_task[cpu]) {
        current_task[cpu] = idle_task[cpu];
    }
    
    // 简单的轮转调度
    task_t *next_task = NULL;
    int start_idx = 0;
    
    // 从当前任务开始查找下一个可运行的任务
    for (int i = 0; i < task_count; i++) {
        int idx = (i + start_idx) % task_count;
        if (task_list[idx] && task_list[idx]->state == TASK_RUNNABLE) {
            next_task = task_list[idx];
            break;
        }
    }
    
    // 如果没有找到可运行的任务，使用空闲任务
    if (!next_task) {
        next_task = idle_task[cpu];
    }
    
    // 更新当前任务
    if (current_task[cpu] != next_task) {
        if (current_task[cpu]) {
            current_task[cpu]->state = TASK_RUNNABLE;
            current_task[cpu]->cpu_id = -1;
        }
        current_task[cpu] = next_task;
        next_task->state = TASK_RUNNING;
        next_task->cpu_id = cpu;
    }
    
    TRACE_EXIT;
    return next_task->context;
}

// 初始化函数
void kmt_init() {
    TRACE_ENTRY;
    
    // 初始化任务锁
    kmt_spin_init(&task_lock, "task_lock");
    
    // 注册中断处理器
    os->on_irq(-1000, EVENT_NULL, kmt_context_save);
    os->on_irq(1000, EVENT_NULL, kmt_schedule);
    
    // 为每个CPU创建空闲任务
    for (int i = 0; i < cpu_count(); i++) {
        idle_task[i] = pmm->alloc(sizeof(task_t));
        if (idle_task[i]) {
            strcpy(idle_task[i]->name, "idle");
            idle_task[i]->state = TASK_RUNNABLE;
            idle_task[i]->cpu_id = -1;
            idle_task[i]->next = NULL;
            idle_task[i]->entry = idle_thread;
            idle_task[i]->arg = NULL;
            
            Area stack = {(void *)idle_task[i]->stack, 
                         (void *)(idle_task[i]->stack + STACK_SIZE)};
            idle_task[i]->context = kcontext(stack, idle_thread, NULL);
        }
    }
    
    TRACE_EXIT;
}

// 模块定义
MODULE_DEF(kmt) = {
    .init = kmt_init,
    .create = kmt_create,
    .teardown = kmt_teardown,
    .spin_init = kmt_spin_init,
    .spin_lock = kmt_spin_lock,
    .spin_unlock = kmt_spin_unlock,
    .sem_init = kmt_sem_init,
    .sem_wait = kmt_sem_wait,
    .sem_signal = kmt_sem_signal,
};
