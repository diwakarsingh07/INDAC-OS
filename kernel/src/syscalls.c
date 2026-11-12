#include "syscalls.h"
#include "terminal.h"

// MSR definitions for Syscalls
#define IA32_STAR     0xC0000081
#define IA32_LSTAR    0xC0000082
#define IA32_SFMASK   0xC0000084
#define IA32_EFER     0xC0000080

static inline void wrmsr(uint32_t msr, uint64_t value) {
    uint32_t low = value & 0xFFFFFFFF;
    uint32_t high = value >> 32;
    asm volatile("wrmsr" : : "a"(low), "d"(high), "c"(msr));
}

static inline uint64_t rdmsr(uint32_t msr) {
    uint32_t low, high;
    asm volatile("rdmsr" : "=a"(low), "=d"(high) : "c"(msr));
    return ((uint64_t)high << 32) | low;
}

// External assembly stub for syscall entry
extern void syscall_entry(void);

void syscall_init(void) {
    // 1. Enable System Calls in EFER (bit 0)
    uint64_t efer = rdmsr(IA32_EFER);
    wrmsr(IA32_EFER, efer | 1);
    
    // 2. Set IA32_STAR (Segment selectors)
    // Bits 47:32 = Kernel CS (0x08). SS will be 0x08 + 8 = 0x10.
    // Bits 63:48 = User CS/SS base. 
    //    For SYSRET, SS is base + 8, CS is base + 16.
    //    Our User Data is 0x18. User Code is 0x20.
    //    So we need base + 8 = 0x18 -> base = 0x10.
    //    Then CS = 0x10 + 16 = 0x20. Perfect!
    uint64_t star = ((0x08ULL << 32) | (0x10ULL << 48));
    wrmsr(IA32_STAR, star);
    
    // 3. Set IA32_LSTAR (Target RIP for syscalls)
    wrmsr(IA32_LSTAR, (uint64_t)&syscall_entry);
    
    // 4. Set IA32_SFMASK (Mask out IF, DF, TF when entering syscall)
    // 0x200 (IF - Interrupt Flag)
    wrmsr(IA32_SFMASK, 0x200);
    
    terminal_print("[SYSCALL] Hardware System Call Interface Enabled.\n");
}

// C handler called by the assembly stub
uint64_t syscall_handler(uint64_t syscall_num, uint64_t arg1, uint64_t arg2, uint64_t arg3, uint64_t arg4, uint64_t arg5) {
    uint64_t ret = 0;
    
    if (syscall_num == 1) { // sys_print
        const char* str = (const char*)arg1;
        terminal_print(str);
    } else if (syscall_num == 2) { // sys_yield
        extern void thread_yield(void);
        thread_yield();
    } else if (syscall_num == 3) { // sys_create_window
        int w = (int)arg1;
        int h = (int)arg2;
        const char* title = (const char*)arg3;
        
        extern void* wm_create_window(int width, int height, const char* title);
        void* win = wm_create_window(w, h, title);
        ret = (uint64_t)win;
    } else if (syscall_num == 4) { // sys_draw_pixel
        extern void* wm_create_window(int width, int height, const char* title); // Just for type checking, we should include wm.h
        // Instead of including wm.h, let's just cast
        struct window {
            int id;
            int x, y, width, height;
            char title[64];
            uint32_t* framebuffer;
        };
        struct window* win = (struct window*)arg1;
        int x = (int)arg2;
        int y = (int)arg3;
        uint32_t color = (uint32_t)arg4;
        
        if (win && win->framebuffer) {
            if (x >= 0 && x < win->width && y >= 0 && y < win->height) {
                win->framebuffer[y * win->width + x] = color;
            }
        }
    }
    
    return ret;
}
