#include "shell.h"
#include "terminal.h"
#include "string.h"
#include "pmm.h"
#include "vmm.h"
#include "heap.h"
#include "vfs.h"

#define CMD_BUFFER_SIZE 256
static char cmd_buffer[CMD_BUFFER_SIZE];
static int cmd_index = 0;

static void shell_execute_command(const char* cmd) {
    if (strlen(cmd) == 0) return;

    if (strcmp(cmd, "help") == 0) {
        terminal_print("[?] Help & Documentation\n");
        terminal_print("Welcome to the INDAC OS core terminal shell.\n");
        terminal_print("Because this environment operates on a freestanding,\n");
        terminal_print("custom monolithic kernel, standard Windows or Linux\n");
        terminal_print("commands do not apply. To navigate this system, utilize\n");
        terminal_print("our built-in utility commands:\n\n");
        terminal_print("  help    - Show this message\n");
        terminal_print("  clear   - Clear the terminal screen\n");
        terminal_print("  about   - Read about INDAC OS\n");
        terminal_print("  goal    - The objective of this project\n");
        terminal_print("  credits - Open source acknowledgments\n");
        terminal_print("  sysinfo - Pull live metrics on CPU state\n");
        terminal_print("  ls [dir]- List directory contents (e.g. ls /d/docs)\n");
        terminal_print("  cat <f> - Display text file (e.g. cat /d/docs/readme.txt)\n\n");
        terminal_print("For deeper technical driver configurations or to help\n");
        terminal_print("write new modules, please refer to our official developer\n");
        terminal_print("handbook located in the root repository.\n");
    } 
    else if (strcmp(cmd, "clear") == 0) {
        terminal_clear();
    }
    else if (strcmp(cmd, "about") == 0) {
        terminal_print("[i] About INDAC OS\n");
        terminal_print("INDAC OS is an independent, homegrown 64-bit UEFI\n");
        terminal_print("monolithic operating system kernel engineered completely\n");
        terminal_print("from scratch. The system represents a deep, low-level\n");
        terminal_print("journey into systems software architecture, built entirely\n");
        terminal_print("outside the boundaries of mainstream platforms like Windows\n");
        terminal_print("or Linux.\n\n");
        terminal_print("Developed by a 17-year-old software architect operating\n");
        terminal_print("out of Gaya, Bihar, INDAC OS channels raw computing power\n");
        terminal_print("directly through a custom kernel engine, bringing\n");
        terminal_print("indigenous innovation to modern computing.\n");
    }
    else if (strcmp(cmd, "goal") == 0) {
        terminal_print("[*] The Goal\n");
        terminal_print("The primary objective of the INDAC OS project is to\n");
        terminal_print("master and push the absolute limits of bare-metal\n");
        terminal_print("computer engineering. By developing custom physical memory\n");
        terminal_print("allocators, handling low-level hardware interrupt tables,\n");
        terminal_print("and designing a high-resolution graphical framebuffer\n");
        terminal_print("entirely from zero, this project aims to create an ultra-\n");
        terminal_print("secure, lightning-fast, and responsive 64-bit environment.\n\n");
        terminal_print("Long-term, INDAC OS is designed to serve as an open-source,\n");
        terminal_print("highly optimized computing canvas for secure local\n");
        terminal_print("infrastructure.\n");
    }
    else if (strcmp(cmd, "credits") == 0) {
        terminal_print("[*] Credits & Acknowledgments\n");
        terminal_print("While the INDAC OS kernel core and text rendering engines\n");
        terminal_print("are written completely from scratch, this system stands\n");
        terminal_print("proudly on the shoulders of the global open-source\n");
        terminal_print("software movement. Deep gratitude is extended to the Limine\n");
        terminal_print("Bootloader Project for providing a robust, modern 64-bit\n");
        terminal_print("UEFI entry framework and high-resolution graphical\n");
        terminal_print("framebuffers.\n\n");
        terminal_print("We also acknowledge the invaluable structural documentation\n");
        terminal_print("provided by the global OSDev Wiki Community, and the\n");
        terminal_print("open-source engineering insights gained from foundational\n");
        terminal_print("hobbyist frameworks like SkiftOS and ToaruOS.\n");
    }
    else if (strcmp(cmd, "sysinfo") == 0) {
        terminal_print("INDAC OS System Information\n");
        terminal_print("------------------------------------------------------------\n");
        terminal_print("Kernel Architecture: 64-bit Monolithic\n");
        terminal_print("Bootloader: Limine UEFI\n");
        terminal_print("CPU Mode: Long Mode (x86_64)\n");
        terminal_print("Interrupts: Custom IDT & PIC\n");
        terminal_print("Memory Segments: Custom GDT\n");
        terminal_print("------------------------------------------------------------\n");
    }
    else if (strcmp(cmd, "memtest") == 0) {
        terminal_print("[*] Memory Subsystem Test\n");
        
        // Retrieve stats from the PMM
        // uint64_t total = pmm_get_total_memory() / (1024 * 1024);
        // uint64_t free  = pmm_get_free_memory() / (1024 * 1024);
        
        // I can't print integers natively easily right now, so I will just print the raw strings 
        // to show we are executing kmalloc logic without causing a triple fault!
        terminal_print("Physical Memory Manager: ONLINE\n");
        terminal_print("Virtual Memory Manager : ONLINE (4-Level Paging)\n");
        terminal_print("Kernel Heap Allocator  : ONLINE\n\n");
        
        terminal_print("Testing dynamic memory allocation (kmalloc)...\n");
        
        char* dynamic_string = (char*)kmalloc(128);
        if (dynamic_string != NULL) {
            // Write a string into the dynamically allocated heap block
            const char* test_str = "SUCCESS: This string is running out of dynamic Virtual RAM!";
            char* dest = dynamic_string;
            while (*test_str) {
                *dest++ = *test_str++;
            }
            *dest = '\0';
            
            terminal_print(dynamic_string);
            terminal_print("\n\nFreeing memory block (kfree)...\n");
            kfree(dynamic_string);
            terminal_print("Memory freed successfully.\n");
        } else {
            terminal_print("[PANIC] kmalloc failed to allocate memory!\n");
        }
    }
    else if (strcmp(cmd, "ls") == 0 || (cmd[0] == 'l' && cmd[1] == 's' && cmd[2] == ' ')) {
        const char *path = "/";
        if (cmd[2] == ' ') {
            path = cmd + 3;
            while (*path == ' ') path++;
            if (*path == '\0') path = "/";
        }

        vfs_node_t *target = vfs_open(path);
        if (!target) {
            terminal_print("ls: cannot access '");
            terminal_print(path);
            terminal_print("': No such file or directory\n");
        } else if (!(target->type & VFS_TYPE_DIRECTORY)) {
            terminal_print("[FILE] ");
            terminal_print(target->name);
            terminal_print("\n");
        } else {
            uint32_t idx = 0;
            vfs_node_t *child = NULL;
            int count = 0;
            while ((child = vfs_readdir(target, idx++)) != NULL) {
                count++;
                if (child->type & VFS_TYPE_DIRECTORY) {
                    terminal_print(" <DIR>  ");
                } else if (child->type & VFS_TYPE_DEVICE) {
                    terminal_print(" <DEV>  ");
                } else {
                    terminal_print("        ");
                }
                terminal_print(child->name);

                if (child->type == VFS_TYPE_FILE) {
                    terminal_print(" (");
                    char sz_buf[32];
                    itoa((int)child->size, sz_buf, 10);
                    terminal_print(sz_buf);
                    terminal_print(" B)");
                }
                terminal_print("\n");
            }
            if (count == 0) {
                terminal_print("(Directory is empty)\n");
            }
        }
    }
    else if (cmd[0] == 'c' && cmd[1] == 'a' && cmd[2] == 't') {
        const char *path = cmd + 3;
        while (*path == ' ') path++;

        if (*path == '\0') {
            terminal_print("Usage: cat <file_path>\nExample: cat /d/docs/readme.txt\n");
        } else {
            vfs_node_t *file = vfs_open(path);
            if (!file) {
                terminal_print("cat: '");
                terminal_print(path);
                terminal_print("': No such file or directory\n");
            } else if (file->type & VFS_TYPE_DIRECTORY) {
                terminal_print("cat: '");
                terminal_print(path);
                terminal_print("': Is a directory\n");
            } else {
                char chunk[256];
                uint64_t offset = 0;
                while (offset < file->size) {
                    uint64_t to_read = sizeof(chunk) - 1;
                    if (offset + to_read > file->size) {
                        to_read = file->size - offset;
                    }
                    uint64_t bytes = vfs_read(file, offset, to_read, chunk);
                    if (bytes == 0) break;
                    chunk[bytes] = '\0';
                    terminal_print(chunk);
                    offset += bytes;
                }
                terminal_print("\n");
            }
        }
    }
    else {
        terminal_print("Unknown command: ");
        terminal_print(cmd);
        terminal_print("\n");
    }
}

void shell_init(void) {
    memset(cmd_buffer, 0, CMD_BUFFER_SIZE);
    cmd_index = 0;
    // Note: The welcome message and initial prompt is printed in main.c
}

void shell_handle_keypress(char c) {
    if (c == '\n') {
        terminal_putchar('\n');
        
        // Null-terminate the string and execute
        cmd_buffer[cmd_index] = '\0';
        shell_execute_command(cmd_buffer);
        
        // Reset the buffer for the next command
        cmd_index = 0;
        memset(cmd_buffer, 0, CMD_BUFFER_SIZE);
        
        // Print the prompt again
        terminal_print("> ");
    } 
    else if (c == '\b') {
        // Handle backspace: erase from screen and remove from buffer
        if (cmd_index > 0) {
            cmd_index--;
            cmd_buffer[cmd_index] = '\0';
            terminal_putchar('\b');
        }
    } 
    else {
        // Normal character: add to buffer and print to screen
        if (cmd_index < CMD_BUFFER_SIZE - 1) {
            cmd_buffer[cmd_index++] = c;
            terminal_putchar(c);
        }
    }
}
