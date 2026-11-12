#include "ioapic.h"
#include "acpi.h"
#include "terminal.h"
#include "vmm.h"

#define IOAPIC_IOREGSEL  0x00
#define IOAPIC_IOWIN     0x10

static volatile uint32_t* ioapic_base = NULL;
static uint32_t isa_irq_to_gsi[16];

static uint32_t ioapic_read(uint8_t reg) {
    *(volatile uint32_t*)((uint8_t*)ioapic_base + IOAPIC_IOREGSEL) = reg;
    return *(volatile uint32_t*)((uint8_t*)ioapic_base + IOAPIC_IOWIN);
}

static void ioapic_write(uint8_t reg, uint32_t value) {
    *(volatile uint32_t*)((uint8_t*)ioapic_base + IOAPIC_IOREGSEL) = reg;
    *(volatile uint32_t*)((uint8_t*)ioapic_base + IOAPIC_IOWIN) = value;
}

void ioapic_set_entry(uint8_t irq, uint8_t vector) {
    if (!ioapic_base) return;
    
    // Determine the Global System Interrupt (GSI) for this IRQ
    uint32_t gsi = (irq < 16) ? isa_irq_to_gsi[irq] : irq;

    // Redirection table entry registers start at 0x10
    // 0x10 + 2 * GSI
    uint8_t reg = 0x10 + (2 * gsi);
    
    // Lower 32 bits: vector, delivery mode, dest mode, status, pin polarity, trigger mode, mask
    // We want: unmasked, edge triggered, active high, physical destination
    uint32_t low = vector;
    
    // Upper 32 bits: destination APIC ID (0 means send to CPU 0)
    uint32_t high = 0;

    ioapic_write(reg, low);
    ioapic_write(reg + 1, high);
}

void ioapic_init(uint64_t madt_address, uint64_t hhdm_offset) {
    struct madt* madt_table = (struct madt*)madt_address;
    
    // Default 1:1 mapping for ISA IRQs 0..15
    for (int i = 0; i < 16; i++) {
        isa_irq_to_gsi[i] = i;
    }

    uint8_t* ptr = madt_table->entries;
    uint8_t* end = (uint8_t*)madt_table + madt_table->header.length;
    
    uint32_t ioapic_phys = 0;

    while (ptr < end) {
        struct madt_entry* entry = (struct madt_entry*)ptr;
        
        if (entry->type == 1) { // I/O APIC
            struct madt_io_apic* ioapic = (struct madt_io_apic*)entry;
            ioapic_phys = ioapic->io_apic_address;
            terminal_print("[IOAPIC] Found IOAPIC at physical address.\n");
        } 
        else if (entry->type == 2) { // Interrupt Source Override
            struct madt_iso* iso = (struct madt_iso*)entry;
            if (iso->irq_source < 16) {
                isa_irq_to_gsi[iso->irq_source] = iso->global_system_interrupt;
                if (iso->irq_source == 1) {
                    terminal_print("[IOAPIC] Found Keyboard IRQ Override.\n");
                }
            }
        }
        
        ptr += entry->length;
    }
    
    if (ioapic_phys == 0) {
        terminal_print("[IOAPIC] Failed to find IOAPIC in MADT!\n");
        return;
    }

    ioapic_base = (volatile uint32_t*)(uint64_t)(ioapic_phys + hhdm_offset);
    
    // Map the IOAPIC MMIO region explicitly (Reserved memory)
    vmm_map_page(vmm_get_current_pml4(), (uint64_t)ioapic_base, ioapic_phys, PAGE_FLAG_PRESENT | PAGE_FLAG_WRITE | (1ULL << 4));
    
    // Read the max number of redirection entries
    uint32_t ver = ioapic_read(0x01);
    uint32_t max_intr = (ver >> 16) & 0xFF;
    
    // Mask all interrupts by default
    for (uint32_t i = 0; i <= max_intr; i++) {
        uint8_t reg = 0x10 + (2 * i);
        ioapic_write(reg, 0x10000); // Set mask bit (bit 16)
        ioapic_write(reg + 1, 0);
    }
    
    terminal_print("[IOAPIC] Initialized and all IRQs masked.\n");
}
