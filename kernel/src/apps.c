#include "apps.h"
#include "gui.h"
#include "wm.h"
#include "pmm.h"
#include "virtio_gpu.h"
#include "gpu.h"
#include <stdbool.h>
#include <stdint.h>
#include <stddef.h>

// ============================================================================
// PURE INTEGER UTILITY HELPERS (No Libc, No Floats, Zero 64-bit Div Libgcc)
// ============================================================================

static int app_strlen(const char* s) {
    int len = 0;
    while (s && s[len]) len++;
    return len;
}

static void app_strcpy(char* dst, const char* src) {
    if (!dst || !src) return;
    int i = 0;
    while (src[i]) {
        dst[i] = src[i];
        i++;
    }
    dst[i] = '\0';
}

static void app_strcat(char* dst, const char* src) {
    if (!dst || !src) return;
    int i = app_strlen(dst);
    int j = 0;
    while (src[j]) {
        dst[i + j] = src[j];
        j++;
    }
    dst[i + j] = '\0';
}

static void app_int_to_str(int32_t val, char* buf) {
    if (val == 0) {
        buf[0] = '0';
        buf[1] = '\0';
        return;
    }

    char temp[16];
    int t_idx = 0;
    int is_neg = 0;
    uint32_t uval;

    if (val < 0) {
        is_neg = 1;
        uval = (uint32_t)(-(val + 1)) + 1; // Safe negation even for INT32_MIN
    } else {
        uval = (uint32_t)val;
    }

    while (uval > 0) {
        temp[t_idx++] = (char)('0' + (uval % 10));
        uval /= 10;
    }

    int b_idx = 0;
    if (is_neg) {
        buf[b_idx++] = '-';
    }
    for (int i = t_idx - 1; i >= 0; i--) {
        buf[b_idx++] = temp[i];
    }
    buf[b_idx] = '\0';
}

static void app_hex_to_str(uint16_t val, char* buf) {
    const char hex_chars[] = "0123456789ABCDEF";
    buf[0] = hex_chars[(val >> 12) & 0xF];
    buf[1] = hex_chars[(val >> 8) & 0xF];
    buf[2] = hex_chars[(val >> 4) & 0xF];
    buf[3] = hex_chars[val & 0xF];
    buf[4] = '\0';
}

static void app_format_commas(int32_t val, char* buf) {
    if (val == 0) {
        buf[0] = '0';
        buf[1] = '\0';
        return;
    }

    char raw[16];
    int raw_len = 0;
    int is_neg = 0;
    uint32_t uval;

    if (val < 0) {
        is_neg = 1;
        uval = (uint32_t)(-(val + 1)) + 1;
    } else {
        uval = (uint32_t)val;
    }

    while (uval > 0) {
        raw[raw_len++] = (char)('0' + (uval % 10));
        uval /= 10;
    }

    char out[32];
    int out_len = 0;
    for (int i = 0; i < raw_len; i++) {
        if (i > 0 && (i % 3) == 0) {
            out[out_len++] = ',';
        }
        out[out_len++] = raw[i];
    }

    int b_idx = 0;
    if (is_neg) {
        buf[b_idx++] = '-';
    }
    for (int i = out_len - 1; i >= 0; i--) {
        buf[b_idx++] = out[i];
    }
    buf[b_idx] = '\0';
}


// ============================================================================
// 1. CALCULATOR APP (Pure Integer Math, Interactive State Machine, Glassmorphism)
// ============================================================================

static int32_t calc_current_val = 0;
static int32_t calc_accum_val = 0;
static char    calc_pending_op = 0;     // '+', '-', '*', '/', '%'
static int     calc_has_input = 0;      // 1 = currently entering digits
static int     calc_is_error = 0;       // 1 = error state
static char    calc_err_msg[20] = "ERR: DIV/0";
static char    calc_history[48] = "";

static const char* calc_matrix[5][4] = {
    {"C",   "+/-", "%", "/"},
    {"7",   "8",   "9", "*"},
    {"4",   "5",   "6", "-"},
    {"1",   "2",   "3", "+"},
    {"DEL", "0",   "00", "="}
};

static void calc_execute_op(void) {
    if (calc_pending_op == '+') {
        calc_accum_val = calc_accum_val + calc_current_val;
    } else if (calc_pending_op == '-') {
        calc_accum_val = calc_accum_val - calc_current_val;
    } else if (calc_pending_op == '*') {
        calc_accum_val = calc_accum_val * calc_current_val;
    } else if (calc_pending_op == '/') {
        if (calc_current_val == 0) {
            calc_is_error = 1;
            app_strcpy(calc_err_msg, "ERR: DIV/0");
            return;
        }
        // Protect INT32_MIN / -1 overflow CPU trap
        if (calc_accum_val == (int32_t)0x80000000 && calc_current_val == -1) {
            calc_accum_val = 0x7FFFFFFF;
        } else {
            calc_accum_val = calc_accum_val / calc_current_val;
        }
    } else if (calc_pending_op == '%') {
        if (calc_current_val == 0) {
            calc_is_error = 1;
            app_strcpy(calc_err_msg, "ERR: DIV/0");
            return;
        }
        if (calc_accum_val == (int32_t)0x80000000 && calc_current_val == -1) {
            calc_accum_val = 0;
        } else {
            calc_accum_val = calc_accum_val % calc_current_val;
        }
    }
    calc_current_val = calc_accum_val;
}

