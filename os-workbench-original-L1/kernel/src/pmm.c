#include <common.h>
#include <klib.h>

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

// 全局变量
static mem_block_t *free_list = NULL;  // 空闲链表头
static mem_block_t *used_list = NULL;  // 已使用链表头
static simple_spinlock_t pmm_lock;     // 内存管理锁

// 计算对齐后的大小
static size_t align_size(size_t size) {
    size_t alignment = 1;
    while (alignment < size && alignment < 4096) {  // 最大对齐到4KB
        alignment <<= 1;
    }
    return alignment;
}

// 计算对齐后的地址
static uintptr_t align_up(uintptr_t addr, size_t alignment) {
    return (addr + alignment - 1) & ~(alignment - 1);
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
    
    // 计算用户可用的内存地址
    void *user_ptr = (char *)best_block + sizeof(mem_block_t);
    uintptr_t user_addr = (uintptr_t)user_ptr;
    
    // 检查是否需要对齐
    uintptr_t aligned_addr = align_up(user_addr, aligned_size);
    size_t alignment_offset = aligned_addr - user_addr;
    
    // 如果需要对整个块进行对齐，需要额外的空间
    if (alignment_offset > 0) {
        total_size += alignment_offset;
        
        // 重新检查块是否足够大
        if (best_block->size < total_size) {
            spinlock_release(&pmm_lock);
            return NULL;  // 块不够大，无法满足对齐要求
        }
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
    
    // 返回对齐后的用户地址
    void *aligned_ptr = (void *)aligned_addr;
    
    // 初始化内存为0（可选）
    memset(aligned_ptr, 0, aligned_size);
    
    return aligned_ptr;
}

// 内存释放函数
static void kfree(void *ptr) {
    if (!ptr) return;
    
    spinlock_acquire(&pmm_lock);
    
    // 找到对应的内存块
    mem_block_t *block = (mem_block_t *)((char *)ptr - sizeof(mem_block_t));
    
    if (!block->used) {
        spinlock_release(&pmm_lock);
        return;  // 已经释放过了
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
}

// 初始化物理内存管理器
static void pmm_init() {
    // 初始化锁
    spinlock_init(&pmm_lock);
    
    // 获取堆区信息
    uintptr_t pmsize = ((uintptr_t)heap.end - (uintptr_t)heap.start);
    
    printf("Got %ld MiB heap: [%p, %p)\n", pmsize >> 20, heap.start, heap.end);
    
    // 创建初始空闲块
    free_list = (mem_block_t *)heap.start;
    free_list->size = (char *)heap.end - (char *)heap.start - sizeof(mem_block_t);
    free_list->used = 0;
    free_list->next = NULL;
    free_list->prev = NULL;
    
    used_list = NULL;
    
    printf("PMM: Initialized with %ld MiB free memory\n", free_list->size >> 20);
}

MODULE_DEF(pmm) = {
    .init  = pmm_init,
    .alloc = kalloc,
    .free  = kfree,
};
