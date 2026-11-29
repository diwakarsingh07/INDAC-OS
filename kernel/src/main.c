#include <stdint.h>
#include <stddef.h>
#include <stdbool.h>
#include <limine.h>
#include "idt.h"
#include "pic.h"
#include "isr.h"
#include "io.h"
#include "terminal.h"
#include "keyboard.h"
#include "ps2.h"
#include "gdt.h"
#include "shell.h"
#include "pmm.h"
#include "vmm.h"
#include "heap.h"
#include "acpi.h"
#include "apic.h"
#include "mouse.h"
#include "ioapic.h"
#include "pci.h"
#include "ahci.h"
#include "fat32.h"
#include "gui.h"
#include "bmp.h"
#include "lockscreen.h"
#include "wm.h"
#include "apps.h"
#include "virtio_gpu.h"
#include "gpu.h"
#include "vfs.h"

// Globals so the ISR can draw to the screen
volatile uint32_t *global_fb_ptr = NULL;
int global_fb_width = 0;
int global_fb_height = 0;
int global_fb_pitch = 0;
int color_toggle = 0;

// Set the base revision to 6, this is recommended as this is the latest
// base revision described by the Limine boot protocol specification.
// See specification for further info.

__attribute__((used, section(".limine_requests")))
static volatile uint64_t limine_base_revision[] = LIMINE_BASE_REVISION(6);

// The Limine requests can be placed anywhere, but it is important that
// the compiler does not optimise them away, so, usually, they should
// be made volatile or equivalent, _and_ they should be accessed at least
// once or marked as used with the "used" attribute as done here.

__attribute__((used, section(".limine_requests")))
static volatile struct limine_framebuffer_request framebuffer_request = {
    .id = LIMINE_FRAMEBUFFER_REQUEST_ID,
    .revision = 0
};

// Memory map request to get the layout of physical RAM
__attribute__((used, section(".limine_requests")))
static volatile struct limine_memmap_request memmap_request = {
    .id = LIMINE_MEMMAP_REQUEST_ID,
    .revision = 0
};

// HHDM request: maps all physical memory to a high virtual address
__attribute__((used, section(".limine_requests")))
static volatile struct limine_hhdm_request hhdm_request = {
    .id = LIMINE_HHDM_REQUEST_ID,
    .revision = 0
};

// Kernel address request: gives us the physical and virtual base of the kernel
__attribute__((used, section(".limine_requests")))
static volatile struct limine_executable_address_request kernel_address_request = {
    .id = LIMINE_EXECUTABLE_ADDRESS_REQUEST_ID,
    .revision = 0
};

// ACPI RSDP Request: asks the bootloader for the Root System Description Pointer
__attribute__((used, section(".limine_requests")))
static volatile struct limine_rsdp_request rsdp_request = {
    .id = LIMINE_RSDP_REQUEST_ID,
    .revision = 0
};

// Module Request: asks the bootloader to load files (like bitmaps) into memory
__attribute__((used, section(".limine_requests")))
static volatile struct limine_module_request module_request = {
    .id = LIMINE_MODULE_REQUEST_ID,
    .revision = 0
};

// Finally, define the start and end markers for the Limine requests.
// These can also be moved anywhere, to any .c file, as seen fit.

__attribute__((used, section(".limine_requests_start")))
static volatile uint64_t limine_requests_start_marker[] = LIMINE_REQUESTS_START_MARKER;

__attribute__((used, section(".limine_requests_end")))
static volatile uint64_t limine_requests_end_marker[] = LIMINE_REQUESTS_END_MARKER;

// Helper to check string ending (since we don't have standard libc)
static int ends_with(const char* str, const char* suffix) {
    int str_len = 0; while (str[str_len]) str_len++;
    int suf_len = 0; while (suffix[suf_len]) suf_len++;
    if (str_len < suf_len) return 0;
    for (int i = 0; i < suf_len; i++) {
        if (str[str_len - suf_len + i] != suffix[i]) return 0;
    }
    return 1;
}

