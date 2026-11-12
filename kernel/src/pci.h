#pragma once
#include <stdint.h>

#define PCI_CONFIG_ADDRESS 0xCF8
#define PCI_CONFIG_DATA    0xCFC

// To read from PCI configuration space
uint32_t pci_read_dword(uint16_t bus, uint16_t slot, uint16_t func, uint8_t offset);
uint16_t pci_read_word(uint16_t bus, uint16_t slot, uint16_t func, uint8_t offset);
uint8_t  pci_read_byte(uint16_t bus, uint16_t slot, uint16_t func, uint8_t offset);

// To write to PCI configuration space
void pci_write_dword(uint16_t bus, uint16_t slot, uint16_t func, uint8_t offset, uint32_t val);
void pci_write_word(uint16_t bus, uint16_t slot, uint16_t func, uint8_t offset, uint16_t val);
void pci_write_byte(uint16_t bus, uint16_t slot, uint16_t func, uint8_t offset, uint8_t val);

// To discover and print all PCI devices
void pci_enumerate(void);

// Helper to get human-readable class descriptions
const char* pci_get_class_name(uint8_t class_code, uint8_t subclass);
