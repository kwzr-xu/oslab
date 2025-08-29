// 测试用的threads.h - 提供多线程支持
#ifndef THREADS_H__
#define THREADS_H__

#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>

// 线程函数类型
typedef void (*thread_entry_t)(int tid);

// 创建线程
static inline int create_thread(thread_entry_t entry) {
    pthread_t thread;
    static int tid = 0;
    int current_tid = __sync_fetch_and_add(&tid, 1);
    
    if (pthread_create(&thread, NULL, (void *(*)(void *))entry, (void *)(long)current_tid) != 0) {
        perror("pthread_create");
        return -1;
    }
    
    pthread_detach(thread);
    return current_tid;
}

// 等待所有线程完成
static inline void join_threads(void (*goodbye)()) {
    // 简单等待一下
    sleep(1);  // 1秒
    if (goodbye) goodbye();
}

// 获取当前线程ID（重命名避免冲突）
static inline int get_current_thread_id() {
    return (int)(long)pthread_self();
}

// 获取CPU数量（重命名避免冲突）
static inline int get_cpu_count() {
    return 4;  // 模拟4个CPU
}

// 原子交换（重命名避免冲突）
static inline int atomic_exchange(int *addr, int newval) {
    return __sync_lock_test_and_set(addr, newval);
}

#endif
