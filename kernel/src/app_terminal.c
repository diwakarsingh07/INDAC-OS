#include "app_terminal.h"
#include "gui.h"
#include "string.h"
#include "pmm.h"
#include "rtc.h"
#include "virtio_gpu.h"
#include "io.h"
#include <stdbool.h>

// Forward declarations for kernel helper functions
extern void itoa(int value, char* str, int base);
extern void itoa_pad(int value, char* str, int base, int padding);
extern bool virtio_gpu_is_active(void);

#define TERM_MAX_LINES 64
#define TERM_MAX_COLS  80

typedef struct {
    char text[TERM_MAX_COLS];
    uint32_t color;
} term_line_t;

// Terminal State
static term_line_t term_lines[TERM_MAX_LINES];
static int term_line_count = 0;
static int term_scroll_offset = 0;

static char input_buf[TERM_MAX_COLS];
static int input_len = 0;

static uint32_t prompt_color = 0x0000E5FF; // Neon Cyan default
static uint32_t text_color   = 0x00DDDDDD; // Off-white
static uint32_t accent_color = 0x00FF9933; // Saffron Gold accent

static int cursor_blink = 0;

// Local string helper functions
static int term_strncmp(const char* s1, const char* s2, int n) {
    for (int i = 0; i < n; i++) {
        if (s1[i] != s2[i]) return s1[i] - s2[i];
        if (s1[i] == '\0') return 0;
    }
    return 0;
}

static void term_strcpy(char* dest, const char* src) {
    int i = 0;
    while (src[i] && i < TERM_MAX_COLS - 1) {
        dest[i] = src[i];
        i++;
    }
    dest[i] = '\0';
}

static int term_atoi(const char* s) {
    int res = 0;
    int sign = 1;
    while (*s == ' ') s++;
    if (*s == '-') { sign = -1; s++; }
    else if (*s == '+') { s++; }
    while (*s >= '0' && *s <= '9') {
        res = res * 10 + (*s - '0');
        s++;
    }
    return res * sign;
}

static void term_add_line(const char* text, uint32_t color) {
    if (term_line_count < TERM_MAX_LINES) {
        term_strcpy(term_lines[term_line_count].text, text);
        term_lines[term_line_count].color = color;
        term_line_count++;
    } else {
        // Scroll lines up
        for (int i = 1; i < TERM_MAX_LINES; i++) {
            term_lines[i - 1] = term_lines[i];
        }
        term_strcpy(term_lines[TERM_MAX_LINES - 1].text, text);
        term_lines[TERM_MAX_LINES - 1].color = color;
    }
}

static void term_clear(void) {
    term_line_count = 0;
    term_scroll_offset = 0;
    input_len = 0;
    input_buf[0] = '\0';
}

static void term_print_banner(void) {
    term_add_line("==================================================", accent_color);
    term_add_line("   INDAC QUANTUM SHELL v2.0 - 64-BIT HYBRID OS", 0x0000E5FF);
    term_add_line("   Engineered from Scratch | Pure Monolithic Ring 0", 0x00AAAAAA);
    term_add_line("==================================================", accent_color);
    term_add_line("Type 'help' for command manual | 'fetch' for system specs", 0x0000E676);
    term_add_line("", text_color);
}

// Simple Arithmetic Calculator
static void term_cmd_calc(const char* expr) {
    while (*expr == ' ') expr++;
    if (*expr == '\0') {
        term_add_line("Usage: calc <num> <+|-|*|/> <num>", 0x00FFA726);
        return;
    }

    int a = term_atoi(expr);
    while (*expr && *expr != '+' && *expr != '-' && *expr != '*' && *expr != '/') expr++;
    if (*expr == '\0') {
        term_add_line("Error: Operator (+, -, *, /) not found.", 0x00FF5252);
        return;
    }

    char op = *expr++;
    int b = term_atoi(expr);
    int result = 0;

    if (op == '+') result = a + b;
    else if (op == '-') result = a - b;
    else if (op == '*') result = a * b;
    else if (op == '/') {
        if (b == 0) {
            term_add_line("Error: Division by zero!", 0x00FF5252);
            return;
        }
        result = a / b;
    }

    char res_buf[64];
    char num_buf[16];
    itoa(result, num_buf, 10);
    term_strcpy(res_buf, "Result: ");
    int idx = 8;
    int j = 0;
    while (num_buf[j] && idx < 63) res_buf[idx++] = num_buf[j++];
    res_buf[idx] = '\0';

    term_add_line(res_buf, 0x0000E676);
}

