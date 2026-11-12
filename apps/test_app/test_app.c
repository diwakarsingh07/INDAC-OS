#include <stdint.h>

// Syscall stubs
static inline void sys_print(const char* str) {
    asm volatile(
        "mov $1, %%rax\n"
        "mov %0, %%rdi\n"
        "syscall\n"
        : 
        : "r"(str)
        : "rax", "rcx", "r11"
    );
}

static inline void sys_yield(void) {
    asm volatile(
        "mov $2, %%rax\n"
        "syscall\n"
        : 
        : 
        : "rax", "rcx", "r11"
    );
}

static inline void* sys_create_window(int width, int height, const char* title) {
    void* win;
    asm volatile(
        "mov $3, %%rax\n"
        "mov %1, %%rdi\n"
        "mov %2, %%rsi\n"
        "mov %3, %%rdx\n"
        "syscall\n"
        "mov %%rax, %0\n"
        : "=r"(win)
        : "r"((uint64_t)width), "r"((uint64_t)height), "r"(title)
        : "rax", "rcx", "r11"
    );
    return win;
}

static inline void sys_draw_pixel(void* win, int x, int y, uint32_t color) {
    asm volatile(
        "mov $4, %%rax\n"
        "mov %0, %%rdi\n"
        "mov %1, %%rsi\n"
        "mov %2, %%rdx\n"
        "mov %3, %%r10\n"
        "syscall\n"
        : 
        : "r"(win), "r"((uint64_t)x), "r"((uint64_t)y), "r"((uint64_t)color)
        : "rax", "rcx", "r11"
    );
}

void draw_rect(void* win, int x, int y, int w, int h, uint32_t color) {
    for (int i = 0; i < h; i++) {
        for (int j = 0; j < w; j++) {
            sys_draw_pixel(win, x + j, y + i, color);
        }
    }
}

// Entry point
void _start(void) {
    sys_print("[Ring 3] App starting...\n");
    
    int win_w = 400;
    int win_h = 300;
    void* win = sys_create_window(win_w, win_h, "Bouncing Box App (Ring 3)");
    
    int box_x = 10;
    int box_y = 10;
    int box_w = 40;
    int box_h = 40;
    int dx = 2;
    int dy = 2;
    
    while (1) {
        // Clear background
        draw_rect(win, 0, 0, win_w, win_h, 0x00222233);
        
        // Draw bouncing box
        draw_rect(win, box_x, box_y, box_w, box_h, 0x00FF9933);
        
        // Move box
        box_x += dx;
        box_y += dy;
        
        if (box_x <= 0 || box_x + box_w >= win_w) dx = -dx;
        if (box_y <= 0 || box_y + box_h >= win_h) dy = -dy;
        
        // Yield to let the OS compose the window and keep the mouse smooth
        sys_yield();
    }
}