// Fetch a file that was loaded into RAM by Limine bootloader
void* get_limine_module(const char* name, uint32_t* size_out) {
    if (vfs_get_root() != NULL) {
        vfs_node_t *node = vfs_open(name);
        if (!node) {
            char path_buf[128];
            path_buf[0] = '/'; path_buf[1] = 'd'; path_buf[2] = '/';
            path_buf[3] = 'm'; path_buf[4] = 'e'; path_buf[5] = 'd';
            path_buf[6] = 'i'; path_buf[7] = 'a'; path_buf[8] = '/';
            int i = 0;
            while (name[i] && i < 100) {
                path_buf[9 + i] = name[i];
                i++;
            }
            path_buf[9 + i] = '\0';
            node = vfs_open(path_buf);
        }
        if (node && node->data) {
            if (size_out) *size_out = (uint32_t)node->size;
            return node->data;
        }
    }

    if (module_request.response == NULL) return NULL;
    for (uint64_t i = 0; i < module_request.response->module_count; i++) {
        struct limine_file *f = module_request.response->modules[i];
        if (ends_with(f->path, name)) {
            if (size_out) *size_out = f->size;
            return f->address;
        }
    }
    return NULL;
}

// Halt and catch fire function.
static void hcf(void) {
    for (;;) {
#if defined (__x86_64__)
        asm ("hlt");
#elif defined (__aarch64__) || defined (__riscv)
        asm ("wfi");
#elif defined (__loongarch64)
        asm ("idle 0");
#endif
    }
}

