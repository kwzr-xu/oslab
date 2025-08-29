#include <os.h>

// 中断处理器链表
irq_handler_t *irq_handlers = NULL;

// 中断处理函数
static Context *os_trap(Event ev, Context *ctx) {
    Context *next = NULL;
    
    // 按序列号顺序调用中断处理器
    irq_handler_t *handler = irq_handlers;
    while (handler) {
        if (handler->event == EVENT_NULL || handler->event == ev.event) {
            Context *r = handler->handler(ev, ctx);
            if (r && next) {
                panic("return to multiple contexts");
            }
            if (r) next = r;
        }
        handler = handler->next;
    }
    
    if (!next) {
        panic("return to NULL context");
    }
    
    return next;
}

// 注册中断处理器
static void os_on_irq(int seq, int event, handler_t handler) {
    irq_handler_t *new_handler = pmm->alloc(sizeof(irq_handler_t));
    if (!new_handler) {
        panic("failed to allocate irq handler");
    }
    
    new_handler->seq = seq;
    new_handler->event = event;
    new_handler->handler = handler;
    new_handler->next = NULL;
    
    // 按序列号插入到链表中
    if (!irq_handlers || seq < irq_handlers->seq) {
        new_handler->next = irq_handlers;
        irq_handlers = new_handler;
    } else {
        irq_handler_t *prev = irq_handlers;
        while (prev->next && prev->next->seq <= seq) {
            prev = prev->next;
        }
        new_handler->next = prev->next;
        prev->next = new_handler;
    }
}

// 操作系统初始化
static void os_init() {
    pmm->init();
    kmt->init();
}

// 操作系统运行函数
static void os_run() {
    // 每个CPU运行自己的任务
    int cpu = cpu_current();
    printf("Hello World from CPU #%d\n", cpu);
    
    // 主循环
    while (1) {
        // 空闲循环，等待中断
        asm volatile("hlt");
    }
}

// 模块定义
MODULE_DEF(os) = {
    .init = os_init,
    .run = os_run,
    .trap = os_trap,
    .on_irq = os_on_irq,
};