static void term_cmd_fetch(void) {
    term_add_line("      /\\_/\\       OS: IndacOS trail v2.0 (x86_64)", 0x0000E5FF);
    term_add_line("     ( o.o )      Kernel: Freestanding Monolithic (Ring 0)", 0x0000E5FF);
    term_add_line("      > ^ <       Host: QEMU q35 OVMF UEFI Environment", 0x00FFFFFF);
    term_add_line("     /|   |\\      Compositor: Glassmorphic Double-Buffer", 0x00FFFFFF);
    term_add_line("    (_|   |_)     Driver: VirtIO-GPU 1.0 OASIS Accelerated", 0x0000E676);

    uint64_t total_mb = pmm_get_total_memory() / (1024 * 1024);
    uint64_t free_mb  = pmm_get_free_memory() / (1024 * 1024);
    uint64_t used_mb  = total_mb > free_mb ? (total_mb - free_mb) : 0;

    char mem_str[64];
    char u_str[10], t_str[10];
    itoa((int)used_mb, u_str, 10);
    itoa((int)total_mb, t_str, 10);

    term_strcpy(mem_str, "                  Memory: ");
    int idx = 26;
    int j = 0;
    while (u_str[j]) mem_str[idx++] = u_str[j++];
    mem_str[idx++] = 'M'; mem_str[idx++] = 'B'; mem_str[idx++] = ' '; mem_str[idx++] = '/'; mem_str[idx++] = ' ';
    j = 0;
    while (t_str[j]) mem_str[idx++] = t_str[j++];
    mem_str[idx++] = 'M'; mem_str[idx++] = 'B';
    mem_str[idx] = '\0';

    term_add_line(mem_str, accent_color);
    term_add_line("                  Shell:Indac-Heart", 0x00FFA726);
}

static void term_cmd_mem(void) {
    uint64_t total_mb = pmm_get_total_memory() / (1024 * 1024);
    uint64_t free_mb  = pmm_get_free_memory() / (1024 * 1024);
    uint64_t used_mb  = total_mb > free_mb ? (total_mb - free_mb) : 0;

    char buf[70];
    term_add_line("[MEMORY SUBSYSTEM METRICS]", 0x0000E5FF);

    char t_str[16], f_str[16], u_str[16];
    itoa((int)total_mb, t_str, 10);
    itoa((int)free_mb, f_str, 10);
    itoa((int)used_mb, u_str, 10);

    term_strcpy(buf, "  Total Physical RAM : ");
    int idx = 23, j = 0;
    while (t_str[j]) buf[idx++] = t_str[j++];
    buf[idx++] = ' '; buf[idx++] = 'M'; buf[idx++] = 'B'; buf[idx] = '\0';
    term_add_line(buf, text_color);

    term_strcpy(buf, "  Allocated / In Use : ");
    idx = 23; j = 0;
    while (u_str[j]) buf[idx++] = u_str[j++];
    buf[idx++] = ' '; buf[idx++] = 'M'; buf[idx++] = 'B'; buf[idx] = '\0';
    term_add_line(buf, 0x00FFA726);

    term_strcpy(buf, "  Available Free RAM : ");
    idx = 23; j = 0;
    while (f_str[j]) buf[idx++] = f_str[j++];
    buf[idx++] = ' '; buf[idx++] = 'M'; buf[idx++] = 'B'; buf[idx] = '\0';
    term_add_line(buf, 0x0000E676);

    // Visual ASCII bar
    char bar[40];
    term_strcpy(bar, "  Usage: [");
    idx = 10;
    int used_blocks = total_mb > 0 ? (int)((used_mb * 20) / total_mb) : 0;
    for (int b = 0; b < 20; b++) {
        if (b < used_blocks) bar[idx++] = '#';
        else bar[idx++] = '.';
    }
    bar[idx++] = ']';
    bar[idx] = '\0';
    term_add_line(bar, 0x0000E5FF);
}

static void term_cmd_gpu(void) {
    term_add_line("[GRAPHICS ACCELERATION SUBSYSTEM]", 0x0000E5FF);
    if (virtio_gpu_is_active()) {
        term_add_line("  Status      : ACTIVE (VirtIO-GPU 1.0 OASIS)", 0x0000E676);
        term_add_line("  Device ID   : 0x1050 (Red Hat VirtIO Modern GPU)", text_color);
        term_add_line("  Resolution  : 1024x768 (32bpp B8G8R8A8)", text_color);
        term_add_line("  VirtQueue   : 64 Descriptors | MMIO Common Config", text_color);
        term_add_line("  Acceleration: 2D Hardware DMA Scanout Flush", 0x0000E5FF);
    } else {
        term_add_line("  Status      : INACTIVE / SOFTWARE FALLBACK", 0x00FFA726);
        term_add_line("  Mode        : Limine Linear Framebuffer (GOP)", text_color);
        term_add_line("  Blit Engine : Optimized Dirty-Box Memory Copy", text_color);
    }
}