// The following will be our kernel's entry point.
// If renaming kmain() to something else, make sure to change the
// linker script accordingly.
void kmain(void) {
    // Ensure the bootloader actually understands our base revision (see spec).
    if (LIMINE_BASE_REVISION_SUPPORTED(limine_base_revision) == false) {
        hcf();
    }

    // Ensure we got a framebuffer.
    if (framebuffer_request.response == NULL
     || framebuffer_request.response->framebuffer_count < 1) {
        hcf();
    }

    // Fetch the first framebuffer.
    struct limine_framebuffer *framebuffer = framebuffer_request.response->framebuffers[0];

    // Print custom system banner
    const char* banner = "SYSTEM INITIALIZED: Welcome to Professional 64-Bit Mode.";
    (void)banner;

    // Set globals for ISR
    global_fb_ptr = framebuffer->address;
    global_fb_width = framebuffer->width;
    global_fb_height = framebuffer->height;
    global_fb_pitch = framebuffer->pitch;

    // Initialize the new terminal renderer FIRST so we can print boot logs!
    terminal_init(framebuffer->address, framebuffer->width, framebuffer->height, framebuffer->pitch);
    
    // Initialize the command line shell
    shell_init();
    
    // Initialize QEMU Serial Logging (COM1)
    extern void serial_init(void);
    serial_init();
    extern void qemu_log(const char* str);
    qemu_log("[OS] Serial logging initialized successfully!\n");
    
    terminal_print("Welcome to your custom OS terminal!\n");
    terminal_print("Type 'help' to see available commands...\n\n> ");

    // Initialize the Global Descriptor Table (GDT) and refresh segments
    gdt_init();
    
    // Initialize the Task State Segment (TSS) for Ring 3 transitions
    extern void tss_init(void);
    tss_init();
    
    // Initialize Hardware System Calls (MSRs)
    extern void syscall_init(void);
    syscall_init();

    // Check if we got the required Limine requests
    if (memmap_request.response == NULL || hhdm_request.response == NULL) {
        hcf();
    }

    uint64_t hhdm_offset = hhdm_request.response->offset;

    // Initialize the Physical Memory Manager (PMM)
    pmm_init(memmap_request.response, hhdm_offset);

    // Initialize the Virtual Memory Manager (VMM)
    vmm_init(hhdm_offset);

    // Initialize the Kernel Heap Allocator at Virtual Address 0xFFFF900000000000 (1MB initial)
    heap_init((void*)0xFFFF900000000000, 1024 * 1024);

    // Phase 2: ACPI & APIC Initialization
    if (rsdp_request.response != NULL) {
        acpi_init(rsdp_request.response->address, hhdm_offset);
        
        struct acpi_header* madt_header = acpi_find_table("APIC");
        if (madt_header) {
            terminal_print("[ACPI] Successfully found MADT (APIC table)!\n");
            apic_init((uint64_t)madt_header, hhdm_offset);
            ioapic_init((uint64_t)madt_header, hhdm_offset);
        } else {
            terminal_print("[ACPI] Failed to find MADT (APIC table).\n");
        }
    } else {
        terminal_print("[ACPI] Limine did not provide RSDP!\n");
    }

    // CRITICAL: Disable the legacy 8259 PIC!
    // Since we are using the modern APIC/IOAPIC, leaving the old PIC enabled 
    // causes duplicate hardware interrupts, locking up the CPU completely!
    pic_disable();

    // Set up Timer ISR on Vector 32 (IRQ 0 equivalent)
    idt_set_descriptor(32, timer_isr, 0x8E);

    // Set up Keyboard ISR on Vector 33 (IRQ 1 equivalent)
    idt_set_descriptor(33, keyboard_isr, 0x8E); // 0x8E = 32-bit Interrupt Gate, Present
    ioapic_set_entry(1, 33); // Unmask Keyboard IRQ 1 and route to Vector 33

    // Set up Mouse ISR on Vector 44 (IRQ 12 equivalent)
    idt_set_descriptor(44, mouse_isr, 0x8E);
    ioapic_set_entry(12, 44); // Unmask Mouse IRQ 12 and route to Vector 44

    // Load IDT
    idt_init();

    // Start the High-Precision APIC Timer on Vector 32
    apic_timer_init(32);

    // Enumerate the PCI Bus to discover hardware (Hard Drives, Network Cards, Graphics)
    pci_enumerate();
    
    // Probe and initialize Universal GPU Detection & Driver Architecture
    gpu_init(hhdm_offset, (void*)framebuffer->address, (uint32_t)framebuffer->width, (uint32_t)framebuffer->height, (uint32_t)framebuffer->pitch);
    
    // Initialize AHCI to communicate with the SATA hard drive
    ahci_init(hhdm_offset);
    
    int sata_port = ahci_get_active_port();
    if (sata_port != -1) {
        terminal_print("[MAIN] Launching FAT32 Subsystem...\n");
        // Initialize FAT32 filesystem
        fat32_init((uint32_t)sata_port, hhdm_offset);
    } else {
        terminal_print("[MAIN] WARNING: No AHCI SATA drive found. FAT32 subsystem disabled.\n");
    }
    
    // Initialize Virtual File System (VFS) and Ramdisk / Limine Modules
    terminal_print("[MAIN] Initializing Virtual File System (VFS)...\n");
    vfs_init(module_request.response);
    
    // Initialize GUI (Always do this, since we now use Limine Modules for assets)
        gui_init(framebuffer->address, framebuffer->width, framebuffer->height, framebuffer->pitch);
        
        // Hide bootloader logs by clearing the screen to black
        gui_clear_screen(0x00000000);
        
        // Render First Logo (via Limine Modules)
        uint32_t size1 = 0;
        void* file1 = get_limine_module("logo1.bmp", &size1);
        if (file1) {
            bmp_draw(file1, framebuffer->width / 2, framebuffer->height / 2);
            gui_swap_buffers();
        }
        
        // Create a flowing RGB animated wave!
        int bar_width = 300; // Horizontal width (approx 2-3 cm)
        int bar_height = 6;  // Thickness of the wave
        int bar_x = (framebuffer->width - bar_width) / 2;
        int bar_y = framebuffer->height - 150;

        // Pre-computed smooth sine wave heights (since we don't have math.h)
        int wave_pattern[32] = {
            0, 1, 2, 3, 4, 5, 6, 6, 6, 5, 4, 3, 2, 1, 0, -1,
            -2, -3, -4, -5, -6, -7, -7, -7, -6, -5, -4, -3, -2, -1, 0, 0
        };

        // Run the animation for 40 frames (fast boot)
        for (int frame = 0; frame < 40; frame++) {
            for (int x = 0; x < bar_width; x++) {
                
                // 1. Determine the color (Flowing Indian Flag: Saffron -> White -> Green)
                int color_phase = (x - (frame * 5)) % 300;
                if (color_phase < 0) color_phase += 300;
                
                uint32_t color;
                if (color_phase < 100) {
                    color = 0x00FF9933; // Saffron (Orange)
                } else if (color_phase < 200) {
                    color = 0x00FFFFFF; // White
                } else {
                    color = 0x00138808; // Green
                }

                // 2. Determine the physical wave height (Undulating motion)
                int wave_idx = ((x + (frame * 2)) % 32);
                if (wave_idx < 0) wave_idx += 32;
                int y_offset = wave_pattern[wave_idx];

                // 3. Draw the vertical strip (drawing the wave, and erasing the trails with black)
                for (int y = -10; y < 15; y++) {
                    if (y >= y_offset && y < y_offset + bar_height) {
                        gui_draw_pixel(bar_x + x, bar_y + y, color); // Draw wave
                    } else {
                        gui_draw_pixel(bar_x + x, bar_y + y, 0x00000000); // Erase trail
                    }
                }
            }
            gui_swap_buffers();
            // Micro-delay between frames so the animation is smooth and visible
            for (volatile uint64_t i = 0; i < 20000000ULL; i++) {}
        }
        
        // Clear screen to black again
        gui_clear_screen(0x00000000);
        
        // Render Second Logo (via Limine Modules)
        uint32_t size2 = 0;
        void* file2 = get_limine_module("logo2.bmp", &size2);
        if (file2) {
            bmp_draw(file2, framebuffer->width / 2, framebuffer->height / 2);
            gui_swap_buffers();
        }
        
        // Delay for the second logo (short, ~0.3 sec)
        for (volatile uint64_t i = 0; i < 300000000ULL; i++) {}
        // --- START LOCK SCREEN ---
        lockscreen_init();
        gui_swap_buffers();

    // Initialize the PS/2 Subsystem (Keyboard & Mouse) with canonical 8042 sequence
    ps2_init_robust();
    mouse_init();

    // We are fully configured. Enable hardware interrupts!
    asm volatile("sti");

    // We are now fully Interrupt-Driven!
    // The main thread will act as the Lockscreen and Desktop Compositor!
    extern volatile int vsync_tick;
    extern void wm_compose(void);
    extern void gui_swap_buffers(void);
    int desktop_started = 0;
    extern int lockscreen_active;
    
    while (1) {
        // Continuous Real-Time Input Polling: Zero latency for keyboard and mouse
        ps2_troubleshooter_poll();
        
        if (vsync_tick) {
            vsync_tick = 0;
            
            // Process asynchronous mouse events safely in the Main thread
            extern int mouse_x, mouse_y, mouse_left_clicked, mouse_left_pressed;
            extern void wm_handle_click(int x, int y);
            extern void wm_handle_drag(int x, int y, int dragging);
            
            if (mouse_left_clicked) {
                mouse_left_clicked = 0; // Clear flag
                if (!lockscreen_active) {
                    wm_handle_click(mouse_x, mouse_y);
                } else {
                    extern void lockscreen_handle_click(int x, int y);
                    lockscreen_handle_click(mouse_x, mouse_y);
                }
            }
            if (!lockscreen_active) {
                wm_handle_drag(mouse_x, mouse_y, mouse_left_pressed);
            }
            
            if (lockscreen_active) {
                extern void lockscreen_compose(void);
                lockscreen_compose();
                gui_swap_buffers();
            } else {
                if (!desktop_started) {
                    desktop_started = 1;
                    wm_init();
                    
                    // Launch Interactive Terminal App Window
                    window_t* term = wm_create_window(520, 320, "Quantum Terminal");
                    if (term) {
                        term->x = 60;
                        term->y = 50;
                        app_term_init(term);
                    }

                    // Launch Interactive Calculator App Window
                    window_t* calc = wm_create_window(340, 400, "Calculator");
                    if (calc) {
                        calc->x = 580;
                        calc->y = 50;
                        app_calc_init(calc);
                    }
                }
                wm_compose();
            }
        }
        
        asm volatile("pause");
    }
}

