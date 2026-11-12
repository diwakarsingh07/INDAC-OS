#pragma once
#include <stdint.h>
#include <stddef.h>

// Standard ACPI Table Header
struct acpi_header {
    char signature[4];
    uint32_t length;
    uint8_t revision;
    uint8_t checksum;
    char oem_id[6];
    char oem_table_id[8];
    uint32_t oem_revision;
    uint32_t creator_id;
    uint32_t creator_revision;
} __attribute__((packed));

// Extended System Description Table (XSDT)
struct xsdt {
    struct acpi_header header;
    uint64_t table_pointers[]; // Array of 64-bit pointers to other tables
} __attribute__((packed));

// Root System Description Table (RSDT) - ACPI 1.0 Fallback
struct rsdt {
    struct acpi_header header;
    uint32_t table_pointers[]; // Array of 32-bit pointers
} __attribute__((packed));

// Root System Description Pointer (RSDP) - ACPI 2.0+
struct rsdp {
    char signature[8];
    uint8_t checksum;
    char oem_id[6];
    uint8_t revision;
    uint32_t rsdt_address;
    uint32_t length;
    uint64_t xsdt_address;
    uint8_t extended_checksum;
    uint8_t reserved[3];
} __attribute__((packed));

// Multiple APIC Description Table (MADT)
struct madt {
    struct acpi_header header;
    uint32_t local_apic_address;
    uint32_t flags;
    uint8_t entries[];
} __attribute__((packed));

// MADT Entry Header
struct madt_entry {
    uint8_t type;
    uint8_t length;
} __attribute__((packed));

// MADT Type 0: Processor Local APIC
struct madt_local_apic {
    struct madt_entry header;
    uint8_t processor_id;
    uint8_t apic_id;
    uint32_t flags;
} __attribute__((packed));

// MADT Type 1: I/O APIC
struct madt_io_apic {
    struct madt_entry header;
    uint8_t io_apic_id;
    uint8_t reserved;
    uint32_t io_apic_address;
    uint32_t global_system_interrupt_base;
} __attribute__((packed));

// MADT Type 2: Interrupt Source Override (ISO)
struct madt_iso {
    struct madt_entry header;
    uint8_t bus_source;
    uint8_t irq_source;
    uint32_t global_system_interrupt;
    uint16_t flags;
} __attribute__((packed));

void acpi_init(void* rsdp_address, uint64_t hhdm_offset);
struct acpi_header* acpi_find_table(const char* signature);
