// pmm.c - L1实验：物理内存管理 (Physical Memory Management)
#include <am.h>
#include <amdev.h>
#include <klib.h>
#include <klib-macros.h>

// 内存块结构体
typedef struct mem_block {
    size_t size;           // 块大小
    int used;              // 是否被使用 (1=已使用, 0=空闲)
    struct mem_block *next; // 下一个块
    struct mem_block *prev; // 上一个块
} mem_block_t;

// 简单的自旋锁实现
typedef struct {
    int locked;
} simple_spinlock_t;

static void spinlock_init(simple_spinlock_t *lock) {
    lock->locked = 0;
}

static void spinlock_acquire(simple_spinlock_t *lock) {
    while (atomic_xchg(&lock->locked, 1) != 0) {
        // 自旋等待
    }
}

static void spinlock_release(simple_spinlock_t *lock) {
    lock->locked = 0;
}

// 简单的输出函数（替代printf）
static void puts(const char *s) {
    for (; *s; s++) putch(*s);
}

static void putint(int n) {
    if (n < 0) {
        putch('-');
        n = -n;
    }
    if (n >= 10) putint(n / 10);
    putch('0' + (n % 10));
}

static void putsize_t(size_t n) {
    if (n >= 10) putsize_t(n / 10);
    putch('0' + (n % 10));
}

static void putptr(void *ptr) {
    uintptr_t addr = (uintptr_t)ptr;
    putch('0');
    putch('x');
    for (int i = sizeof(uintptr_t) * 2 - 1; i >= 0; i--) {
        int digit = (addr >> (i * 4)) & 0xF;
        if (digit < 10) putch('0' + digit);
        else putch('a' + digit - 10);
    }
}

// 简单的memset实现
static void *simple_memset(void *s, int c, size_t n) {
    unsigned char *p = (unsigned char *)s;
    for (size_t i = 0; i < n; i++) {
        p[i] = (unsigned char)c;
    }
    return s;
}

// 全局变量
static mem_block_t *free_list = NULL;  // 空闲链表头
static mem_block_t *used_list = NULL;  // 已使用链表头
static simple_spinlock_t pmm_lock;     // 内存管理锁

// 初始化物理内存管理器
static void pmm_init() {
    // 初始化锁
    spinlock_init(&pmm_lock);
    
    // 使用AbstractMachine提供的heap变量
    extern Area heap;
    puts("PMM: Initializing with heap [");
    putptr(heap.start);
    puts(", ");
    putptr(heap.end);
    puts(")\n");
    
    // 创建初始空闲块
    free_list = (mem_block_t *)heap.start;
    free_list->size = (char *)heap.end - (char *)heap.start - sizeof(mem_block_t);
    free_list->used = 0;
    free_list->next = NULL;
    free_list->prev = NULL;
    
    used_list = NULL;
    
    puts("PMM: Initial free block: size=");
    putsize_t(free_list->size);
    puts(" bytes\n");
}

// 计算对齐后的大小
static size_t align_size(size_t size) {
    size_t alignment = 1;
    while (alignment < size && alignment < 4096) {  // 最大对齐到4KB
        alignment <<= 1;
    }
    return alignment;
}

// 内存分配函数
static void *kalloc(size_t size) {
    if (size == 0 || size > 16 * 1024 * 1024) {  // 拒绝超过16MB的分配
        return NULL;
    }
    
    // 计算对齐后的大小和需要的总大小
    size_t aligned_size = align_size(size);
    size_t total_size = aligned_size + sizeof(mem_block_t);
    
    spinlock_acquire(&pmm_lock);
    
    // 查找合适的空闲块
    mem_block_t *block = free_list;
    mem_block_t *best_block = NULL;
    size_t best_size = SIZE_MAX;
    
    while (block) {
        if (!block->used && block->size >= total_size) {
            // 找到足够大的块，选择最小的合适块以减少碎片
            if (block->size < best_size) {
                best_size = block->size;
                best_block = block;
            }
        }
        block = block->next;
    }
    
    if (!best_block) {
        spinlock_release(&pmm_lock);
        return NULL;  // 没有足够的空闲内存
    }
    
    // 分割块（如果剩余空间足够大）
    if (best_block->size >= total_size + sizeof(mem_block_t) + 64) {  // 至少保留64字节
        mem_block_t *new_block = (mem_block_t *)((char *)best_block + total_size);
        new_block->size = best_block->size - total_size;
        new_block->used = 0;
        new_block->next = best_block->next;
        new_block->prev = best_block;
        
        if (best_block->next) {
            best_block->next->prev = new_block;
        }
        best_block->next = new_block;
        best_block->size = total_size;
    }
    
    // 标记为已使用
    best_block->used = 1;
    
    // 从空闲链表移除
    if (best_block->prev) {
        best_block->prev->next = best_block->next;
    } else {
        free_list = best_block->next;
    }
    if (best_block->next) {
        best_block->next->prev = best_block->prev;
    }
    
    // 添加到已使用链表
    best_block->next = used_list;
    best_block->prev = NULL;
    if (used_list) {
        used_list->prev = best_block;
    }
    used_list = best_block;
    
    spinlock_release(&pmm_lock);
    
    // 返回用户可用的内存地址
    void *ptr = (char *)best_block + sizeof(mem_block_t);
    
    // 初始化内存为0（可选）
    simple_memset(ptr, 0, aligned_size);
    
    puts("PMM: Allocated ");
    putsize_t(size);
    puts(" bytes at ");
    putptr(ptr);
    puts(" (aligned to ");
    putsize_t(aligned_size);
    puts(")\n");
    return ptr;
}

