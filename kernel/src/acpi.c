#include "acpi.h"
#include "terminal.h"
#include "string.h"

static struct rsdp* root_sdp = NULL;
static struct xsdt* root_xsdt = NULL;
static struct rsdt* root_rsdt = NULL;
static uint64_t vmm_hhdm_offset = 0;

void acpi_init(void* rsdp_address, uint64_t hhdm_offset) {
    if (!rsdp_address) {
        terminal_print("[ACPI] No RSDP provided by bootloader!\n");
        return;
    }

    vmm_hhdm_offset = hhdm_offset;
    root_sdp = (struct rsdp*)rsdp_address;

    if (root_sdp->revision >= 2 && root_sdp->xsdt_address != 0) {
        // We have ACPI 2.0+ with an XSDT
        root_xsdt = (struct xsdt*)(root_sdp->xsdt_address + hhdm_offset);
        terminal_print("[ACPI] Located XSDT (ACPI 2.0+).\n");
    } else {
        // Fallback to RSDT (ACPI 1.0)
        root_rsdt = (struct rsdt*)((uint64_t)root_sdp->rsdt_address + hhdm_offset);
        terminal_print("[ACPI] Located RSDT (ACPI 1.0 Fallback).\n");
    }
}

struct acpi_header* acpi_find_table(const char* signature) {
    if (root_xsdt) {
        int entries = (root_xsdt->header.length - sizeof(struct acpi_header)) / 8;
        
        for (int i = 0; i < entries; i++) {
            struct acpi_header* table = (struct acpi_header*)(root_xsdt->table_pointers[i] + vmm_hhdm_offset);
            
            int match = 1;
            for (int j = 0; j < 4; j++) {
                if (table->signature[j] != signature[j]) {
                    match = 0;
                    break;
                }
            }

            if (match) return table;
        }
    } else if (root_rsdt) {
        int entries = (root_rsdt->header.length - sizeof(struct acpi_header)) / 4;
        
        for (int i = 0; i < entries; i++) {
            // RSDT uses 32-bit pointers
            struct acpi_header* table = (struct acpi_header*)((uint64_t)root_rsdt->table_pointers[i] + vmm_hhdm_offset);
            
            int match = 1;
            for (int j = 0; j < 4; j++) {
                if (table->signature[j] != signature[j]) {
                    match = 0;
                    break;
                }
            }

            if (match) return table;
        }
    }

    return NULL;
}
