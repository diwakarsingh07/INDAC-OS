#include "vfs.h"
#include "heap.h"
#include "string.h"
#include "memory.h"
#include "serial.h"
#include <limine.h>

/* ========================================================================== */
/* Static Definitions & Storage Fallback                                      */
/* ========================================================================== */

#define VFS_STATIC_POOL_SIZE 128

static vfs_node_t vfs_static_nodes[VFS_STATIC_POOL_SIZE];
static uint32_t vfs_static_node_count = 0;
static uint64_t vfs_next_inode = 1;

// Root of the Virtual File System
static vfs_node_t *vfs_root = NULL;

/* ========================================================================== */
/* Internal String Helpers (pure integer, no libc dependencies)               */
/* ========================================================================== */

static void vfs_strncpy(char *dest, const char *src, size_t n) {
    size_t i = 0;
    while (i + 1 < n && src[i] != '\0') {
        dest[i] = src[i];
        i++;
    }
    dest[i] = '\0';
}

static int vfs_streq(const char *s1, const char *s2) {
    return strcmp(s1, s2) == 0;
}

static const char* vfs_basename(const char *path) {
    if (!path) return "";
    const char *last = path;
    for (const char *p = path; *p != '\0'; p++) {
        if (*p == '/' || *p == '\\' || *p == ':') {
            last = p + 1;
        }
    }
    return last;
}

static int vfs_ends_with(const char *str, const char *suffix) {
    if (!str || !suffix) return 0;
    size_t str_len = strlen(str);
    size_t suf_len = strlen(suffix);
    if (str_len < suf_len) return 0;
    for (size_t i = 0; i < suf_len; i++) {
        if (str[str_len - suf_len + i] != suffix[i]) {
            return 0;
        }
    }
    return 1;
}

static int vfs_contains(const char *str, const char *sub) {
    if (!str || !sub) return 0;
    size_t str_len = strlen(str);
    size_t sub_len = strlen(sub);
    if (sub_len > str_len) return 0;
    for (size_t i = 0; i <= str_len - sub_len; i++) {
        int match = 1;
        for (size_t j = 0; j < sub_len; j++) {
            if (str[i + j] != sub[j]) {
                match = 0;
                break;
            }
        }
        if (match) return 1;
    }
    return 0;
}

/* ========================================================================== */
/* Default Callbacks (Read, Readdir, Finddir)                                 */
/* ========================================================================== */

static uint64_t default_vfs_read(vfs_node_t *node, uint64_t offset, uint64_t size, void *buffer) {
    if (!node || !buffer || !node->data || offset >= node->size) {
        return 0;
    }
    uint64_t bytes_to_read = size;
    if (offset + bytes_to_read > node->size) {
        bytes_to_read = node->size - offset;
    }
    memcpy(buffer, (const uint8_t*)node->data + offset, bytes_to_read);
    return bytes_to_read;
}

static uint64_t default_vfs_write(vfs_node_t *node, uint64_t offset, uint64_t size, const void *buffer) {
    (void)node;
    (void)offset;
    (void)size;
    (void)buffer;
    // Read-only filesystem by default
    return 0;
}

static vfs_node_t* default_vfs_readdir(vfs_node_t *node, uint32_t index) {
    if (!node || !(node->type & VFS_TYPE_DIRECTORY)) {
        return NULL;
    }
    vfs_node_t *curr = node->child;
    uint32_t i = 0;
    while (curr != NULL) {
        if (i == index) {
            return curr;
        }
        curr = curr->next;
        i++;
    }
    return NULL;
}

static vfs_node_t* default_vfs_finddir(vfs_node_t *node, const char *name) {
    if (!node || !name || !(node->type & VFS_TYPE_DIRECTORY)) {
        return NULL;
    }

    if (vfs_streq(name, ".")) {
        return node;
    }
    if (vfs_streq(name, "..")) {
        return node->parent ? node->parent : node;
    }

    vfs_node_t *curr = node->child;
    while (curr != NULL) {
        if (vfs_streq(curr->name, name)) {
            return curr;
        }
        curr = curr->next;
    }
    return NULL;
}

