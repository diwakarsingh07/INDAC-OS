#pragma once

#include <stdint.h>
#include <stddef.h>
#include <stdbool.h>

// Maximum lengths for names and paths
#define VFS_NAME_MAX 64
#define VFS_PATH_MAX 256

// Node Types
#define VFS_TYPE_FILE       0x01
#define VFS_TYPE_DIRECTORY  0x02
#define VFS_TYPE_DEVICE     0x03
#define VFS_TYPE_MOUNTPOINT 0x04

// Flags
#define VFS_FLAG_READONLY   0x01
#define VFS_FLAG_SYNTHETIC  0x02
#define VFS_FLAG_MODULE     0x04

// Permissions (Unix-style octal equivalents)
#define VFS_PERM_EXEC       0x01
#define VFS_PERM_WRITE      0x02
#define VFS_PERM_READ       0x04
#define VFS_PERM_DEFAULT    (VFS_PERM_READ | VFS_PERM_WRITE)

// Forward declaration of VFS node
struct vfs_node;
typedef struct vfs_node vfs_node_t;

// Function pointer callbacks
typedef uint64_t (*vfs_read_fn)(vfs_node_t *node, uint64_t offset, uint64_t size, void *buffer);
typedef uint64_t (*vfs_write_fn)(vfs_node_t *node, uint64_t offset, uint64_t size, const void *buffer);
typedef vfs_node_t* (*vfs_readdir_fn)(vfs_node_t *node, uint32_t index);
typedef vfs_node_t* (*vfs_finddir_fn)(vfs_node_t *node, const char *name);

// Core VFS Node Structure
struct vfs_node {
    char name[VFS_NAME_MAX];       // Base name of file / directory
    uint32_t type;                 // VFS_TYPE_FILE, VFS_TYPE_DIRECTORY, etc.
    uint32_t flags;                // VFS_FLAG_*
    uint32_t permissions;          // VFS_PERM_*
    uint64_t size;                 // Size in bytes
    uint64_t inode;                // Inode number / unique identifier

    // File operations / function callbacks
    vfs_read_fn read;              // Read callback
    vfs_write_fn write;            // Write callback
    vfs_readdir_fn readdir;        // Directory enumeration callback
    vfs_finddir_fn finddir;        // Child lookup callback

    // In-memory tree hierarchy
    vfs_node_t *parent;            // Parent directory node
    vfs_node_t *child;             // First child (if directory)
    vfs_node_t *next;              // Next sibling in directory list

    // Underlying data pointers
    void *data;                    // Direct memory buffer (RAM disk, synthetic doc, Limine module)
    void *device_ptr;              // Driver/device-specific handle
};

// Limine module response structure forward declaration
struct limine_module_response;

/* ========================================================================== */
/* Public Core VFS API Functions                                              */
/* ========================================================================== */

// Initialize VFS and mount Limine modules + synthetic filesystem hierarchy
void vfs_init(struct limine_module_response *modules);

// Root node getter
vfs_node_t* vfs_get_root(void);

// Path lookup & open
vfs_node_t* vfs_open(const char *path);

// Read from a VFS node
uint64_t vfs_read(vfs_node_t *node, uint64_t offset, uint64_t size, void *buffer);

// Write to a VFS node (if supported)
uint64_t vfs_write(vfs_node_t *node, uint64_t offset, uint64_t size, const void *buffer);

// Enumerate child node at index (0-based) in a directory
vfs_node_t* vfs_readdir(vfs_node_t *node, uint32_t index);

// Find child node by name inside a directory
vfs_node_t* vfs_finddir(vfs_node_t *node, const char *name);

// Directory creation
vfs_node_t* vfs_mkdir(vfs_node_t *parent, const char *name);

// Create file node with memory backing
vfs_node_t* vfs_create_file(vfs_node_t *parent, const char *name, void *data, uint64_t size, uint32_t flags);

// Create synthetic text document
vfs_node_t* vfs_create_synthetic_file(vfs_node_t *parent, const char *name, const char *content);

// Create device node with custom read/write callbacks
vfs_node_t* vfs_create_device(vfs_node_t *parent, const char *name, vfs_read_fn read_cb, vfs_write_fn write_cb, void *device_ptr);

// Debug: print VFS tree to serial log / terminal
void vfs_dump_tree(vfs_node_t *node, int depth);