static void calc_press_key(const char* key) {
    if (!key) return;

    if (key[0] == 'C' && key[1] == '\0') {
        calc_current_val = 0;
        calc_accum_val = 0;
        calc_pending_op = 0;
        calc_has_input = 0;
        calc_is_error = 0;
        calc_history[0] = '\0';
        return;
    }

    if (calc_is_error) {
        // Reset state upon next key
        calc_current_val = 0;
        calc_accum_val = 0;
        calc_pending_op = 0;
        calc_has_input = 0;
        calc_is_error = 0;
        calc_history[0] = '\0';
    }

    if (key[0] == '+' && key[1] == '/' && key[2] == '-') {
        // Negate sign
        calc_current_val = -calc_current_val;
        return;
    }

    if (key[0] == 'D' && key[1] == 'E' && key[2] == 'L') {
        // Backspace
        if (calc_has_input) {
            calc_current_val /= 10;
            if (calc_current_val == 0) {
                calc_has_input = 0;
            }
        }
        return;
    }

    // Digits '0' to '9'
    if (key[0] >= '0' && key[0] <= '9' && key[1] == '\0') {
        int d = key[0] - '0';
        if (!calc_has_input) {
            calc_current_val = d;
            calc_has_input = 1;
        } else {
            // Prevent 32-bit overflow
            if (calc_current_val < 100000000 && calc_current_val > -100000000) {
                if (calc_current_val >= 0) {
                    calc_current_val = calc_current_val * 10 + d;
                } else {
                    calc_current_val = calc_current_val * 10 - d;
                }
            }
        }
        return;
    }

    // Double Zero '00'
    if (key[0] == '0' && key[1] == '0' && key[2] == '\0') {
        if (calc_has_input && calc_current_val != 0) {
            if (calc_current_val < 10000000 && calc_current_val > -10000000) {
                calc_current_val = calc_current_val * 100;
            }
        }
        return;
    }

    // Binary Operators '+', '-', '*', '/', '%'
    if ((key[0] == '+' || key[0] == '-' || key[0] == '*' || key[0] == '/' || key[0] == '%') && key[1] == '\0') {
        if (calc_pending_op != 0 && calc_has_input) {
            calc_execute_op();
            if (calc_is_error) return;
        } else if (calc_pending_op == 0) {
            calc_accum_val = calc_current_val;
        }

        calc_pending_op = key[0];
        calc_has_input = 0;

        char num_buf[32];
        app_format_commas(calc_accum_val, num_buf);
        app_strcpy(calc_history, num_buf);
        char op_s[4] = {' ', calc_pending_op, ' ', '\0'};
        app_strcat(calc_history, op_s);
        return;
    }

    // Equals '='
    if (key[0] == '=' && key[1] == '\0') {
        if (calc_pending_op != 0) {
            char a_buf[32], b_buf[32];
            app_format_commas(calc_accum_val, a_buf);
            app_format_commas(calc_current_val, b_buf);

            char op_char = calc_pending_op;
            calc_execute_op();
            if (calc_is_error) return;

            app_strcpy(calc_history, a_buf);
            char op_s[4] = {' ', op_char, ' ', '\0'};
            app_strcat(calc_history, op_s);
            app_strcat(calc_history, b_buf);
            app_strcat(calc_history, " =");

            calc_pending_op = 0;
            calc_has_input = 0;
        }
        return;
    }
}

void app_calc_init(window_t* win) {
    if (!win) return;
    win->draw = app_calc_draw;
    win->click = app_calc_click;
    win->keyboard = app_calc_keyboard;
}

