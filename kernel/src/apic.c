#include "apic.h"
#include "acpi.h"
#include "terminal.h"
#include "io.h"
#include "vmm.h"

// APIC Register Offsets
#define APIC_ID_REGISTER           0x020
#define APIC_VERSION_REGISTER      0x030
#define APIC_EOI                   0x0B0
#define APIC_SPURIOUS_VECTOR       0x0F0
#define APIC_ICR_LOW               0x300
#define APIC_ICR_HIGH              0x310
#define APIC_LVT_TIMER             0x320
#define APIC_LVT_THERMAL           0x330
#define APIC_LVT_PERF              0x340
#define APIC_LVT_LINT0             0x350
#define APIC_LVT_LINT1             0x360
#define APIC_LVT_ERROR             0x370
#define APIC_TIMER_INIT_COUNT      0x380
#define APIC_TIMER_CURR_COUNT      0x390
#define APIC_TIMER_DIVIDE          0x3E0

#define IA32_APIC_BASE_MSR         0x1B
#define IA32_APIC_BASE_MSR_ENABLE  0x800

static volatile uint32_t* lapic_base = NULL;

static inline uint64_t rdmsr(uint32_t msr) {
    uint32_t low, high;
    asm volatile("rdmsr" : "=a"(low), "=d"(high) : "c"(msr));
    return ((uint64_t)high << 32) | low;
}

static inline void wrmsr(uint32_t msr, uint64_t value) {
    uint32_t low = value & 0xFFFFFFFF;
    uint32_t high = value >> 32;
    asm volatile("wrmsr" : : "a"(low), "d"(high), "c"(msr));
}



static void apic_write(uint32_t reg, uint32_t value) {
    *(volatile uint32_t*)((uint8_t*)lapic_base + reg) = value;
}

static void print_hex(uint64_t value) {
    char buffer[20];
    buffer[0] = '0';
    buffer[1] = 'x';
    int idx = 2;
    // Extract 16 hex digits
    for (int i = 15; i >= 0; i--) {
        uint8_t nibble = (value >> (i * 4)) & 0xF;
        if (nibble < 10) buffer[idx++] = '0' + nibble;
        else buffer[idx++] = 'A' + (nibble - 10);
    }
    buffer[idx] = '\n';
    buffer[idx+1] = '\0';
    terminal_print(buffer);
}

void apic_init(uint64_t madt_address, uint64_t hhdm_offset) {
    struct madt* madt_table = (struct madt*)madt_address;
    
    outb(0x21, 0xFF);
    outb(0xA1, 0xFF);
    terminal_print("[APIC] Legacy PIC disabled.\n");
    
    lapic_base = (volatile uint32_t*)(uint64_t)(madt_table->local_apic_address + hhdm_offset);
    terminal_print("[APIC] MADT LAPIC Physical: ");
    print_hex((uint64_t)madt_table->local_apic_address);
    terminal_print("[APIC] MADT LAPIC Virtual:  ");
    print_hex((uint64_t)lapic_base);
    
    // CRITICAL FIX: The Local APIC MMIO region is often NOT mapped as writeable 
    // by the bootloader because it is "Reserved" hardware memory!
    // We MUST manually map the page in our VMM with the WRITE flag, and disable caching (PCD = 1 << 4).
    vmm_map_page(vmm_get_current_pml4(), (uint64_t)lapic_base, (uint64_t)madt_table->local_apic_address, PAGE_FLAG_PRESENT | PAGE_FLAG_WRITE | (1ULL << 4));
    
    uint64_t apic_base_msr = rdmsr(IA32_APIC_BASE_MSR);
    terminal_print("[APIC] Current MSR 0x1B:    ");
    print_hex(apic_base_msr);
    
    apic_base_msr |= IA32_APIC_BASE_MSR_ENABLE;
    wrmsr(IA32_APIC_BASE_MSR, apic_base_msr);
    terminal_print("[APIC] MSR Updated.\n");

    // Enable the Local APIC Spurious Interrupt Vector Register (SIVR)
    apic_write(APIC_SPURIOUS_VECTOR, 0x1FF);
    terminal_print("[APIC] Local APIC enabled successfully.\n");
}

void apic_timer_init(uint8_t vector) {
    if (!lapic_base) return;
    
    // Set Timer Divide Configuration Register to divide by 16 (value 0x3)
    apic_write(APIC_TIMER_DIVIDE, 0x3);
    
    // Set the Timer LVT to Periodic mode (bit 17) and the specified vector
    // 0x20000 = Periodic Mode
    apic_write(APIC_LVT_TIMER, 0x20000 | vector);
    
    // Set the Initial Count Register to ~100,000 for a buttery smooth 60Hz tick on KVM/QEMU!
    // (Assuming a standard 100MHz APIC base clock: 100MHz / 16 = 6.25MHz. 6.25MHz / 100,000 = 62.5 FPS!)
    apic_write(APIC_TIMER_INIT_COUNT, 100000);
    
    terminal_print("[APIC] High-precision APIC Timer configured.\n");
}

void apic_send_eoi(void) {
    if (lapic_base) {
        apic_write(APIC_EOI, 0);
    }
}
