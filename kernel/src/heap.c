#include "heap.h"
#include "pmm.h"
#include "vmm.h"
#include "terminal.h"

// A simple First-Fit linked-list block allocator.

typedef struct heap_block {
    size_t size;           // Size of the usable data block (not including this header)
    int is_free;           // 1 if free, 0 if used
    struct heap_block* next; // Next block in the list
} heap_block_t;

static heap_block_t* heap_head = NULL;
static uint64_t heap_current_top = 0; // Virtual address where we can expand
static uint64_t heap_max_address = 0; // Maximum virtual address mapped for the heap

// We need to be able to map new pages if the heap runs out of room.
void heap_init(void* start_addr, size_t initial_size) {
    if (initial_size == 0) return;

    // Align the starting address to a page boundary
    uint64_t start_aligned = ((uint64_t)start_addr + PAGE_SIZE - 1) & ~(PAGE_SIZE - 1);
    
    // We allocate initial physical pages and map them to our start_addr
    uint64_t pages_needed = (initial_size + PAGE_SIZE - 1) / PAGE_SIZE;
    uint64_t* pml4 = vmm_get_current_pml4();
    // Request pages from PMM
    for (uint64_t i = 0; i < pages_needed; i++) {
        void* phys_ptr = pmm_alloc_page();
        if (!phys_ptr) {
            terminal_print("[HEAP PANIC] Out of physical memory during heap init!\n");
            return;
        }
        uint64_t phys = (uint64_t)phys_ptr;
        vmm_map_page(pml4, start_aligned + (i * PAGE_SIZE), phys, PAGE_FLAG_PRESENT | PAGE_FLAG_WRITE);
    }
    
    heap_head = (heap_block_t*)start_aligned;
    heap_head->size = (pages_needed * PAGE_SIZE) - sizeof(heap_block_t);
    heap_head->is_free = 1;
    heap_head->next = NULL;
    
    heap_current_top = start_aligned + (pages_needed * PAGE_SIZE);
    heap_max_address = heap_current_top;
}

// Expands the heap by allocating more physical pages and mapping them
static int heap_expand(size_t size_needed) {
    uint64_t pages_needed = (size_needed + sizeof(heap_block_t) + PAGE_SIZE - 1) / PAGE_SIZE;
    uint64_t* pml4 = vmm_get_current_pml4();
    
    for (uint64_t i = 0; i < pages_needed; i++) {
        void* phys_ptr = pmm_alloc_page();
        if (!phys_ptr) return 0; // Out of memory
        
        uint64_t phys = (uint64_t)phys_ptr;
        vmm_map_page(pml4, heap_current_top + (i * PAGE_SIZE), phys, PAGE_FLAG_PRESENT | PAGE_FLAG_WRITE);
    }
    
    // Create a new free block at the end of the heap
    heap_block_t* new_block = (heap_block_t*)heap_current_top;
    new_block->size = (pages_needed * PAGE_SIZE) - sizeof(heap_block_t);
    new_block->is_free = 1;
    new_block->next = NULL;
    
    // Append it to the linked list
    heap_block_t* current = heap_head;
    while (current->next != NULL) {
        current = current->next;
    }
    current->next = new_block;
    
    heap_current_top += (pages_needed * PAGE_SIZE);
    return 1;
}

void* kmalloc(size_t size) {
    if (size == 0) return NULL;

    // Align size to 8 bytes for performance and struct padding
    size = (size + 7) & ~7;
    
    heap_block_t* current = heap_head;
    
    while (current != NULL) {
        if (current->is_free && current->size >= size) {
            // Can we split this block?
            if (current->size >= size + sizeof(heap_block_t) + 8) {
                // Split
                heap_block_t* new_block = (heap_block_t*)((uint8_t*)current + sizeof(heap_block_t) + size);
                new_block->size = current->size - size - sizeof(heap_block_t);
                new_block->is_free = 1;
                new_block->next = current->next;
                
                current->size = size;
                current->next = new_block;
            }
            
            current->is_free = 0;
            return (void*)((uint8_t*)current + sizeof(heap_block_t));
        }
        
        if (current->next == NULL) {
            break; // Reached the end of the list
        }
        current = current->next;
    }
    
    // We couldn't find a free block large enough. We need to expand the heap.
    if (heap_expand(size)) {
        // Try again (recursively, it will find the new block)
        return kmalloc(size);
    }
    
    return NULL; // Out of Memory
}

void kfree(void* ptr) {
    if (ptr == NULL) return;
    
    heap_block_t* block = (heap_block_t*)((uint8_t*)ptr - sizeof(heap_block_t));
    block->is_free = 1;
    
    // Merge contiguous free blocks to prevent fragmentation
    heap_block_t* current = heap_head;
    while (current != NULL && current->next != NULL) {
        if (current->is_free && current->next->is_free) {
            current->size += sizeof(heap_block_t) + current->next->size;
            current->next = current->next->next;
            // Don't advance 'current', check if we can merge with the NEW next
        } else {
            current = current->next;
        }
    }
}

void* krealloc(void* ptr, size_t new_size) {
    if (!ptr) {
        return kmalloc(new_size);
    }
    if (new_size == 0) {
        kfree(ptr);
        return NULL;
    }
    
    // Align new_size to 8 bytes
    size_t aligned_size = (new_size + 7) & ~7;
    
    heap_block_t* block = (heap_block_t*)((uint8_t*)ptr - sizeof(heap_block_t));
    if (block->size >= aligned_size) {
        // Can we split?
        if (block->size >= aligned_size + sizeof(heap_block_t) + 8) {
            heap_block_t* new_block = (heap_block_t*)((uint8_t*)block + sizeof(heap_block_t) + aligned_size);
            new_block->size = block->size - aligned_size - sizeof(heap_block_t);
            new_block->is_free = 1;
            new_block->next = block->next;
            
            block->size = aligned_size;
            block->next = new_block;
        }
        return ptr;
    }
    
    // Allocate new block
    void* new_ptr = kmalloc(new_size);
    if (!new_ptr) return NULL;
    
    size_t copy_bytes = block->size < new_size ? block->size : new_size;
    uint8_t* dst = (uint8_t*)new_ptr;
    const uint8_t* src = (const uint8_t*)ptr;
    for (size_t i = 0; i < copy_bytes; i++) {
        dst[i] = src[i];
    }
    
    kfree(ptr);
    return new_ptr;
}

void* kcalloc(size_t num, size_t size) {
    size_t total = num * size;
    void* ptr = kmalloc(total);
    if (ptr) {
        uint8_t* p = (uint8_t*)ptr;
        for (size_t i = 0; i < total; i++) {
            p[i] = 0;
        }
    }
    return ptr;
}

void* malloc(size_t size) {
    return kmalloc(size);
}

void free(void* ptr) {
    kfree(ptr);
}

void* realloc(void* ptr, size_t size) {
    return krealloc(ptr, size);
}

void* calloc(size_t num, size_t size) {
    return kcalloc(num, size);
}