/* ========================================================================== */
/* Node Allocation and Hierarchy Helpers                                      */
/* ========================================================================== */

static vfs_node_t* vfs_alloc_node(const char *name, uint32_t type) {
    vfs_node_t *node = (vfs_node_t*)kmalloc(sizeof(vfs_node_t));
    if (!node) {
        if (vfs_static_node_count < VFS_STATIC_POOL_SIZE) {
            node = &vfs_static_nodes[vfs_static_node_count++];
        } else {
            qemu_log("[VFS] Error: out of nodes in static pool!\n");
            return NULL;
        }
    }

    memset(node, 0, sizeof(vfs_node_t));
    vfs_strncpy(node->name, name ? name : "", VFS_NAME_MAX);
    node->type = type;
    node->inode = vfs_next_inode++;
    node->permissions = (type == VFS_TYPE_DIRECTORY) ? 0755 : 0644;
    node->read = default_vfs_read;
    node->write = default_vfs_write;
    node->readdir = default_vfs_readdir;
    node->finddir = default_vfs_finddir;

    return node;
}

static void vfs_attach_child(vfs_node_t *parent, vfs_node_t *child) {
    if (!parent || !child) return;

    child->parent = parent;
    child->next = NULL;

    if (parent->child == NULL) {
        parent->child = child;
    } else {
        vfs_node_t *curr = parent->child;
        while (curr->next != NULL) {
            curr = curr->next;
        }
        curr->next = child;
    }
}

/* ========================================================================== */
/* Node Creation Functions                                                    */
/* ========================================================================== */

vfs_node_t* vfs_get_root(void) {
    return vfs_root;
}

vfs_node_t* vfs_mkdir(vfs_node_t *parent, const char *name) {
    if (!parent || !name) return NULL;

    // Check if child directory already exists
    vfs_node_t *existing = vfs_finddir(parent, name);
    if (existing) {
        return existing;
    }

    vfs_node_t *dir = vfs_alloc_node(name, VFS_TYPE_DIRECTORY);
    if (!dir) return NULL;

    dir->flags = 0;
    vfs_attach_child(parent, dir);
    return dir;
}

vfs_node_t* vfs_create_file(vfs_node_t *parent, const char *name, void *data, uint64_t size, uint32_t flags) {
    if (!parent || !name) return NULL;

    // Remove existing file if same name exists
    vfs_node_t *existing = vfs_finddir(parent, name);
    if (existing) {
        existing->data = data;
        existing->size = size;
        existing->flags = flags;
        return existing;
    }

    vfs_node_t *file = vfs_alloc_node(name, VFS_TYPE_FILE);
    if (!file) return NULL;

    file->data = data;
    file->size = size;
    file->flags = flags;

    vfs_attach_child(parent, file);
    return file;
}

vfs_node_t* vfs_create_synthetic_file(vfs_node_t *parent, const char *name, const char *content) {
    if (!parent || !name || !content) return NULL;
    uint64_t len = (uint64_t)strlen(content);
    return vfs_create_file(parent, name, (void*)content, len, VFS_FLAG_SYNTHETIC | VFS_FLAG_READONLY);
}

vfs_node_t* vfs_create_device(vfs_node_t *parent, const char *name, vfs_read_fn read_cb, vfs_write_fn write_cb, void *device_ptr) {
    if (!parent || !name) return NULL;

    vfs_node_t *dev = vfs_alloc_node(name, VFS_TYPE_DEVICE);
    if (!dev) return NULL;

    dev->read = read_cb ? read_cb : default_vfs_read;
    dev->write = write_cb ? write_cb : default_vfs_write;
    dev->device_ptr = device_ptr;
    dev->flags = VFS_FLAG_READONLY;

    vfs_attach_child(parent, dev);
    return dev;
}

