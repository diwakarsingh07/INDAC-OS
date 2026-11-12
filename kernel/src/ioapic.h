#pragma once
#include <stdint.h>
#include <stddef.h>

void ioapic_init(uint64_t madt_address, uint64_t hhdm_offset);
void ioapic_set_entry(uint8_t irq, uint8_t vector);
