#include "pci.h"
#include "io.h"
#include "terminal.h"

uint32_t pci_read_dword(uint16_t bus, uint16_t slot, uint16_t func, uint8_t offset) {
    uint32_t address = (uint32_t)((((uint32_t)bus) << 16) | (((uint32_t)slot) << 11) | (((uint32_t)func) << 8) | (offset & 0xFC) | 0x80000000);
    outl(PCI_CONFIG_ADDRESS, address);
    return inl(PCI_CONFIG_DATA);
}

uint16_t pci_read_word(uint16_t bus, uint16_t slot, uint16_t func, uint8_t offset) {
    uint32_t address = (uint32_t)((((uint32_t)bus) << 16) | (((uint32_t)slot) << 11) | (((uint32_t)func) << 8) | (offset & 0xFC) | 0x80000000);
    outl(PCI_CONFIG_ADDRESS, address);
    return (uint16_t)((inl(PCI_CONFIG_DATA) >> ((offset & 2) * 8)) & 0xFFFF);
}

uint8_t pci_read_byte(uint16_t bus, uint16_t slot, uint16_t func, uint8_t offset) {
    uint32_t address = (uint32_t)((((uint32_t)bus) << 16) | (((uint32_t)slot) << 11) | (((uint32_t)func) << 8) | (offset & 0xFC) | 0x80000000);
    outl(PCI_CONFIG_ADDRESS, address);
    return (uint8_t)((inl(PCI_CONFIG_DATA) >> ((offset & 3) * 8)) & 0xFF);
}

void pci_write_dword(uint16_t bus, uint16_t slot, uint16_t func, uint8_t offset, uint32_t val) {
    uint32_t address = (uint32_t)((((uint32_t)bus) << 16) | (((uint32_t)slot) << 11) | (((uint32_t)func) << 8) | (offset & 0xFC) | 0x80000000);
    outl(PCI_CONFIG_ADDRESS, address);
    outl(PCI_CONFIG_DATA, val);
}

void pci_write_word(uint16_t bus, uint16_t slot, uint16_t func, uint8_t offset, uint16_t val) {
    uint32_t address = (uint32_t)((((uint32_t)bus) << 16) | (((uint32_t)slot) << 11) | (((uint32_t)func) << 8) | (offset & 0xFC) | 0x80000000);
    outl(PCI_CONFIG_ADDRESS, address);
    uint32_t curr = inl(PCI_CONFIG_DATA);
    if (offset & 2) {
        curr = (curr & 0x0000FFFF) | ((uint32_t)val << 16);
    } else {
        curr = (curr & 0xFFFF0000) | val;
    }
    outl(PCI_CONFIG_DATA, curr);
}

void pci_write_byte(uint16_t bus, uint16_t slot, uint16_t func, uint8_t offset, uint8_t val) {
    uint32_t address = (uint32_t)((((uint32_t)bus) << 16) | (((uint32_t)slot) << 11) | (((uint32_t)func) << 8) | (offset & 0xFC) | 0x80000000);
    outl(PCI_CONFIG_ADDRESS, address);
    uint32_t curr = inl(PCI_CONFIG_DATA);
    uint32_t shift = (offset & 3) * 8;
    curr = (curr & ~(0xFF << shift)) | ((uint32_t)val << shift);
    outl(PCI_CONFIG_DATA, curr);
}

const char* pci_get_class_name(uint8_t class_code, uint8_t subclass) {
    switch (class_code) {
        case 0x01: // Mass Storage Controller
            switch (subclass) {
                case 0x01: return "IDE Controller";
                case 0x06: return "SATA Controller";
                default: return "Mass Storage Controller";
            }
        case 0x02: // Network Controller
            switch (subclass) {
                case 0x00: return "Ethernet Controller";
                default: return "Network Controller";
            }
        case 0x03: // Display Controller
            switch (subclass) {
                case 0x00: return "VGA Compatible Controller";
                default: return "Display Controller";
            }
        case 0x04: return "Multimedia Controller";
        case 0x06: // Bridge
            switch (subclass) {
                case 0x00: return "Host Bridge";
                case 0x01: return "ISA Bridge";
                case 0x04: return "PCI-to-PCI Bridge";
                default: return "Bridge Device";
            }
        case 0x0C: // Serial Bus Controller
            switch (subclass) {
                case 0x03: return "USB Controller";
                case 0x05: return "SMBus";
                default: return "Serial Bus Controller";
            }
        default: return "Unknown PCI Device";
    }
}

static void print_hex_word(uint16_t value) {
    char buffer[7];
    buffer[0] = '0';
    buffer[1] = 'x';
    int idx = 2;
    for (int i = 3; i >= 0; i--) {
        uint8_t nibble = (value >> (i * 4)) & 0xF;
        if (nibble < 10) buffer[idx++] = '0' + nibble;
        else buffer[idx++] = 'A' + (nibble - 10);
    }
    buffer[idx] = '\0';
    terminal_print(buffer);
}

void pci_enumerate(void) {
    terminal_print("\n[PCI] Scanning PCI Bus...\n");
    
    // Brute force scan all buses, slots, and functions
    for (uint16_t bus = 0; bus < 256; bus++) {
        for (uint16_t slot = 0; slot < 32; slot++) {
            for (uint16_t func = 0; func < 8; func++) {
                
                uint16_t vendor = pci_read_word(bus, slot, func, 0x00);
                
                // If vendor is 0xFFFF, there is no device here
                if (vendor == 0xFFFF) continue;
                
                uint16_t device = pci_read_word(bus, slot, func, 0x02);
                
                // Class Code is located at offset 0x0A (upper byte of the word at 0x0A)
                // Subclass is located at offset 0x0A (lower byte of the word at 0x0A)
                uint16_t class_word = pci_read_word(bus, slot, func, 0x0A);
                uint8_t class_code = (class_word >> 8) & 0xFF;
                uint8_t subclass = class_word & 0xFF;

                terminal_print("  -> ");
                terminal_print(pci_get_class_name(class_code, subclass));
                terminal_print(" [Vendor: ");
                print_hex_word(vendor);
                terminal_print(", Device: ");
                print_hex_word(device);
                terminal_print("]\n");
            }
        }
    }
    terminal_print("[PCI] Scan complete.\n\n");
}