/* ========================================================================== */
/* Device Node Handlers (/dev/null, /dev/zero, /dev/random, /dev/serial)      */
/* ========================================================================== */

static uint64_t dev_null_read(vfs_node_t *node, uint64_t offset, uint64_t size, void *buffer) {
    (void)node; (void)offset; (void)size; (void)buffer;
    return 0; // EOF
}

static uint64_t dev_null_write(vfs_node_t *node, uint64_t offset, uint64_t size, const void *buffer) {
    (void)node; (void)offset; (void)buffer;
    return size; // Discard data
}

static uint64_t dev_zero_read(vfs_node_t *node, uint64_t offset, uint64_t size, void *buffer) {
    (void)node; (void)offset;
    if (buffer && size > 0) {
        memset(buffer, 0, (size_t)size);
        return size;
    }
    return 0;
}

static uint64_t dev_random_read(vfs_node_t *node, uint64_t offset, uint64_t size, void *buffer) {
    (void)node; (void)offset;
    if (!buffer || size == 0) return 0;
    static uint32_t seed = 0x1337BEEF;
    uint8_t *b = (uint8_t*)buffer;
    for (uint64_t i = 0; i < size; i++) {
        // Pure-integer LCG pseudo-random number generator
        seed = seed * 1664525u + 1013904223u;
        b[i] = (uint8_t)(seed >> 16);
    }
    return size;
}

static uint64_t dev_serial_write(vfs_node_t *node, uint64_t offset, uint64_t size, const void *buffer) {
    (void)node; (void)offset;
    if (!buffer || size == 0) return 0;
    // Log directly to serial port
    const char *text = (const char*)buffer;
    for (uint64_t i = 0; i < size; i++) {
        char ch[2] = { text[i], '\0' };
        qemu_log(ch);
    }
    return size;
}

/* ========================================================================== */
/* Public Core VFS Functions                                                  */
/* ========================================================================== */

vfs_node_t* vfs_open(const char *path) {
    if (!path || !vfs_root) return NULL;

    // Empty or root path
    if (path[0] == '\0' || (path[0] == '/' && path[1] == '\0')) {
        return vfs_root;
    }

    vfs_node_t *curr = vfs_root;
    const char *p = path;

    // Skip leading slash
    if (*p == '/') p++;

    char token[VFS_NAME_MAX];

    while (*p != '\0') {
        // Skip redundant slashes
        while (*p == '/') p++;
        if (*p == '\0') break;

        // Extract token
        size_t token_len = 0;
        while (*p != '\0' && *p != '/' && token_len + 1 < VFS_NAME_MAX) {
            token[token_len++] = *p++;
        }
        token[token_len] = '\0';

        // Find token in current directory
        vfs_node_t *next = vfs_finddir(curr, token);
        if (!next) {
            return NULL; // Path component not found
        }

        curr = next;
    }

    return curr;
}

uint64_t vfs_read(vfs_node_t *node, uint64_t offset, uint64_t size, void *buffer) {
    if (!node || !buffer || size == 0) return 0;
    if (node->read) {
        return node->read(node, offset, size, buffer);
    }
    return default_vfs_read(node, offset, size, buffer);
}

uint64_t vfs_write(vfs_node_t *node, uint64_t offset, uint64_t size, const void *buffer) {
    if (!node || !buffer || size == 0) return 0;
    if (node->write) {
        return node->write(node, offset, size, buffer);
    }
    return default_vfs_write(node, offset, size, buffer);
}

vfs_node_t* vfs_readdir(vfs_node_t *node, uint32_t index) {
    if (!node || !(node->type & VFS_TYPE_DIRECTORY)) return NULL;
    if (node->readdir) {
        return node->readdir(node, index);
    }
    return default_vfs_readdir(node, index);
}