static void term_cmd_time(void) {
    datetime_t dt;
    rtc_read_datetime(&dt);
    char buf[40];
    char h_str[3], m_str[3], s_str[3];
    itoa_pad(dt.hour, h_str, 10, 2);
    itoa_pad(dt.minute, m_str, 10, 2);
    itoa_pad(dt.second, s_str, 10, 2);

    term_strcpy(buf, "Current RTC Time: ");
    int idx = 18;
    buf[idx++] = h_str[0]; buf[idx++] = h_str[1]; buf[idx++] = ':';
    buf[idx++] = m_str[0]; buf[idx++] = m_str[1]; buf[idx++] = ':';
    buf[idx++] = s_str[0]; buf[idx++] = s_str[1]; buf[idx] = '\0';

    term_add_line(buf, 0x0000E676);
}

static void term_execute(void) {
    if (input_len == 0) {
        term_add_line("◈ indac://user ❯", prompt_color);
        return;
    }

    // Echo command line with prompt
    char echo_buf[TERM_MAX_COLS];
    term_strcpy(echo_buf, "◈ indac://user ❯ ");
    int idx = 17;
    int j = 0;
    while (input_buf[j] && idx < TERM_MAX_COLS - 1) {
        echo_buf[idx++] = input_buf[j++];
    }
    echo_buf[idx] = '\0';
    term_add_line(echo_buf, prompt_color);

    // Command Dispatch
    if (strcmp(input_buf, "help") == 0) {
        term_add_line("--- AVAILABLE TERMINAL COMMANDS ---", 0x0000E5FF);
        term_add_line("  fetch     - Display OS emblem & system hardware metrics", text_color);
        term_add_line("  calc <op> - Instant arithmetic calculator (e.g. calc 45*12)", text_color);
        term_add_line("  mem       - Physical Memory Manager allocation statistics", text_color);
        term_add_line("  gpu       - VirtIO-GPU hardware accelerator state", text_color);
        term_add_line("  time      - Live CMOS/RTC date & timestamp", text_color);
        term_add_line("  sysinfo   - Kernel architecture & CPU privilege level", text_color);
        term_add_line("  echo <t>  - Print custom text to the console", text_color);
        term_add_line("  theme <t> - Switch theme (cyan | green | amber | purple)", text_color);
        term_add_line("  clear     - Wipe terminal screen buffer", text_color);
        term_add_line("  reboot    - Cold reboot system via 8042 controller", 0x00FF5252);
    }
    else if (strcmp(input_buf, "fetch") == 0 || strcmp(input_buf, "neofetch") == 0 || strcmp(input_buf, "about") == 0) {
        term_cmd_fetch();
    }
    else if (term_strncmp(input_buf, "calc", 4) == 0) {
        term_cmd_calc(input_buf + 4);
    }
    else if (strcmp(input_buf, "mem") == 0 || strcmp(input_buf, "ram") == 0) {
        term_cmd_mem();
    }
    else if (strcmp(input_buf, "gpu") == 0) {
        term_cmd_gpu();
    }
    else if (strcmp(input_buf, "time") == 0 || strcmp(input_buf, "date") == 0) {
        term_cmd_time();
    }
    else if (strcmp(input_buf, "clear") == 0 || strcmp(input_buf, "cls") == 0) {
        term_clear();
        term_print_banner();
        input_len = 0;
        input_buf[0] = '\0';
        return;
    }
    else if (strcmp(input_buf, "sysinfo") == 0) {
        term_add_line("[KERNEL ARCHITECTURE SPECIFICATION]", 0x0000E5FF);
        term_add_line("  Operating Mode : 64-Bit AMD64 Long Mode", text_color);
        term_add_line("  Privilege Level: Ring 0 Kernel Supervisor", 0x0000E676);
        term_add_line("  Paging         : 4-Level Virtual Paging (PML4)", text_color);
        term_add_line("  Interrupts     : APIC Timer Vector 32 + PS/2 IRQ 1/12", text_color);
        term_add_line("  Compositor     : Real-Time Double Buffer 60 FPS", text_color);
    }
    else if (term_strncmp(input_buf, "echo ", 5) == 0) {
        term_add_line(input_buf + 5, 0x00FFFFFF);
    }
    else if (term_strncmp(input_buf, "theme ", 6) == 0) {
        const char* th = input_buf + 6;
        if (strcmp(th, "cyan") == 0) {
            prompt_color = 0x0000E5FF; accent_color = 0x0000B0FF;
            term_add_line("Theme set to Cyber Cyan.", 0x0000E5FF);
        } else if (strcmp(th, "green") == 0 || strcmp(th, "matrix") == 0) {
            prompt_color = 0x0000E676; accent_color = 0x0069F0AE;
            term_add_line("Theme set to Matrix Green.", 0x0000E676);
        } else if (strcmp(th, "amber") == 0 || strcmp(th, "gold") == 0) {
            prompt_color = 0x00FFA726; accent_color = 0x00FFD54F;
            term_add_line("Theme set to Solar Amber.", 0x00FFA726);
        } else if (strcmp(th, "purple") == 0) {
            prompt_color = 0x00E040FB; accent_color = 0x00EA80FC;
            term_add_line("Theme set to Neon Purple.", 0x00E040FB);
        } else {
            term_add_line("Available themes: cyan, green, amber, purple", 0x00FFA726);
        }
    }
    else if (strcmp(input_buf, "reboot") == 0) {
        term_add_line("Rebooting IndacOS...", 0x00FF5252);
        // Pulse 8042 reset line
        uint8_t good = 0x02;
        while (good & 0x02) good = inb(0x64);
        outb(0x64, 0xFE);
    }
    else {
        char err[TERM_MAX_COLS];
        term_strcpy(err, "Command not recognized: '");
        int ei = 24;
        int k = 0;
        while (input_buf[k] && ei < TERM_MAX_COLS - 15) err[ei++] = input_buf[k++];
        err[ei++] = '\''; err[ei++] = '.';
        err[ei] = '\0';
        term_add_line(err, 0x00FF5252);
        term_add_line("Type 'help' to inspect available system commands.", 0x00FFA726);
    }

    input_len = 0;
    input_buf[0] = '\0';
}