void app_calc_draw(window_t* win) {
    if (!win) return;

    // 1. Sleek Modern Fluent Dark Window Body
    gui_draw_gradient_rounded_rect(win->x, win->y, win->width, win->height, 12, 0x001E2230, 0x00121520, 255);
    gui_draw_line(win->x + 12, win->y, win->x + win->width - 12, win->y, 0x003A4560);

    // 2. High-Tech Glass Display Area
    int disp_x = win->x + 18;
    int disp_y = win->y + 14;
    int disp_w = win->width - 36;
    int disp_h = 76;

    gui_draw_gradient_rounded_rect(disp_x, disp_y, disp_w, disp_h, 10, 0x000A0D16, 0x00131826, 255);
    gui_draw_rounded_rect(disp_x - 1, disp_y - 1, disp_w + 2, disp_h + 2, 10, 0x0000E5FF, 60);

    // Formula / History Readout (Cyan / Slate accent)
    if (calc_history[0] != '\0') {
        int hist_tw = gui_text16_width(calc_history);
        int hist_x = disp_x + disp_w - 14 - hist_tw;
        if (hist_x < disp_x + 10) hist_x = disp_x + 10;
        gui_draw_text16(calc_history, hist_x, disp_y + 10, 0x0000E5FF);
    } else {
        gui_draw_text16("STANDARD", disp_x + 14, disp_y + 10, 0x00556677);
    }

    // Glowing Number Readout or Error Message (Large Crisp Text)
    if (calc_is_error) {
        int err_tw = gui_text16_width(calc_err_msg);
        int err_x = disp_x + disp_w - 16 - err_tw;
        if (err_x < disp_x + 10) err_x = disp_x + 10;
        gui_draw_text16_scaled(calc_err_msg, err_x, disp_y + 36, 0x00FF4566, 1);
    } else {
        char val_str[32];
        app_format_commas(calc_current_val, val_str);
        int v_tw = gui_text16_width(val_str);
        int v_x = disp_x + disp_w - 16 - v_tw;
        if (v_x < disp_x + 10) v_x = disp_x + 10;
        gui_draw_text16(val_str, v_x, disp_y + 36, 0x00FFFFFF);
    }

    // 3. 4x5 Modern Fluent Button Matrix
    int btn_w = 64;
    int btn_h = 44;
    int pad_x = 12;
    int pad_y = 10;
    int start_x = win->x + 24;
    int start_y = win->y + 104;

    for (int r = 0; r < 5; r++) {
        for (int c = 0; c < 4; c++) {
            int bx = start_x + (c * (btn_w + pad_x));
            int by = start_y + (r * (btn_h + pad_y));
            const char* label = calc_matrix[r][c];

            uint32_t c_top, c_bot, text_col;

            if (r == 4 && c == 3) {
                // Equals button: Modern Vibrant Blue / Indigo Accent
                c_top = 0x000078D4;
                c_bot = 0x00005A9E;
                text_col = 0x00FFFFFF;
            } else if (c == 3) {
                // Right Operator Column: Modern Deep Slate
                c_top = 0x002B3346;
                c_bot = 0x001B202D;
                text_col = 0x0000E5FF;
            } else if (r == 0 && c == 0) {
                // Clear 'C': Crimson Tint
                c_top = 0x004A1B24;
                c_bot = 0x002E0F16;
                text_col = 0x00FF6B6B;
            } else if (r == 4 && c == 0) {
                // DEL: Amber Tint
                c_top = 0x003D2A18;
                c_bot = 0x0025180C;
                text_col = 0x00FFA726;
            } else if (r == 0) {
                // Top row utilities: Subtle Glass
                c_top = 0x002D3447;
                c_bot = 0x001F2432;
                text_col = 0x00D0DBE5;
            } else {
                // Number Digits: Clean Modern Slate Card
                c_top = 0x00252B3B;
                c_bot = 0x00181C27;
                text_col = 0x00FFFFFF;
            }

            // Draw button body with subtle highlight rim
            gui_draw_gradient_rounded_rect(bx, by, btn_w, btn_h, 8, c_top, c_bot, 255);
            gui_draw_line(bx + 4, by, bx + btn_w - 4, by, 0x00455570);

            // Centered button label with font16
            int tw = gui_text16_width(label);
            int tx = bx + (btn_w / 2) - (tw / 2);
            int ty = by + (btn_h / 2) - 8;
            gui_draw_text16(label, tx, ty, text_col);
        }
    }
}

void app_calc_click(window_t* win, int local_x, int local_y) {
    (void)win;
    int btn_w = 64;
    int btn_h = 44;
    int pad_x = 12;
    int pad_y = 10;
    int start_x = 24;
    int start_y = 102;

    int rel_x = local_x - start_x;
    int rel_y = local_y - start_y;

    if (rel_x >= 0 && rel_y >= 0) {
        int col = rel_x / (btn_w + pad_x);
        int col_rem = rel_x % (btn_w + pad_x);
        int row = rel_y / (btn_h + pad_y);
        int row_rem = rel_y % (btn_h + pad_y);

        if (col >= 0 && col < 4 && row >= 0 && row < 5 && col_rem < btn_w && row_rem < btn_h) {
            calc_press_key(calc_matrix[row][col]);
        }
    }
}

void app_calc_keyboard(window_t* win, char c) {
    (void)win;

    if (c >= '0' && c <= '9') {
        char s[2] = {c, '\0'};
        calc_press_key(s);
    } else if (c == '+' || c == '-' || c == '*' || c == '/' || c == '%') {
        char s[2] = {c, '\0'};
        calc_press_key(s);
    } else if (c == '=' || c == '\n' || c == '\r') {
        calc_press_key("=");
    } else if (c == '\b' || c == 127) {
        calc_press_key("DEL");
    } else if (c == 'c' || c == 'C' || c == 27) { // 27 = ESC
        calc_press_key("C");
    } else if (c == 's' || c == 'S' || c == '_') {
        calc_press_key("+/-");
    }
}


// ============================================================================
// 2. SYSTEM SETTINGS APP (macOS / Windows 11 Hybrid Settings Pane)
// ============================================================================

static int settings_tab = 0;        // 0: System, 1: Personalization, 2: Display, 3: About
static int settings_dark_mode = 1;  // 1 = Dark Mode ON
static int settings_theme_idx = 0;  // 0: Cyber Neon, 1: Deep Slate, 2: Sunset Amber, 3: Mint Emerald
static int settings_animations = 1; // 1 = Spring Physics ON

