#include "tss.h"
#include "gdt.h"
#include "string.h"
#include "terminal.h"

static tss_t tss;

// Dedicated 16KB stack for Double Faults to prevent Triple Faults
uint8_t double_fault_stack[16384] __attribute__((aligned(16)));

void tss_init(void) {
    memset(&tss, 0, sizeof(tss_t));
    
    // Set up IST1 for the Double Fault handler
    tss.ist1 = (uint64_t)&double_fault_stack[0] + 16384;
    
    // Set the I/O port bitmap offset to sizeof(tss_t)
    // This tells the CPU there is no I/O bitmap, meaning all Ring 3 I/O operations will fault
    tss.iopb_offset = sizeof(tss_t);
    
    // The TSS descriptor occupies two consecutive GDT slots (indices 5 and 6)
    gdt_set_tss(5, (uint64_t)&tss, sizeof(tss_t) - 1);
    
    // Load the Task Register (TR) with the offset to the TSS descriptor
    // Index 5 in GDT is offset 0x28 (5 * 8 bytes)
    // The RPL (Requested Privilege Level) is 0
    asm volatile("ltr %%ax" : : "a"(0x28));
    
    terminal_print("[TSS] Task State Segment initialized and loaded.\n");
}

void tss_set_kernel_stack(uint64_t stack) {
    tss.rsp0 = stack;
}
