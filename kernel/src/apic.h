#pragma once
#include <stdint.h>

void apic_init(uint64_t madt_address, uint64_t hhdm_offset);
void apic_timer_init(uint8_t vector);
void apic_send_eoi(void);