static const char* settings_tabs[4] = {
    "System",
    "Personalize",
    "Display",
    "About"
};

void app_settings_init(window_t* win) {
    if (!win) return;
    win->draw = app_settings_draw;
    win->click = app_settings_click;
    win->keyboard = NULL;
}

void app_settings_draw(window_t* win) {
    if (!win) return;

    // 1. Overall Acrylic Window Canvas
    gui_draw_gradient_rounded_rect(win->x, win->y, win->width, win->height, 12, 0x00131622, 0x000A0C14, 250);

    // 2. Left Sidebar Pane (w = 140)
    int sb_w = 140;
    gui_draw_gradient_rect(win->x, win->y, sb_w, win->height, 0x000F121C, 0x00080A12, 240);
    gui_draw_line(win->x + sb_w, win->y, win->x + sb_w, win->y + win->height, 0x00242A3D);

    gui_draw_text16("SETTINGS", win->x + 18, win->y + 16, 0x0000E5FF);

    for (int i = 0; i < 4; i++) {
        int tab_y = win->y + 44 + (i * 42);
        int is_sel = (settings_tab == i);

        if (is_sel) {
            gui_draw_rounded_rect(win->x + 8, tab_y, sb_w - 16, 34, 8, 0x0000E5FF, 45);
            gui_draw_rect(win->x + 8, tab_y + 6, 3, 22, 0x0000E5FF);
            gui_draw_text16(settings_tabs[i], win->x + 24, tab_y + 10, 0x00FFFFFF);
        } else {
            gui_draw_text16(settings_tabs[i], win->x + 24, tab_y + 10, 0x008899AA);
        }
    }

    // 3. Right Content Pane (x = win->x + 140, w = win->width - 140)
    int cx = win->x + sb_w + 18;
    int cy = win->y + 16;
    int cw = win->width - sb_w - 36;

    if (settings_tab == 0) {
        // --- TAB 0: SYSTEM ---
        gui_draw_text16("SYSTEM OVERVIEW", cx, cy, 0x00FFFFFF);
        gui_draw_line(cx, cy + 24, cx + cw, cy + 24, 0x00283046);

        // Physical RAM Telemetry Card
        int card1_y = cy + 34;
        gui_draw_gradient_rounded_rect(cx, card1_y, cw, 96, 10, 0x00171C2B, 0x000F131E, 230);
        gui_draw_text16("Physical Memory (PMM)", cx + 14, card1_y + 10, 0x0000E5FF);

        uint32_t total_mb = (uint32_t)(pmm_get_total_memory() >> 20);
        uint32_t free_mb  = (uint32_t)(pmm_get_free_memory() >> 20);
        uint32_t used_mb  = (total_mb >= free_mb) ? (total_mb - free_mb) : 0;

        char buf[64], s_used[16], s_tot[16], s_free[16];
        app_int_to_str((int32_t)used_mb, s_used);
        app_int_to_str((int32_t)total_mb, s_tot);
        app_int_to_str((int32_t)free_mb, s_free);

        app_strcpy(buf, "Memory: ");
        app_strcat(buf, s_used);
        app_strcat(buf, " MB / ");
        app_strcat(buf, s_tot);
        app_strcat(buf, " MB (");
        app_strcat(buf, s_free);
        app_strcat(buf, " MB Free)");
        gui_draw_text16(buf, cx + 14, card1_y + 32, 0x00DDDDDD);

        // RAM Usage Progress Bar
        int bar_w = cw - 28;
        int bar_h = 10;
        int bar_y = card1_y + 56;
        gui_draw_rounded_rect(cx + 14, bar_y, bar_w, bar_h, 5, 0x002B334C, 255);
        if (total_mb > 0) {
            uint32_t num = used_mb * (uint32_t)bar_w;
            int fill_w = (int)(num / total_mb);
            if (fill_w < 6) fill_w = 6;
            if (fill_w > bar_w) fill_w = bar_w;
            gui_draw_gradient_rounded_rect(cx + 14, bar_y, fill_w, bar_h, 5, 0x0000E5FF, 0x000088CC, 255);
        }

        gui_draw_text16("High-Performance 4KB Paged Bitmap Allocator", cx + 14, card1_y + 74, 0x00778899);

        // Kernel Ring 0 & Timers Card
        int card2_y = card1_y + 108;
        gui_draw_gradient_rounded_rect(cx, card2_y, cw, 88, 10, 0x00171C2B, 0x000F131E, 230);
        gui_draw_text16("Kernel Execution Architecture", cx + 14, card2_y + 10, 0x0000E676);
        gui_draw_text16("CPU Level: Intel/AMD x86_64 Long Mode (Ring-0)", cx + 14, card2_y + 32, 0x00CCD8E8);
        gui_draw_text16("Interrupts: Dual IO-APIC & LAPIC Vector 0x20", cx + 14, card2_y + 48, 0x00CCD8E8);
        gui_draw_text16("APIC Timer: High-Resolution Periodic @ 100 Hz", cx + 14, card2_y + 64, 0x0088AACC);

    } else if (settings_tab == 1) {
        // --- TAB 1: PERSONALIZATION ---
        gui_draw_text16("PERSONALIZATION", cx, cy, 0x00FFFFFF);
        gui_draw_line(cx, cy + 24, cx + cw, cy + 24, 0x00283046);

        // Dark Mode Toggle Row
        int row1_y = cy + 38;
        gui_draw_text16("Obsidian Dark Mode", cx, row1_y + 4, 0x00FFFFFF);
        gui_draw_text16("System-wide frosted glass acrylic theme", cx, row1_y + 20, 0x00778899);

        int sw_x = cx + cw - 52;
        int sw_y = row1_y + 4;
        if (settings_dark_mode) {
            gui_draw_rounded_rect(sw_x, sw_y, 46, 22, 11, 0x0000C853, 255);
            gui_draw_circle(sw_x + 35, sw_y + 11, 8, 0x00FFFFFF);
        } else {
            gui_draw_rounded_rect(sw_x, sw_y, 46, 22, 11, 0x00333848, 255);
            gui_draw_circle(sw_x + 11, sw_y + 11, 8, 0x008899AA);
        }

        gui_draw_line(cx, row1_y + 44, cx + cw, row1_y + 44, 0x00222738);

        // Theme Palettes
        int row2_y = row1_y + 54;
        gui_draw_text16("Accent Color Palette", cx, row2_y, 0x00FFFFFF);

        uint32_t themes[4] = {0x0000E5FF, 0x008899AA, 0x00FF9933, 0x0000E676};
        const char* theme_names[4] = {"Cyber", "Slate", "Sunset", "Mint"};

        for (int t = 0; t < 4; t++) {
            int tx = cx + (t * 78);
            int ty = row2_y + 24;

            if (settings_theme_idx == t) {
                gui_draw_rounded_rect(tx - 4, ty - 4, 68, 48, 8, themes[t], 40);
                gui_draw_circle(tx + 14, ty + 14, 11, 0x00FFFFFF);
            }
            gui_draw_circle(tx + 14, ty + 14, 9, themes[t]);
            gui_draw_text16(theme_names[t], tx + 30, ty + 10, (settings_theme_idx == t) ? 0x00FFFFFF : 0x008899AA);
        }

        gui_draw_line(cx, row2_y + 80, cx + cw, row2_y + 80, 0x00222738);

        // Spring Physics Animations Toggle
        int row3_y = row2_y + 90;
        gui_draw_text16("Spring Physics Windows", cx, row3_y + 4, 0x00FFFFFF);
        gui_draw_text16("Pure integer spring elasticity interpolation", cx, row3_y + 20, 0x00778899);

        int sw2_x = cx + cw - 52;
        int sw2_y = row3_y + 4;
        if (settings_animations) {
            gui_draw_rounded_rect(sw2_x, sw2_y, 46, 22, 11, 0x0000E5FF, 255);
            gui_draw_circle(sw2_x + 35, sw2_y + 11, 8, 0x00FFFFFF);
        } else {
            gui_draw_rounded_rect(sw2_x, sw2_y, 46, 22, 11, 0x00333848, 255);
            gui_draw_circle(sw2_x + 11, sw2_y + 11, 8, 0x008899AA);
        }

    } else if (settings_tab == 2) {
        // --- TAB 2: DISPLAY ---
        gui_draw_text16("DISPLAY TELEMETRY", cx, cy, 0x00FFFFFF);
        gui_draw_line(cx, cy + 24, cx + cw, cy + 24, 0x00283046);

        // Resolution & Framebuffer Card
        int card_y = cy + 34;
        gui_draw_gradient_rounded_rect(cx, card_y, cw, 80, 10, 0x00171C2B, 0x000F131E, 230);
        gui_draw_text16("Display Resolution & Buffer", cx + 14, card_y + 10, 0x0000E5FF);

        char res_buf[48];
        char w_str[10], h_str[10];
        app_int_to_str(gui_get_width(), w_str);
        app_int_to_str(gui_get_height(), h_str);
        app_strcpy(res_buf, "Canvas: ");
        app_strcat(res_buf, w_str);
        app_strcat(res_buf, " x ");
        app_strcat(res_buf, h_str);
        app_strcat(res_buf, " px @ 32bpp ARGB8888");
        gui_draw_text16(res_buf, cx + 14, card_y + 32, 0x00CCD8E8);
        gui_draw_text16("Refresh Rate: 60.0 Hz (Smooth V-Sync Double Buffered)", cx + 14, card_y + 50, 0x0000E676);

        // GPU Acceleration Card
        int gpu_y = card_y + 92;
        gui_draw_gradient_rounded_rect(cx, gpu_y, cw, 126, 10, 0x00171C2B, 0x000F131E, 230);
        gui_draw_text16("Graphics Adapter & Hardware Driver", cx + 14, gpu_y + 10, 0x00FF9933);

        const gpu_device_info_t* gpu_info = gpu_get_info();
        if (gpu_info) {
            char dev_line[96];
            char v_buf[8], d_buf[8];
            app_hex_to_str(gpu_info->vendor_id, v_buf);
            app_hex_to_str(gpu_info->device_id, d_buf);

            app_strcpy(dev_line, "Device: ");
            app_strcat(dev_line, gpu_info->name);
            if (gpu_info->vendor_id != 0) {
                app_strcat(dev_line, " (0x");
                app_strcat(dev_line, v_buf);
                app_strcat(dev_line, ":0x");
                app_strcat(dev_line, d_buf);
                app_strcat(dev_line, ")");
            }
            gui_draw_text16(dev_line, cx + 14, gpu_y + 30, 0x0000E5FF);

            char vram_line[96];
            app_strcpy(vram_line, "VRAM: ");
            app_strcat(vram_line, gpu_info->vram_str);
            app_strcat(vram_line, " | Interface: ");
            app_strcat(vram_line, gpu_info->pcie_link_str);
            gui_draw_text16(vram_line, cx + 14, gpu_y + 48, 0x00CCD8E8);

            char mode_line[96];
            app_strcpy(mode_line, "Mode: ");
            app_strcat(mode_line, gpu_info->accel_mode);
            gui_draw_text16(mode_line, cx + 14, gpu_y + 66, 0x00FFFFFF);

            if (gpu_info->hardware_accel) {
                gui_draw_rounded_rect(cx + 14, gpu_y + 88, 160, 22, 5, 0x0000E676, 50);
                gui_draw_text16("HARDWARE ACCELERATED", cx + 22, gpu_y + 92, 0x0000E676);
            } else {
                gui_draw_rounded_rect(cx + 14, gpu_y + 88, 140, 22, 5, 0x00FFA726, 50);
                gui_draw_text16("SOFTWARE RENDERED", cx + 20, gpu_y + 92, 0x00FFA726);
            }
        }

    } else if (settings_tab == 3) {
        // --- TAB 3: ABOUT ---
        gui_draw_text16("ABOUT INDACOS", cx, cy, 0x00FFFFFF);
        gui_draw_line(cx, cy + 24, cx + cw, cy + 24, 0x00283046);

        int about_y = cy + 34;
        gui_draw_gradient_rounded_rect(cx, about_y, cw, 180, 10, 0x00171C2B, 0x000F131E, 230);

        gui_draw_text16("IndacOS Next-Gen 2026", cx + 14, about_y + 12, 0x0000E5FF);
        gui_draw_text16("Version: 1.4.0 Trail Release (x86_64)", cx + 14, about_y + 38, 0x00FFFFFF);
        gui_draw_text16("Lead Architect: Diwakar", cx + 14, about_y + 58, 0x0000E676);
        gui_draw_text16("Architecture: Pure Freestanding C Kernel", cx + 14, about_y + 78, 0x00CCD8E8);
        gui_draw_text16("Arithmetic: Pure Integer Math (Zero Floats/SSE)", cx + 14, about_y + 98, 0x00CCD8E8);
        gui_draw_text16("Window Compositor: Indac Glassmorphism Engine", cx + 14, about_y + 118, 0x0088AACC);

        gui_draw_rounded_rect(cx + 14, about_y + 146, 260, 24, 6, 0x0000E5FF, 40);
        gui_draw_text16("(C) 2026 DIWAKAR STAR. SOVEREIGN OS. ~everything for the country", cx + 20, about_y + 152, 0x0000E5FF);
    }
}

