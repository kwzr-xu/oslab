#include "co.h"
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <assert.h>
#include <time.h>
#include <ucontext.h>
#include <stdint.h>
#include <sys/ucontext.h>

#define MAX_CO_NUM 256
#define MAX_NAME_LEN 64
#define MAX_STACK_SIZE (64 * 1024)

struct ucontext_t main_ctx;

struct co {
    char name[MAX_NAME_LEN];
    char stack[MAX_STACK_SIZE];
    void (*f)(void *);
    void *f_arg;
    struct ucontext_t context;
    struct co *pre, *nxt;
    int sched, done;
};

struct co head, tail, *cur_co;
struct co head = {.name = "Head node", .pre = &tail, .nxt = &tail};
struct co tail = {.name = "Tail node", .nxt = &head, .pre = &head};

int co_num = 0, srand_has_been_set = 0;

void set_random_seed() {
    if(!srand_has_been_set){
        srand(time(0));
        srand_has_been_set = 1;
    }
}

struct co *add_node() {
    co_num++;

    struct co *new_co = (struct co *)malloc(sizeof(struct co));
    struct co *last_node = tail.pre;

    last_node->nxt = new_co;
    new_co->nxt = &tail;

    tail.pre = new_co;
    new_co->pre = last_node;

    return new_co;
}

void del_node(struct co* erase) {
    assert(erase != &head && erase != &tail);

    erase->pre->nxt = erase->nxt;
    erase->nxt->pre = erase->pre;
    co_num--;
    free(erase);

    assert(co_num >= 0);
}

struct co *get_random_co() {
    set_random_seed();
    int random_num = rand() % co_num + 1;
    struct co* cur_co_node = &head;

    /* No random, select the next node */
    // random_num = 1;

    /* Visit the random-th node */
    while(random_num--)
        cur_co_node = cur_co_node->nxt;

    /* If it's done, try the next */ 
    while(cur_co_node->done || cur_co_node == &head || cur_co_node == &tail)
        cur_co_node = cur_co_node->nxt;

    return cur_co_node;
}

struct co *co_start(const char *name, void (*func)(void *), void *arg) {
    struct co *new_co = add_node();

    /* Copy content */
    assert(sizeof(name) <= MAX_NAME_LEN);
    strcpy(new_co->name, name);
    new_co->f = func;
    new_co->f_arg = arg;
    getcontext(&new_co->context);
    
    /* Stack pointer */
    new_co->context.uc_stack.ss_sp = new_co->stack;
    new_co->context.uc_stack.ss_size = MAX_STACK_SIZE;

    /* Link the returning ctx */
    new_co->context.uc_link = &main_ctx;
    makecontext(&new_co->context, (void (*)())func, 1, arg);

    new_co->sched = 0;
    new_co->done = 0;

    return new_co;
}

void co_wait(struct co *co) {
    if (co->done)
        del_node(co);
    else {
        cur_co = co;
        while(!co->done){
            swapcontext(&main_ctx, &co->context);
            cur_co->done = 1;
        }
        del_node(co);
    }
}

void co_yield() {
    getcontext(&cur_co->context);

    if (!cur_co->sched){
        cur_co->sched = 1;
        cur_co = get_random_co();
        setcontext(&cur_co->context);
    }
    else
        cur_co->sched = 0;
}