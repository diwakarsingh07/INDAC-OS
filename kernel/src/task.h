#pragma once
#include <stdint.h>
#include <stddef.h>

#define MAX_THREADS 16

typedef struct {
    uint64_t rsp;
    uint64_t stack_base;
    int state; // 0: Empty, 1: Running, 2: Ready
} thread_t;

void tasking_init(void);
void thread_create(void (*entry_point)(void));
void schedule(void);
void thread_yield(void);
void jump_to_ring3(uint64_t entry_point, uint64_t user_stack);