void app_settings_click(window_t* win, int local_x, int local_y) {
    (void)win;

    // Check sidebar tabs click
    if (local_x < 140) {
        int tab_idx = (local_y - 44) / 42;
        if (tab_idx >= 0 && tab_idx < 4) {
            settings_tab = tab_idx;
        }
        return;
    }

    // Check right pane interactions
    int cw = win->width - 140 - 36;
    int cx = 140 + 18;

    if (settings_tab == 1) {
        // Personalization Tab clicks
        int row1_y = 16 + 38;
        int sw_x = cx + cw - 52;
        int sw_y = row1_y + 4;
        if (local_x >= sw_x && local_x <= sw_x + 46 && local_y >= sw_y && local_y <= sw_y + 22) {
            settings_dark_mode = !settings_dark_mode;
            return;
        }

        // Accent theme palette
        int row2_y = row1_y + 54;
        for (int t = 0; t < 4; t++) {
            int tx = cx + (t * 78);
            int ty = row2_y + 24;
            if (local_x >= tx && local_x <= tx + 64 && local_y >= ty && local_y <= ty + 36) {
                settings_theme_idx = t;
                return;
            }
        }

        // Spring animations switch
        int row3_y = row2_y + 90;
        int sw2_x = cx + cw - 52;
        int sw2_y = row3_y + 4;
        if (local_x >= sw2_x && local_x <= sw2_x + 46 && local_y >= sw2_y && local_y <= sw2_y + 22) {
            settings_animations = !settings_animations;
            return;
        }
    }
}