// 内存释放函数
static void kfree(void *ptr) {
    if (!ptr) return;
    
    spinlock_acquire(&pmm_lock);
    
    // 找到对应的内存块
    mem_block_t *block = (mem_block_t *)((char *)ptr - sizeof(mem_block_t));
    
    if (!block->used) {
        spinlock_release(&pmm_lock);
        puts("PMM: Warning: Attempting to free already freed memory at ");
        putptr(ptr);
        puts("\n");
        return;
    }
    
    // 从已使用链表移除
    if (block->prev) {
        block->prev->next = block->next;
    } else {
        used_list = block->next;
    }
    if (block->next) {
        block->next->prev = block->prev;
    }
    
    // 标记为未使用
    block->used = 0;
    
    // 尝试合并相邻的空闲块
    mem_block_t *prev_block = block->prev;
    mem_block_t *next_block = block->next;
    
    // 合并前一个块
    if (prev_block && !prev_block->used) {
        prev_block->size += block->size;
        prev_block->next = block->next;
        if (block->next) {
            block->next->prev = prev_block;
        }
        block = prev_block;
    }
    
    // 合并后一个块
    if (next_block && !next_block->used) {
        block->size += next_block->size;
        block->next = next_block->next;
        if (next_block->next) {
            next_block->next->prev = block;
        }
    }
    
    // 添加到空闲链表头部
    block->next = free_list;
    block->prev = NULL;
    if (free_list) {
        free_list->prev = block;
    }
    free_list = block;
    
    spinlock_release(&pmm_lock);
    
    puts("PMM: Freed memory at ");
    putptr(ptr);
    puts(", size=");
    putsize_t(block->size);
    puts(" bytes\n");
}

// 打印内存使用情况
static void pmm_status() {
    spinlock_acquire(&pmm_lock);
    
    size_t total_free = 0;
    size_t total_used = 0;
    int free_blocks = 0;
    int used_blocks = 0;
    
    mem_block_t *block = free_list;
    while (block) {
        total_free += block->size;
        free_blocks++;
        block = block->next;
    }
    
    block = used_list;
    while (block) {
        total_used += block->size;
        used_blocks++;
        block = block->next;
    }
    
    spinlock_release(&pmm_lock);
    
    puts("PMM Status:\n");
    puts("  Free blocks: ");
    putint(free_blocks);
    puts(", Total free: ");
    putsize_t(total_free);
    puts(" bytes\n");
    puts("  Used blocks: ");
    putint(used_blocks);
    puts(", Total used: ");
    putsize_t(total_used);
    puts(" bytes\n");
    puts("  Total memory: ");
    putsize_t(total_free + total_used);
    puts(" bytes\n");
}

// 压力测试函数
static void stress_test() {
    puts("Starting PMM stress test...\n");
    
    // 分配一些内存
    void *ptrs[100];
    int ptr_count = 0;
    
    for (int i = 0; i < 50; i++) {
        size_t size = (i % 10 + 1) * 64;  // 64, 128, 192, ..., 640 bytes
        ptrs[ptr_count] = kalloc(size);
        if (ptrs[ptr_count]) {
            puts("Allocated ");
            putsize_t(size);
            puts(" bytes at ");
            putptr(ptrs[ptr_count]);
            puts("\n");
            ptr_count++;
        }
    }
    
    pmm_status();
    
    // 释放一些内存
    for (int i = 0; i < ptr_count; i += 2) {
        if (ptrs[i]) {
            puts("Freeing memory at ");
            putptr(ptrs[i]);
            puts("\n");
            kfree(ptrs[i]);
            ptrs[i] = NULL;
        }
    }
    
    pmm_status();
    
    // 再分配一些内存
    for (int i = 0; i < 30; i++) {
        size_t size = (i % 5 + 1) * 128;  // 128, 256, 384, 512, 640 bytes
        ptrs[ptr_count] = kalloc(size);
        if (ptrs[ptr_count]) {
            puts("Allocated ");
            putsize_t(size);
            puts(" bytes at ");
            putptr(ptrs[ptr_count]);
            puts("\n");
            ptr_count++;
        }
    }
    
    pmm_status();
    
    // 释放所有内存
    for (int i = 0; i < ptr_count; i++) {
        if (ptrs[i]) {
            puts("Freeing memory at ");
            putptr(ptrs[i]);
            puts("\n");
            kfree(ptrs[i]);
        }
    }
    
    pmm_status();
    puts("PMM stress test completed!\n");
}

// 主函数
int main(const char *args) {
    puts("L1 PMM Test - Physical Memory Management\n");
    puts("Arguments: \"");
    puts(args);
    puts("\"\n");
    puts("Architecture: ");
    puts(__ISA__);
    puts("\n");
    
    // 初始化物理内存管理器
    pmm_init();
    
    // 运行压力测试
    stress_test();
    
    puts("Press any key to exit...\n");
    while (1) {
        AM_INPUT_KEYBRD_T event = { .keycode = AM_KEY_NONE };
        ioe_read(AM_INPUT_KEYBRD, &event);
        if (event.keycode != AM_KEY_NONE && event.keydown) {
            puts("Key pressed: ");
            putint(event.keycode);
            puts(", exiting...\n");
            break;
        }
    }
    
    return 0;
}