// User Thread will be loaded via ELF loader
void user_thread_launcher(void) {
    extern void* get_limine_module(const char* name, uint32_t* size_out);
    extern uint64_t elf_load(void* file_data, uint64_t* out_stack_pointer);
    extern void jump_to_ring3(uint64_t entry_point, uint64_t user_stack);
    
    void* elf_data = get_limine_module("test_app.elf", 0);
    if (!elf_data) {
        extern void terminal_print(const char* str);
        terminal_print("[OS] Failed to find test_app.elf in Limine modules!\n");
        while(1);
    }
    
    uint64_t user_stack;
    uint64_t entry_point = elf_load(elf_data, &user_stack);
    if (!entry_point) {
        extern void terminal_print(const char* str);
        terminal_print("[OS] Failed to load ELF!\n");
        while(1);
    }
    
    // CRITICAL: We MUST set the TSS Kernel Stack!
    // If the timer interrupt fires while in Ring 3, the CPU needs a valid Ring 0 stack
    // to push the interrupt frame onto. Otherwise, we get a Double Fault / Red Screen!
    extern void tss_set_kernel_stack(uint64_t stack);
    extern void* kmalloc(size_t size);
    
    // Allocate an 8KB Kernel Stack for this User Process to handle interrupts/syscalls
    uint64_t process_kernel_stack = (uint64_t)kmalloc(8192) + 8192;
    tss_set_kernel_stack(process_kernel_stack);
    
    // Drop to Ring 3! (This does not return)
    jump_to_ring3(entry_point, user_stack);
}