// ============================================================================
// 3. INDAC HUB / FILE EXPLORER (Breadcrumbs, Categories, File Grid, Preview)
// ============================================================================

typedef struct {
    const char* badge;
    uint32_t    badge_color;
    const char* name;
    int         size_kb;
    const char* status;
    uint32_t    status_color;
    int         category; // 1: Media, 2: Executables, 3: Config
    const char* type_desc;
    const char* perms;
} hub_file_t;

static const hub_file_t hub_file_db[] = {
    {"BMP", 0x00FF9933, "wall.bmp",     1920, "Loaded",      0x0000E676, 1, "Limine Hi-Res Wallpaper Bitmap", "rw-r--r--"},
    {"BMP", 0x00FF9933, "avatar.bmp",   64,   "Ready",       0x0000E5FF, 1, "User Profile Avatar",           "rw-r--r--"},
    {"ELF", 0x0000E5FF, "test_app.elf", 32,   "Executable",  0x0000E676, 2, "x86_64 User Application",       "-rwxr-xr-x"},
    {"ELF", 0x0000E5FF, "shell.elf",    48,   "Executable",  0x0000E676, 2, "Indac Command Shell",          "-rwxr-xr-x"},
    {"CFG", 0x00E040FB, "limine.cfg",   4,    "Bootloader",  0x00FFA726, 3, "Limine Bootloader Config",     "rw-r--r--"},
    {"CFG", 0x00E040FB, "system.cfg",   2,    "Active",      0x0000E676, 3, "IndacOS Kernel Registry",       "rw-r--r--"},
    {"BIN", 0x00FF5252, "kernel.bin",   512,  "Ring-0 Core", 0x0000E5FF, 2, "IndacOS Kernel Binary",         "-rwxr-xr-x"},
    {"FNT", 0x0029B6F6, "font8x8.bin",  2,    "Glyph ROM",   0x00FFA726, 1, "VGA Hardware Font Matrix",      "r--r--r--"}
};
#define HUB_TOTAL_FILES 8

