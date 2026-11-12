#include "task.h"
#include "heap.h"
#include "terminal.h"

thread_t threads[MAX_THREADS];
int current_thread = -1;
int tasking_enabled = 0;

uint64_t syscall_kernel_stack = 0;

extern void switch_context(uint64_t* old_rsp_ptr, uint64_t new_rsp);
extern void thread_stub(void);

void tasking_init(void) {
    for (int i = 0; i < MAX_THREADS; i++) {
        threads[i].state = 0;
    }
    
    // Create the "Main" kernel thread (the one currently running)
    threads[0].state = 1; // Running
    threads[0].stack_base = 0;
    current_thread = 0;
    
    terminal_print("[TASK] Multitasking Engine Initialized.\n");
    tasking_enabled = 1;
}

void thread_create(void (*entry_point)(void)) {
    int slot = -1;
    for (int i = 0; i < MAX_THREADS; i++) {
        if (threads[i].state == 0) {
            slot = i;
            break;
        }
    }
    
    if (slot == -1) {
        terminal_print("[TASK] Error: Max threads reached!\n");
        return;
    }
    
    // Allocate 16 KB stack from the heap
    void* stack = kmalloc(16384);
    if (!stack) {
        terminal_print("[TASK] Error: Out of memory for thread stack!\n");
        return;
    }
    
    // Stack grows downwards
    uint64_t stack_top = (uint64_t)stack + 16384;
    
    // CRITICAL ALIGNMENT FIX: Force 16-byte alignment for System V ABI compatibility!
    // If we don't do this, GCC-generated SSE instructions inside the thread will cause a Triple Fault!
    stack_top = stack_top & ~15ULL;
    
    uint64_t* sp = (uint64_t*)stack_top;
    
    // Fake the stack to look exactly like what switch_context expects when it 'ret's
    *(--sp) = (uint64_t)entry_point; // RDI (for pop rdi in thread_stub)
    *(--sp) = (uint64_t)thread_stub; // Return address for switch_context
    
    // Callee-saved registers popped by switch_context
    *(--sp) = 0; // r15
    *(--sp) = 0; // r14
    *(--sp) = 0; // r13
    *(--sp) = 0; // r12
    *(--sp) = 0; // rbp
    *(--sp) = 0; // rbx
    
    threads[slot].rsp = (uint64_t)sp;
    threads[slot].stack_base = (uint64_t)stack;
    threads[slot].state = 2; // Ready to run
}

void schedule(void) {
    if (!tasking_enabled) return;

    int old_thread = current_thread;
    int next_thread = current_thread;
    
    // Round-Robin search for the next Ready/Running thread
    for (int i = 0; i < MAX_THREADS; i++) {
        next_thread = (next_thread + 1) % MAX_THREADS;
        if (threads[next_thread].state != 0) {
            break;
        }
    }
    
    if (old_thread == next_thread) return; // Nothing to switch to
    
    current_thread = next_thread;
    
    // Update the Kernel Stack pointers for Ring 3 transitions
    // The stack grows down, so the base is stack + 16KB
    extern void tss_set_kernel_stack(uint64_t stack);
    uint64_t new_kstack = threads[next_thread].stack_base + 16384;
    new_kstack &= ~15ULL; // Ensure 16-byte alignment
    
    tss_set_kernel_stack(new_kstack);
    
    extern uint64_t syscall_kernel_stack;
    syscall_kernel_stack = new_kstack;
    
    // Switch CPU contexts!
    switch_context(&threads[old_thread].rsp, threads[next_thread].rsp);
}

void thread_yield(void) {
    if (!tasking_enabled) return;
    
    // Explicitly call the scheduler to yield the CPU to the next thread
    // We disable interrupts briefly so we aren't preempted while yielding
    asm volatile("cli");
    schedule();
    asm volatile("sti");
}