// Background Thread: Animates a flowing Indian Flag wave!
void wave_thread_func(void) {
    extern void gui_draw_pixel_front(int x, int y, uint32_t color);
    extern int global_fb_width;
    extern int global_fb_height;
    
    int bar_width = 300;
    int bar_height = 6;
    int bar_x = (global_fb_width - bar_width) / 2;
    int bar_y = global_fb_height - 150;

    int wave_pattern[32] = {
        0, 1, 2, 3, 4, 5, 6, 6, 6, 5, 4, 3, 2, 1, 0, -1,
        -2, -3, -4, -5, -6, -7, -7, -7, -6, -5, -4, -3, -2, -1, 0, 0
    };

    int frame = 0;
    while (1) {
        for (int x = 0; x < bar_width; x++) {
            int color_phase = (x - (frame * 5)) % 300;
            if (color_phase < 0) color_phase += 300;
            
            uint32_t color;
            if (color_phase < 100) color = 0x00FF9933; // Saffron
            else if (color_phase < 200) color = 0x00FFFFFF; // White
            else color = 0x00138808; // Green

            int wave_idx = ((x + (frame * 2)) % 32);
            if (wave_idx < 0) wave_idx += 32;
            int y_offset = wave_pattern[wave_idx];

            for (int y = -10; y < 15; y++) {
                if (y >= y_offset && y < y_offset + bar_height) {
                    gui_draw_pixel_front(bar_x + x, bar_y + y, color);
                } else {
                    gui_draw_pixel_front(bar_x + x, bar_y + y, 0x00000000);
                }
            }
        }
        frame++;
        
        // Yield CPU to the next thread immediately so the mouse stays 60 FPS smooth!
        extern void thread_yield(void);
        thread_yield();
    }
}

void spawn_wave_thread(void) {
    extern void thread_create(void (*entry_point)(void));
    thread_create(wave_thread_func);
}