static int hub_cat_idx = 0;      // 0: All, 1: Media, 2: Executables, 3: Config
static int hub_selected_row = 0; // Index in currently filtered list
static int hub_action_status = 0;// 1 if Inspect/Open clicked

static const char* hub_categories[4] = {"All Files", "Media", "Executables", "Config"};

static int hub_filter_files(int cat, int out_indices[HUB_TOTAL_FILES]) {
    int count = 0;
    for (int i = 0; i < HUB_TOTAL_FILES; i++) {
        if (cat == 0 || hub_file_db[i].category == cat) {
            out_indices[count++] = i;
        }
    }
    return count;
}

void app_hub_init(window_t* win) {
    if (!win) return;
    win->draw = app_hub_draw;
    win->click = app_hub_click;
    win->keyboard = NULL;
}

void app_hub_draw(window_t* win) {
    if (!win) return;

    // 1. Window Body Acrylic Background
    gui_draw_gradient_rounded_rect(win->x, win->y, win->width, win->height, 12, 0x00131622, 0x00090B12, 250);

    // 2. Breadcrumb Navigation Bar (Top, h = 32)
    gui_draw_gradient_rect(win->x, win->y, win->width, 32, 0x00191D2C, 0x00111420, 245);
    gui_draw_line(win->x, win->y + 31, win->x + win->width, win->y + 31, 0x00283048);

    gui_draw_text16("indac://system/assets/", win->x + 14, win->y + 9, 0x00778899);
    const char* sub_dir = "all/";
    if (hub_cat_idx == 1) sub_dir = "media/";
    else if (hub_cat_idx == 2) sub_dir = "bin/";
    else if (hub_cat_idx == 3) sub_dir = "config/";
    int pfx_w = gui_text16_width("indac://system/assets/");
    gui_draw_text16(sub_dir, win->x + 14 + pfx_w, win->y + 9, 0x0000E5FF);

    // 3. Left Category Sidebar (w = 110, h = 246)
    int sb_w = 110;
    gui_draw_gradient_rect(win->x, win->y + 32, sb_w, 246, 0x000F121C, 0x00090B14, 240);
    gui_draw_line(win->x + sb_w, win->y + 32, win->x + sb_w, win->y + 278, 0x00242A3D);

    for (int i = 0; i < 4; i++) {
        int cat_y = win->y + 40 + (i * 36);
        int is_sel = (hub_cat_idx == i);

        if (is_sel) {
            gui_draw_rounded_rect(win->x + 6, cat_y, sb_w - 12, 28, 6, 0x0000E5FF, 40);
            gui_draw_rect(win->x + 6, cat_y + 4, 3, 20, 0x0000E5FF);
            gui_draw_text16(hub_categories[i], win->x + 16, cat_y + 8, 0x00FFFFFF);
        } else {
            gui_draw_text16(hub_categories[i], win->x + 16, cat_y + 8, 0x008899AA);
        }
    }

    // 4. Main Files Listing Area
    int filtered[HUB_TOTAL_FILES];
    int count = hub_filter_files(hub_cat_idx, filtered);
    if (hub_selected_row >= count) hub_selected_row = (count > 0) ? (count - 1) : 0;

    int list_x = win->x + sb_w + 10;
    int list_y = win->y + 38;

    // Header Row
    gui_draw_text16("TYPE", list_x + 6, list_y, 0x00667788);
    gui_draw_text16("NAME", list_x + 56, list_y, 0x00667788);
    gui_draw_text16("SIZE", list_x + 180, list_y, 0x00667788);
    gui_draw_text16("STATUS", list_x + 258, list_y, 0x00667788);
    gui_draw_line(list_x, list_y + 18, win->x + win->width - 10, list_y + 18, 0x00242A3D);

    // File Rows
    int row_start_y = list_y + 24;
    int row_h = 28;

    for (int r = 0; r < count && r < 7; r++) {
        int ry = row_start_y + (r * row_h);
        int f_idx = filtered[r];
        const hub_file_t* file = &hub_file_db[f_idx];
        int is_selected = (hub_selected_row == r);

        if (is_selected) {
            gui_draw_gradient_rounded_rect(list_x, ry, win->width - sb_w - 20, 26, 6, 0x001B3448, 0x00102230, 240);
            gui_draw_rect(list_x, ry + 2, 3, 22, 0x0000E5FF);
        } else if (r % 2 == 1) {
            gui_draw_rect(list_x, ry, win->width - sb_w - 20, 26, 0x00101320);
        }

        // Badge Icon
        gui_draw_rounded_rect(list_x + 6, ry + 3, 38, 20, 4, file->badge_color, 45);
        gui_draw_text16(file->badge, list_x + 10, ry + 5, file->badge_color);

        // Name
        uint32_t name_col = is_selected ? 0x00FFFFFF : 0x00CCD8E8;
        gui_draw_text16(file->name, list_x + 56, ry + 5, name_col);

        // Size in KB
        char s_buf[16];
        app_int_to_str(file->size_kb, s_buf);
        app_strcat(s_buf, " KB");
        gui_draw_text16(s_buf, list_x + 180, ry + 5, 0x008899AA);

        // Status
        gui_draw_text16(file->status, list_x + 258, ry + 5, file->status_color);
    }

    // 5. Preview & Details Footer Pane (Bottom, h = 72)
    int foot_y = win->y + 278;
    gui_draw_line(win->x, foot_y, win->x + win->width, foot_y, 0x002A324C);
    gui_draw_gradient_rect(win->x, foot_y + 1, win->width, 71, 0x00161A28, 0x000C0E18, 255);

    if (count > 0 && hub_selected_row < count) {
        int sel_idx = filtered[hub_selected_row];
        const hub_file_t* sf = &hub_file_db[sel_idx];

        // Line 1: Badge + Name + Type Description
        gui_draw_rounded_rect(win->x + 14, foot_y + 10, 36, 20, 4, sf->badge_color, 50);
        gui_draw_text16(sf->badge, win->x + 18, foot_y + 12, sf->badge_color);
        gui_draw_text16(sf->name, win->x + 58, foot_y + 12, 0x00FFFFFF);
        gui_draw_text16(sf->type_desc, win->x + 180, foot_y + 12, 0x0088AACC);

        // Line 2: Path, Permissions & Size
        char d_buf[96], kb_buf[16];
        app_int_to_str(sf->size_kb, kb_buf);
        app_strcpy(d_buf, "URI: indac://sys/assets/");
        app_strcat(d_buf, sf->name);
        app_strcat(d_buf, " | Perms: ");
        app_strcat(d_buf, sf->perms);
        app_strcat(d_buf, " | Size: ");
        app_strcat(d_buf, kb_buf);
        app_strcat(d_buf, " KB");
        gui_draw_text16(d_buf, win->x + 14, foot_y + 36, 0x00778899);

        // Action Button: [Inspect / Run]
        int btn_x = win->x + win->width - 120;
        int btn_y = foot_y + 18;
        if (hub_action_status) {
            gui_draw_gradient_rounded_rect(btn_x, btn_y, 106, 28, 6, 0x00008850, 0x00005530, 240);
            gui_draw_text16("INSPECTED", btn_x + 14, btn_y + 8, 0x0000E676);
        } else {
            gui_draw_gradient_rounded_rect(btn_x, btn_y, 106, 28, 6, 0x001B4B64, 0x000D2A38, 240);
            gui_draw_text16("Inspect", btn_x + 28, btn_y + 8, 0x0000E5FF);
        }
    }
}

