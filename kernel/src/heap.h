#pragma once
#include <stdint.h>
#include <stddef.h>

// Initialize the kernel heap starting at a specific virtual address
void heap_init(void* start_addr, size_t initial_size);

// Dynamically allocate memory
void* kmalloc(size_t size);

// Free dynamically allocated memory
void kfree(void* ptr);

// Reallocate dynamically allocated memory
void* krealloc(void* ptr, size_t new_size);

// Zero-initialized dynamic allocation
void* kcalloc(size_t num, size_t size);

// Standard C dynamic memory stubs wrapping kmalloc / kfree
void* malloc(size_t size);
void free(void* ptr);
void* realloc(void* ptr, size_t size);
void* calloc(size_t num, size_t size);
