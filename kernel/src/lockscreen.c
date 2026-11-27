#include "lockscreen.h"
#include "gui.h"
#include "bmp.h"
#include "fat32.h"
#include "string.h"
#include "wm.h"
#include "rtc.h"
#include "font16.h"

int lockscreen_active = 0;
static char password_buffer[32];
static int password_len = 0;

static void* wallpaper_data = NULL;
static void* avatar_data = NULL;

extern void itoa(int value, char* str, int base);
extern void itoa_pad(int value, char* str, int base, int padding);
extern void* get_limine_module(const char* name, uint32_t* size_out);

static const char* get_month_name(int m) {
    switch(m) {
        case 1:  return "January";
        case 2:  return "February";
        case 3:  return "March";
        case 4:  return "April";
        case 5:  return "May";
        case 6:  return "June";
        case 7:  return "July";
        case 8:  return "August";
        case 9:  return "September";
        case 10: return "October";
        case 11: return "November";
        case 12: return "December";
        default: return "November";
    }
}

void lockscreen_init(void) {
    lockscreen_active = 1;
    password_len = 0;
    password_buffer[0] = 0;

    uint32_t size;
    wallpaper_data = get_limine_module("wall.bmp", &size);
    avatar_data = get_limine_module("avatar.bmp", &size);

    int w = gui_get_width();
    int h = gui_get_height();

    // 1. Draw Background Wallpaper
    if (wallpaper_data) {
        bmp_draw_scaled(wallpaper_data, 0, 0, w, h);
    } else {
        gui_draw_gradient_rect(0, 0, w, h, 0x000F172A, 0x00020617, 255);
    }

    // 2. Subtle Dark Glass Dimming Overlay for contrast
    gui_draw_rect(0, 0, w, h, 0x00050810);
    // Blend dimming with 80 alpha
    for (int y = 0; y < h; y += 2) {
        gui_draw_line(0, y, w, y, 0x00000000);
    }

    // Save as cached background so compose loop is instant 60 FPS
    gui_save_background();
}