void app_hub_click(window_t* win, int local_x, int local_y) {
    (void)win;

    // 1. Sidebar Category Clicks
    if (local_x < 110 && local_y >= 32 && local_y <= 278) {
        int cat = (local_y - 40) / 36;
        if (cat >= 0 && cat < 4) {
            hub_cat_idx = cat;
            hub_selected_row = 0;
            hub_action_status = 0;
        }
        return;
    }

    // 2. File Row Clicks
    int sb_w = 110;
    int list_y = 38;
    int row_start_y = list_y + 22;
    int row_h = 26;

    if (local_x >= sb_w && local_y >= row_start_y && local_y <= row_start_y + (7 * row_h)) {
        int r = (local_y - row_start_y) / row_h;
        int filtered[HUB_TOTAL_FILES];
        int count = hub_filter_files(hub_cat_idx, filtered);
        if (r >= 0 && r < count) {
            hub_selected_row = r;
            hub_action_status = 0;
        }
        return;
    }

    // 3. Inspect Button Click
    int foot_y = 278;
    int btn_x = win->width - 120;
    int btn_y = foot_y + 18;
    if (local_x >= btn_x && local_x <= btn_x + 106 && local_y >= btn_y && local_y <= btn_y + 28) {
        hub_action_status = !hub_action_status;
    }
}