void app_term_init(window_t* win) {
    if (win) {
        win->draw = app_term_draw;
        win->click = app_term_click;
        win->keyboard = app_term_keyboard;
    }
    term_clear();
    term_print_banner();
}

void app_term_draw(window_t* win) {
    // 1. Draw Terminal Frame (Frosted Obsidian Acrylic Glass)
    gui_draw_gradient_rounded_rect(win->x, win->y, win->width, win->height, 12, 0x000F121C, 0x0007090F, 240);

    // 2. Terminal HUD Telemetry Bar (Underneath Titlebar)
    int hud_y = win->y + 26;
    gui_draw_gradient_rect(win->x, hud_y, win->width, 20, 0x00171B28, 0x000E111A, 240);
    gui_draw_line(win->x, hud_y + 19, win->x + win->width, hud_y + 19, 0x002A3044);

    gui_draw_text16("◈ INDAC QUANTUM HUD", win->x + 10, hud_y + 2, prompt_color);
    gui_draw_text16("TTY0", win->x + 200, hud_y + 2, 0x00888899);
    gui_draw_text16("x86_64 RING-0", win->x + win->width - 130, hud_y + 2, 0x0000E676);

    // 3. Render Terminal Output Lines
    int content_y = hud_y + 26;
    int line_h = 16;
    int max_visible_lines = (win->height - 76) / line_h;
    if (max_visible_lines < 1) max_visible_lines = 1;

    int start_line = 0;
    if (term_line_count > max_visible_lines) {
        start_line = term_line_count - max_visible_lines;
    }

    int draw_y = content_y;
    for (int i = start_line; i < term_line_count; i++) {
        gui_draw_scaled_text(term_lines[i].text, win->x + 12, draw_y, term_lines[i].color, 1);
        draw_y += line_h;
    }

    // 4. Render Active Input Prompt Line
    char prompt_str[TERM_MAX_COLS + 24];
    term_strcpy(prompt_str, "◈ indac://user ❯ ");
    int pi = 17;
    int k = 0;
    while (input_buf[k] && pi < TERM_MAX_COLS + 20) {
        prompt_str[pi++] = input_buf[k++];
    }
    prompt_str[pi] = '\0';

    gui_draw_scaled_text(prompt_str, win->x + 12, draw_y, prompt_color, 1);

    // 5. Draw Blinking Neon Cursor
    cursor_blink++;
    if ((cursor_blink / 20) % 2 == 0) {
        int cursor_x = win->x + 12 + (pi * 8);
        gui_draw_rect(cursor_x, draw_y, 8, 14, prompt_color);
    }
}

void app_term_click(window_t* win, int x, int y) {
    (void)win; (void)x; (void)y;
}

void app_term_keyboard(window_t* win, char c) {
    (void)win;

    if (c == '\n' || c == '\r') {
        term_execute();
    } else if (c == '\b') {
        if (input_len > 0) {
            input_len--;
            input_buf[input_len] = '\0';
        }
    } else if (c >= 32 && c <= 126) {
        if (input_len < TERM_MAX_COLS - 24) {
            input_buf[input_len++] = c;
            input_buf[input_len] = '\0';
        }
    }
}