void lockscreen_compose(void) {
    // 1. Restore wallpaper base
    gui_restore_background();

    int w = gui_get_width();
    int h = gui_get_height();

    // 2. Read Real-Time Clock
    static datetime_t dt;
    static int rtc_counter = 0;
    if (rtc_counter == 0) {
        rtc_read_datetime(&dt);
    }
    rtc_counter = (rtc_counter + 1) % 60;

    char hour_str[3], min_str[3];
    itoa_pad(dt.hour, hour_str, 10, 2);
    itoa_pad(dt.minute, min_str, 10, 2);

    char time_str[8];
    time_str[0] = hour_str[0]; time_str[1] = hour_str[1];
    time_str[2] = ':';
    time_str[3] = min_str[0]; time_str[4] = min_str[1];
    time_str[5] = '\0';

    // 3. Render Large Crisp Digital Clock (scale = 3, font16)
    int clock_y = h / 7;
    int clock_tw = (gui_text16_width(time_str)) * 3;
    int clock_x = (w / 2) - (clock_tw / 2);

    // Subtle drop shadow behind clock
    gui_draw_text16_scaled(time_str, clock_x + 2, clock_y + 2, 0x00000000, 3);
    gui_draw_text16_scaled(time_str, clock_x, clock_y, 0x00FFFFFF, 3);

    // 4. Render Date (e.g. "Friday, November 28, 2026")
    char date_str[48];
    const char* mname = get_month_name(dt.month);
    int di = 0;
    while (*mname) date_str[di++] = *mname++;
    date_str[di++] = ' ';
    char d_str[4];
    itoa(dt.day, d_str, 10);
    int dj = 0;
    while (d_str[dj]) date_str[di++] = d_str[dj++];
    date_str[di++] = ','; date_str[di++] = ' ';
    char y_str[6];
    itoa(dt.year, y_str, 10);
    dj = 0;
    while (y_str[dj]) date_str[di++] = y_str[dj++];
    date_str[di] = '\0';

    int date_tw = gui_text16_width(date_str);
    int date_x = (w / 2) - (date_tw / 2);
    int date_y = clock_y + 56;
    gui_draw_text16(date_str, date_x + 1, date_y + 1, 0x00000000);
    gui_draw_text16(date_str, date_x, date_y, 0x00D0DBE8);

    // 5. Centered Modern Acrylic Profile Card
    int card_w = 340;
    int card_h = 246;
    int card_x = (w / 2) - (card_w / 2);
    int card_y = date_y + 40;

    // Soft outer shadow underneath card
    gui_draw_rounded_rect(card_x - 4, card_y - 2, card_w + 8, card_h + 8, 20, 0x00000000, 60);

    // Card Acrylic Glass Body
    gui_draw_gradient_rounded_rect(card_x, card_y, card_w, card_h, 18, 0x001B2234, 0x000F131F, 230);
    // 1px Glass Top Highlight
    gui_draw_line(card_x + 16, card_y, card_x + card_w - 16, card_y, 0x00475569);

    // Avatar Circle (Radius 36)
    int avatar_cx = w / 2;
    int avatar_cy = card_y + 54;
    if (avatar_data) {
        bmp_draw_circle(avatar_data, avatar_cx, avatar_cy, 36);
    } else {
        gui_draw_circle(avatar_cx, avatar_cy, 36, 0x000078D4);
    }
    // Neon Cyan Accent Ring around Avatar
    gui_draw_circle(avatar_cx, avatar_cy, 38, 0x0000E5FF);

    // User Name: "Diwakar"
    const char* user_name = "Diwakar";
    int name_tw = gui_text16_width(user_name);
    gui_draw_text16(user_name, (w / 2) - (name_tw / 2), card_y + 104, 0x00FFFFFF);

    // User Subtitle / Organization
    const char* user_role = "Administrator | IndacOS";
    int role_tw = gui_text16_width(user_role);
    gui_draw_text16(user_role, (w / 2) - (role_tw / 2), card_y + 124, 0x007889A0);

    // Password Capsule Box
    int box_w = 260;
    int box_h = 36;
    int box_x = (w / 2) - (box_w / 2);
    int box_y = card_y + 152;

    gui_draw_rounded_rect(box_x, box_y, box_w, box_h, 18, 0x000A0D15, 230);
    gui_draw_line(box_x + 12, box_y, box_x + box_w - 12, box_y, 0x002D374D);

    // Submit button circle on right flank
    int btn_cx = box_x + box_w - 20;
    int btn_cy = box_y + (box_h / 2);
    gui_draw_circle(btn_cx, btn_cy, 13, 0x000078D4);
    gui_draw_text16(">", btn_cx - 4, btn_cy - 7, 0x00FFFFFF);

    // Password contents or placeholder
    if (password_len == 0) {
        gui_draw_text16("Enter PIN (1234)...", box_x + 18, box_y + 10, 0x00556677);
    } else {
        // Draw elegant password dots
        int dot_start_x = box_x + 22;
        for (int p = 0; p < password_len; p++) {
            gui_draw_circle(dot_start_x + (p * 16), box_y + 18, 4, 0x0000E5FF);
        }
    }

    // Hint below password box
    const char* hint = "Press Enter or Click arrow to unlock";
    int hint_tw = gui_text16_width(hint);
    gui_draw_text16(hint, (w / 2) - (hint_tw / 2), card_y + 204, 0x006C7D93);

    // 6. Bottom System Status Bar (Power / Restart / System info)
    int bot_y = h - 36;
    const char* sys_label = "IndacOS 64-Bit Desktop | Secured by Ring-0 Kernel";
    gui_draw_text16(sys_label, 24, bot_y + 8, 0x00667788);

    // Bottom Right: Quick Utility Pills
    int qp_x = w - 170;
    gui_draw_gradient_rounded_rect(qp_x, bot_y + 2, 72, 26, 6, 0x001E2536, 0x00131825, 200);
    gui_draw_text16("Restart", qp_x + 10, bot_y + 7, 0x00FFAA00);

    gui_draw_gradient_rounded_rect(qp_x + 80, bot_y + 2, 76, 26, 6, 0x001E2536, 0x00131825, 200);
    gui_draw_text16("Shutdown", qp_x + 86, bot_y + 7, 0x00FF5252);

    // 7. Mouse Cursor
    extern void mouse_draw_cursor(void);
    mouse_draw_cursor();
}

void lockscreen_handle_key(char c) {
    if (!lockscreen_active) return;

    if (c == '\b') {
        if (password_len > 0) {
            password_len--;
            password_buffer[password_len] = '\0';
        }
    } else if (c == '\n' || c == '\r') {
        password_buffer[password_len] = '\0';
        // Check password (default "1234" or accept blank/any in demo if preferred)
        if (strcmp(password_buffer, "1234") == 0 || password_len == 0) {
            lockscreen_active = 0;
        } else {
            password_len = 0;
            password_buffer[0] = '\0';
        }
    } else if (c >= 32 && c <= 126 && password_len < 16) {
        password_buffer[password_len++] = c;
        password_buffer[password_len] = '\0';
    }
}

void lockscreen_handle_click(int x, int y) {
    if (!lockscreen_active) return;
    int w = gui_get_width();
    int h = gui_get_height();

    int date_y = (h / 7) + 56;
    int card_y = date_y + 40;
    int box_w = 260;
    int box_h = 36;
    int box_x = (w / 2) - (box_w / 2);
    int box_y = card_y + 152;
    int btn_cx = box_x + box_w - 20;
    int btn_cy = box_y + (box_h / 2);

    int dx = x - btn_cx;
    int dy = y - btn_cy;
    if (dx * dx + dy * dy <= 22 * 22) {
        lockscreen_handle_key('\n');
        return;
    }

    // Check Bottom Right Pills
    int bot_y = h - 36;
    int qp_x = w - 170;
    if (y >= bot_y && y <= bot_y + 30) {
        if (x >= qp_x && x <= qp_x + 72) {
            // Restart click
            lockscreen_active = 0;
            return;
        }
    }
}
