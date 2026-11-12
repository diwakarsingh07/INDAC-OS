#ifndef ELF_H
#define ELF_H

#include <stdint.h>
#include <stdbool.h>

#define ELF_MAGIC 0x464C457F // 0x7F 'E' 'L' 'F'

typedef struct {
    uint32_t magic;
    uint8_t  bitness;      // 1 = 32-bit, 2 = 64-bit
    uint8_t  endianness;   // 1 = Little, 2 = Big
    uint8_t  version;
    uint8_t  os_abi;
    uint8_t  abi_version;
    uint8_t  padding[7];
    uint16_t type;         // 1 = Relocatable, 2 = Executable
    uint16_t machine;      // 0x3E for x86_64
    uint32_t e_version;
    uint64_t entry;        // Entry point virtual address
    uint64_t phoff;        // Program header table file offset
    uint64_t shoff;        // Section header table file offset
    uint32_t flags;
    uint16_t ehsize;       // ELF header size
    uint16_t phentsize;    // Program header entry size
    uint16_t phnum;        // Number of program headers
    uint16_t shentsize;    // Section header entry size
    uint16_t shnum;        // Number of section headers
    uint16_t shstrndx;     // Section header string table index
} __attribute__((packed)) elf64_header_t;

typedef struct {
    uint32_t type;         // 1 = Loadable segment
    uint32_t flags;        // 1 = X, 2 = W, 4 = R
    uint64_t offset;       // Offset in the file
    uint64_t vaddr;        // Virtual address in memory
    uint64_t paddr;        // Physical address (unused)
    uint64_t filesz;       // Size of segment in file
    uint64_t memsz;        // Size of segment in memory (may be larger than filesz, BSS is zeroed)
    uint64_t align;
} __attribute__((packed)) elf64_phdr_t;

// Returns the entry point if successful, or 0 on failure.
uint64_t elf_load(void* file_data, uint64_t* out_stack_pointer);

#endif
