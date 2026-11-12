#include "elf.h"
#include "vmm.h"
#include "pmm.h"
#include "terminal.h"

// libc memcpy and memset provided by our kernel
extern void* memcpy(void* dest, const void* src, uint64_t n);
extern void* memset(void* s, int c, uint64_t n);

uint64_t elf_load(void* file_data, uint64_t* out_stack_pointer) {
    if (!file_data) return 0;
    
    elf64_header_t* header = (elf64_header_t*)file_data;
    
    // Validate ELF Magic
    if (header->magic != ELF_MAGIC) {
        terminal_print("[ELF] Invalid magic number.\n");
        return 0;
    }
    
    // Ensure it's 64-bit and x86_64
    if (header->bitness != 2 || header->machine != 0x3E) {
        terminal_print("[ELF] Not a 64-bit x86_64 executable.\n");
        return 0;
    }

    uint64_t* pml4 = vmm_get_current_pml4();
    
    // Parse Program Headers
    elf64_phdr_t* phdr = (elf64_phdr_t*)((uint64_t)file_data + header->phoff);
    
    for (uint16_t i = 0; i < header->phnum; i++) {
        if (phdr[i].type == 1) { // Loadable segment
            uint64_t vaddr = phdr[i].vaddr;
            uint64_t memsz = phdr[i].memsz;
            uint64_t filesz = phdr[i].filesz;
            uint64_t offset = phdr[i].offset;
            
            // Calculate how many pages this segment needs
            uint64_t start_page = vaddr & ~0xFFFULL;
            uint64_t end_page = (vaddr + memsz + 0xFFF) & ~0xFFFULL;
            uint64_t num_pages = (end_page - start_page) / 0x1000;
            
            // Allocate and map physical pages for the segment
            for (uint64_t j = 0; j < num_pages; j++) {
                uint64_t current_vaddr = start_page + (j * 0x1000);
                
                // Allocate a new physical page
                void* phys_ptr = pmm_alloc_page();
                if (!phys_ptr) {
                    terminal_print("[ELF] Out of physical memory!\n");
                    return 0;
                }
                
                uint64_t phys_addr = (uint64_t)phys_ptr;
                
                // Map it with User (4) | Write (2) | Present (1)
                // We should respect the ELF flags (R/W/X), but for now we give full access
                vmm_map_page(pml4, current_vaddr, phys_addr, 7);
                
                // Clear the newly allocated page to zero using the HHDM address
                void* virt_page = vmm_phys_to_virt(phys_addr);
                memset(virt_page, 0, 0x1000);
            }
            
            // We need a helper to safely copy data into User pages without triggering SMAP.
            // We will walk our PML4 to find the physical address for each virtual page,
            // then copy the data via the HHDM mapped address.
            
            uint64_t current_file_offset = offset;
            uint64_t remaining_filesz = filesz;
            uint64_t current_vaddr_write = vaddr;
            
            while (remaining_filesz > 0) {
                uint64_t page_offset = current_vaddr_write & 0xFFF;
                uint64_t chunk_size = 0x1000 - page_offset;
                if (chunk_size > remaining_filesz) chunk_size = remaining_filesz;
                
                // Manually walk the page table to find the physical address
                uint64_t pml4_idx = (current_vaddr_write >> 39) & 0x1FF;
                uint64_t pdpt_idx = (current_vaddr_write >> 30) & 0x1FF;
                uint64_t pd_idx   = (current_vaddr_write >> 21) & 0x1FF;
                uint64_t pt_idx   = (current_vaddr_write >> 12) & 0x1FF;
                
                uint64_t* pdpt = (uint64_t*)vmm_phys_to_virt(pml4[pml4_idx] & ~0xFFFULL);
                uint64_t* pd   = (uint64_t*)vmm_phys_to_virt(pdpt[pdpt_idx] & ~0xFFFULL);
                uint64_t* pt   = (uint64_t*)vmm_phys_to_virt(pd[pd_idx] & ~0xFFFULL);
                
                uint64_t phys_page = pt[pt_idx] & ~0xFFFULL;
                void* dest_hhdm = (void*)((uint64_t)vmm_phys_to_virt(phys_page) + page_offset);
                void* src_data = (void*)((uint64_t)file_data + current_file_offset);
                
                memcpy(dest_hhdm, src_data, chunk_size);
                
                current_file_offset += chunk_size;
                current_vaddr_write += chunk_size;
                remaining_filesz -= chunk_size;
            }
        }
    }
    
    // Allocate a User Stack at 0x80000000 (2GB mark)
    // Let's allocate 4 pages (16KB) for the stack
    uint64_t stack_top = 0x80000000;
    uint64_t stack_bottom = stack_top - (4 * 0x1000);
    
    for (int i = 0; i < 4; i++) {
        void* phys_ptr = pmm_alloc_page();
        if (!phys_ptr) return 0;
        vmm_map_page(pml4, stack_bottom + (i * 0x1000), (uint64_t)phys_ptr, 7);
    }
    
    if (out_stack_pointer) {
        *out_stack_pointer = stack_top;
    }
    
    return header->entry;
}