vfs_node_t* vfs_finddir(vfs_node_t *node, const char *name) {
    if (!node || !name || !(node->type & VFS_TYPE_DIRECTORY)) return NULL;
    if (node->finddir) {
        return node->finddir(node, name);
    }
    return default_vfs_finddir(node, name);
}

/* ========================================================================== */
/* Synthetic Documents Content                                                */
/* ========================================================================== */

static const char synthetic_readme[] =
    "============================================================\n"
    "                 INDAC OS (CustomOS) v1.0                   \n"
    "            'Desh Ka Apna Operating System'                 \n"
    "============================================================\n\n"
    "Welcome to IndacOS! An independent, homegrown 64-bit monolithic\n"
    "operating system engineered from bare-metal scratch in C and\n"
    "x86_64 assembly.\n\n"
    "Features Built & Supported:\n"
    " - Pure 64-bit Long Mode with 4-level paging (PML4)\n"
    " - High Half Direct Mapping (HHDM) physical memory access\n"
    " - Advanced Programmable Interrupt Controller (APIC & IO-APIC)\n"
    " - Virtual File System (VFS) with hierarchical mount points\n"
    " - Ramdisk & Limine module image mounter\n"
    " - Hardware-accelerated VirtIO-GPU driver with double-buffering\n"
    " - Robust PS/2 8042 keyboard and smooth mouse driver\n"
    " - Dynamic Desktop Window Manager with transparent glassmorphism\n\n"
    "System Root Hierarchy:\n"
    " /c/system/  : Kernel binaries, configurations, and core tables\n"
    " /d/media/   : Wallpapers, user avatars, icons, and UI assets\n"
    " /d/docs/    : System architecture manuals and release notes\n"
    " /d/games/   : Gaming binaries and entertainment software\n"
    " /dev/       : Hardware device nodes (serial, zero, random)\n\n"
    "Engineered with pride by Diwakar, Gaya, Bihar, India.\n";

static const char synthetic_manual[] =
    "============================================================\n"
    "                 INDAC OS OPERATING MANUAL                  \n"
    "============================================================\n\n"
    "Command Line Shell Utilities:\n\n"
    "  help       - Print this utility reference\n"
    "  clear      - Clear the terminal console buffer\n"
    "  about      - Display kernel creator and origin story\n"
    "  goal       - Architectural vision and system roadmap\n"
    "  credits    - Open-source ecosystem acknowledgments\n"
    "  sysinfo    - Hardware diagnostics and CPU long mode flags\n"
    "  memtest    - PMM, VMM, and heap dynamic allocation test\n"
    "  ls [path]  - List directory entries and file sizes\n"
    "  cat <file> - Read and display contents of text document\n\n"
    "Window Management:\n"
    " - Click window titlebars to focus and drag windows smoothly\n"
    " - Launch Quantum Terminal or Calculator directly from dock\n"
    " - Press Enter on the lockscreen to unlock desktop\n";

static const char synthetic_release_notes[] =
    "============================================================\n"
    "              INDAC OS RELEASE NOTES - VERSION 1.0          \n"
    "============================================================\n\n"
    "[Phase 1: Multimedia & File System Milestone]\n"
    " * Lightweight, high-performance Virtual File System (VFS)\n"
    " * Standardized vfs_node_t with file, directory & device types\n"
    " * Limine Module Ramdisk mounter integration\n"
    " * Clean Windows/Unix hybrid hierarchy (/c/ and /d/ drives)\n"
    " * Pure-integer mathematics with zero floating point overhead\n"
    " * Seamless integration with Quantum Terminal (`ls`, `cat`)\n\n"
    "[Previous Milestones]\n"
    " * Milestone 5: VirtIO-GPU hardware acceleration & backbuffer\n"
    " * Milestone 4: Modern APIC Timer, IO-APIC routing & PCI enum\n"
    " * Milestone 3: 4-Level Paging (PML4) & Kernel Heap (kmalloc)\n"
    " * Milestone 2: GDT, TSS, IDT hardware exception dispatch\n"
    " * Milestone 1: Limine bootloader protocol v6 transition\n";

