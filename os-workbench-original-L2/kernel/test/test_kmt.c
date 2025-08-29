#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <pthread.h>

// 模拟AbstractMachine的类型和函数
typedef struct {
    int id;
    char name[32];
} task_t;

typedef struct {
    int locked;
    char name[32];
} spinlock_t;

typedef struct {
    int value;
    char name[32];
    spinlock_t lock;
} sem_t;

// 模拟函数
void kmt_spin_init(spinlock_t *lk, const char *name) {
    lk->locked = 0;
    strncpy(lk->name, name, 31);
    lk->name[31] = '\0';
}

void kmt_spin_lock(spinlock_t *lk) {
    while (__sync_lock_test_and_set(&lk->locked, 1)) {
        // 自旋等待
    }
}

void kmt_spin_unlock(spinlock_t *lk) {
    __sync_lock_release(&lk->locked);
}

void kmt_sem_init(sem_t *sem, const char *name, int value) {
    strncpy(sem->name, name, 31);
    sem->name[31] = '\0';
    sem->value = value;
    kmt_spin_init(&sem->lock, name);
}

void kmt_sem_wait(sem_t *sem) {
    kmt_spin_lock(&sem->lock);
    while (sem->value <= 0) {
        kmt_spin_unlock(&sem->lock);
        usleep(1000); // 等待1ms
        kmt_spin_lock(&sem->lock);
    }
    sem->value--;
    kmt_spin_unlock(&sem->lock);
}

void kmt_sem_signal(sem_t *sem) {
    kmt_spin_lock(&sem->lock);
    sem->value++;
    kmt_spin_unlock(&sem->lock);
}

// 测试用的全局变量
static int test_counter = 0;
static spinlock_t test_lock;
static sem_t test_sem;

// 测试任务1：计数器递增
static void test_task1(void *arg) {
    int id = *(int*)arg;
    printf("Task %d started\n", id);
    
    for (int i = 0; i < 5; i++) {
        kmt_spin_lock(&test_lock);
        test_counter++;
        printf("Task %d: counter = %d\n", id, test_counter);
        kmt_spin_unlock(&test_lock);
        
        // 让出CPU
        usleep(1000);
    }
    
    printf("Task %d finished\n", id);
}

// 测试任务2：信号量测试
static void test_task2(void *arg) {
    int id = *(int*)arg;
    printf("Task %d started\n", id);
    
    for (int i = 0; i < 3; i++) {
        printf("Task %d: waiting for semaphore\n", id);
        kmt_sem_wait(&test_sem);
        printf("Task %d: got semaphore, counter = %d\n", id, test_counter);
        
        kmt_spin_lock(&test_lock);
        test_counter++;
        kmt_spin_unlock(&test_lock);
        
        // 让出CPU
        usleep(1000);
    }
    
    printf("Task %d finished\n", id);
}

// 主测试函数
static void run_kmt_tests() {
    printf("=== KMT Tests Start ===\n");
    
    // 初始化锁和信号量
    kmt_spin_init(&test_lock, "test_lock");
    kmt_sem_init(&test_sem, "test_sem", 2);  // 初始值为2
    
    printf("Initialized lock and semaphore\n");
    printf("Final counter value: %d\n", test_counter);
    printf("=== KMT Tests Finished ===\n");
}

// 测试入口点
int main(int argc, char *argv[]) {
    printf("KMT Test Program Started\n");
    if (argc > 1) {
        printf("Arguments: %s\n", argv[1]);
    }
    
    // 运行测试
    run_kmt_tests();
    
    printf("All tests completed\n");
    return 0;
}