static const char synthetic_about[] =
    "============================================================\n"
    "                      ABOUT INDAC OS                        \n"
    "============================================================\n\n"
    "INDAC OS is a sovereign, homegrown 64-bit operating system\n"
    "kernel built entirely from the ground up.\n\n"
    "Created by a 17-year-old systems programmer operating out of\n"
    "Gaya, Bihar, India. INDAC OS proves that next-generation\n"
    "systems software can be built from scratch, challenging the\n"
    "monopoly of mainstream legacy operating systems.\n\n"
    "Jai Hind! Vande Mataram!\n";

static const char synthetic_architecture[] =
    "============================================================\n"
    "                 KERNEL ARCHITECTURE OVERVIEW               \n"
    "============================================================\n\n"
    "Processor Mode  : x86_64 Long Mode (Ring 0 Kernel, Ring 3 User)\n"
    "Paging Scheme   : 4-Level Paging (PML4 -> PDPT -> PD -> PT)\n"
    "Memory Layout   : Higher Half Direct Mapping (HHDM)\n"
    "Kernel Heap     : 0xFFFF900000000000 (Dynamic kmalloc/kfree)\n"
    "Interrupt Logic : Local APIC + I/O APIC (Legacy 8259 PIC disabled)\n"
    "Graphics Engine : VirtIO-GPU Paravirtualized Framebuffer\n"
    "Filesystem      : VFS abstraction with Ramdisk & FAT32 drivers\n";

static const char synthetic_sysinfo[] =
    "[System Profile]\n"
    "OS Name         : IndacOS\n"
    "Kernel Type     : 64-Bit Monolithic\n"
    "Architecture    : x86_64 AMD64\n"
    "Boot Protocol   : Limine Bootloader Specification v6\n"
    "Interrupt Gate  : Modern Local APIC / I/O APIC Matrix\n"
    "Timer Vector    : Vector 32 (APIC Timer)\n"
    "Keyboard Vector : Vector 33 (I/O APIC Redirection IRQ 1)\n"
    "Mouse Vector    : Vector 44 (I/O APIC Redirection IRQ 12)\n"
    "Compositor      : 60 FPS Double-Buffered Glassmorphism Engine\n";

static const char synthetic_limine_cfg[] =
    "timeout: 3\n"
    "/Limine Template\n"
    "    protocol: limine\n"
    "    path: boot():/boot/kernel\n"
    "    module_path: boot():/wall.bmp\n"
    "    module_path: boot():/avatar.bmp\n"
    "    module_path: boot():/logo1.bmp\n"
    "    module_path: boot():/logo2.bmp\n"
    "    module_path: boot():/test_app.elf\n";

static const char synthetic_doom_info[] =
    "============================================================\n"
    "               DOOM ON INDAC OS - COMING SOON               \n"
    "============================================================\n\n"
    "Target Engine: doomgeneric (Pure ANSI C Doom engine port)\n"
    "Display Path : Direct VirtIO-GPU Backbuffer render\n"
    "Input Path   : PS/2 Keyboard Matrix\n"
    "Binary Node  : /d/games/doom.bin\n"
    "Status       : Ready for Phase 2 binary porting!\n";

static const char doom_placeholder_binary[] =
    "INDAC_OS_DOOM_GENERIC_EXECUTABLE_HEADER_MAGIC_0x5F444F4F4D\n"
    "[DOOM ENGINE PLACEHOLDER - Awaiting shareware DOOM1.WAD]\n";

/* ========================================================================== */
/* VFS Initialization & Limine Module Registration                            */
/* ========================================================================== */

void vfs_init(struct limine_module_response *modules) {
    qemu_log("[VFS] Initializing IndacOS Virtual File System...\n");

    // 1. Create root node '/'
    vfs_root = vfs_alloc_node("", VFS_TYPE_DIRECTORY);
    if (!vfs_root) {
        qemu_log("[VFS] CRITICAL: Failed to allocate root node!\n");
        return;
    }
    vfs_root->name[0] = '/';
    vfs_root->name[1] = '\0';

    // 2. Build Directory Hierarchy: /c/, /d/, /dev/, /limine/
    vfs_node_t *dir_c = vfs_mkdir(vfs_root, "c");
    vfs_node_t *dir_d = vfs_mkdir(vfs_root, "d");
    vfs_node_t *dir_dev = vfs_mkdir(vfs_root, "dev");
    vfs_node_t *dir_limine = vfs_mkdir(vfs_root, "limine");

    // Subdirectories
    vfs_node_t *dir_c_system = vfs_mkdir(dir_c, "system");
    vfs_node_t *dir_d_media  = vfs_mkdir(dir_d, "media");
    vfs_node_t *dir_d_docs   = vfs_mkdir(dir_d, "docs");
    vfs_node_t *dir_d_games  = vfs_mkdir(dir_d, "games");

    // 3. Register Standard Device Nodes in /dev/
    vfs_create_device(dir_dev, "null", dev_null_read, dev_null_write, NULL);
    vfs_create_device(dir_dev, "zero", dev_zero_read, dev_null_write, NULL);
    vfs_create_device(dir_dev, "random", dev_random_read, dev_null_write, NULL);
    vfs_create_device(dir_dev, "serial", dev_null_read, dev_serial_write, NULL);

    // 4. Install Synthetic Documents in /d/docs/
    vfs_create_synthetic_file(dir_d_docs, "readme.txt", synthetic_readme);
    vfs_create_synthetic_file(dir_d_docs, "manual.txt", synthetic_manual);
    vfs_create_synthetic_file(dir_d_docs, "release_notes.txt", synthetic_release_notes);
    vfs_create_synthetic_file(dir_d_docs, "about.txt", synthetic_about);
    vfs_create_synthetic_file(dir_d_docs, "architecture.txt", synthetic_architecture);

    // Also place quick readme at root and /d/
    vfs_create_synthetic_file(vfs_root, "readme.txt", synthetic_readme);
    vfs_create_synthetic_file(dir_d, "readme.txt", synthetic_readme);

    // 5. Install System Files in /c/system/
    vfs_create_synthetic_file(dir_c_system, "sysinfo.txt", synthetic_sysinfo);
    vfs_create_synthetic_file(dir_c_system, "limine.cfg", synthetic_limine_cfg);

    // 6. Install Games in /d/games/
    vfs_create_synthetic_file(dir_d_games, "doom_info.txt", synthetic_doom_info);
    vfs_create_file(dir_d_games, "doom.bin", (void*)doom_placeholder_binary, sizeof(doom_placeholder_binary) - 1, VFS_FLAG_SYNTHETIC | VFS_PERM_EXEC);

    // 7. Mount Limine Ramdisk Modules
    if (modules != NULL && modules->modules != NULL) {
        qemu_log("[VFS] Processing Limine bootloader modules...\n");

        for (uint64_t i = 0; i < modules->module_count; i++) {
            struct limine_file *f = modules->modules[i];
            if (!f || !f->path || !f->address) continue;

            const char *base = vfs_basename(f->path);
            qemu_log("[VFS] Found module: ");
            qemu_log(base);
            qemu_log("\n");

            // Register into /limine/
            vfs_create_file(dir_limine, base, f->address, f->size, VFS_FLAG_MODULE | VFS_FLAG_READONLY);

            // Categorize into hierarchy:
            // Media (wallpapers, avatars, logos)
            if (vfs_contains(base, "wall") || vfs_contains(base, "wallpaper")) {
                vfs_create_file(dir_d_media, "wallpaper.bmp", f->address, f->size, VFS_FLAG_MODULE | VFS_FLAG_READONLY);
                vfs_create_file(dir_d_media, "wall.bmp", f->address, f->size, VFS_FLAG_MODULE | VFS_FLAG_READONLY);
                vfs_create_file(vfs_root, "wall.bmp", f->address, f->size, VFS_FLAG_MODULE | VFS_FLAG_READONLY);
            } else if (vfs_contains(base, "avatar")) {
                vfs_create_file(dir_d_media, "avatar.bmp", f->address, f->size, VFS_FLAG_MODULE | VFS_FLAG_READONLY);
                vfs_create_file(vfs_root, "avatar.bmp", f->address, f->size, VFS_FLAG_MODULE | VFS_FLAG_READONLY);
            } else if (vfs_contains(base, "logo1")) {
                vfs_create_file(dir_d_media, "logo1.bmp", f->address, f->size, VFS_FLAG_MODULE | VFS_FLAG_READONLY);
                vfs_create_file(vfs_root, "logo1.bmp", f->address, f->size, VFS_FLAG_MODULE | VFS_FLAG_READONLY);
            } else if (vfs_contains(base, "logo2")) {
                vfs_create_file(dir_d_media, "logo2.bmp", f->address, f->size, VFS_FLAG_MODULE | VFS_FLAG_READONLY);
                vfs_create_file(vfs_root, "logo2.bmp", f->address, f->size, VFS_FLAG_MODULE | VFS_FLAG_READONLY);
            } else if (vfs_contains(base, "test_app") || vfs_ends_with(base, ".elf")) {
                vfs_create_file(dir_c_system, base, f->address, f->size, VFS_FLAG_MODULE | VFS_PERM_EXEC);
                vfs_create_file(dir_d_games, base, f->address, f->size, VFS_FLAG_MODULE | VFS_PERM_EXEC);
                vfs_create_file(vfs_root, base, f->address, f->size, VFS_FLAG_MODULE | VFS_PERM_EXEC);
            } else if (vfs_contains(base, "limine")) {
                vfs_create_file(dir_c_system, "limine.cfg", f->address, f->size, VFS_FLAG_MODULE | VFS_FLAG_READONLY);
                vfs_create_file(vfs_root, "limine.cfg", f->address, f->size, VFS_FLAG_MODULE | VFS_FLAG_READONLY);
            } else {
                // Generic file: place in /d/media/ if image, else /c/system/
                if (vfs_ends_with(base, ".bmp") || vfs_ends_with(base, ".png")) {
                    vfs_create_file(dir_d_media, base, f->address, f->size, VFS_FLAG_MODULE | VFS_FLAG_READONLY);
                } else {
                    vfs_create_file(dir_c_system, base, f->address, f->size, VFS_FLAG_MODULE | VFS_FLAG_READONLY);
                }
            }
        }
    } else {
        qemu_log("[VFS] Note: No Limine modules response provided.\n");
    }

    qemu_log("[VFS] File System hierarchy initialized successfully!\n");
}

/* ========================================================================== */
/* Debug / Directory Dump                                                     */
/* ========================================================================== */

void vfs_dump_tree(vfs_node_t *node, int depth) {
    if (!node) return;

    for (int i = 0; i < depth; i++) {
        qemu_log("  ");
    }

    if (node->type & VFS_TYPE_DIRECTORY) {
        qemu_log("[DIR] ");
    } else if (node->type & VFS_TYPE_DEVICE) {
        qemu_log("[DEV] ");
    } else {
        qemu_log("[FIL] ");
    }

    qemu_log(node->name);
    qemu_log("\n");

    if (node->type & VFS_TYPE_DIRECTORY) {
        vfs_node_t *child = node->child;
        while (child) {
            vfs_dump_tree(child, depth + 1);
            child = child->next;
        }
    }
}
