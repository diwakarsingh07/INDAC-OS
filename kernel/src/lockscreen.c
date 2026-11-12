#include "lockscreen.h"
#include "gui.h"
#include "bmp.h"
#include "fat32.h"
#include "string.h"
#include "wm.h"
#include "rtc.h"

int lockscreen_active = 0;
static char password_buffer[32];
static int password_len = 0;

static void* wallpaper_data = NULL;
static void* avatar_data = NULL;

// Buffer to save the background behind the password box
static uint32_t box_bg[320 * 40];

static void save_box_bg(int box_x, int box_y, int box_w, int box_h) {
    for (int y = 0; y < box_h; y++) {
        for (int x = 0; x < box_w; x++) {
            box_bg[y * box_w + x] = gui_read_pixel(box_x + x, box_y + y);
        }
    }
}

static void restore_box_bg(int box_x, int box_y, int box_w, int box_h) {
    for (int y = 0; y < box_h; y++) {
        for (int x = 0; x < box_w; x++) {
            gui_draw_pixel(box_x + x, box_y + y, box_bg[y * box_w + x]);
        }
    }
}

static void lockscreen_update_password(void) {
    int w = gui_get_width();
    int h = gui_get_height();
    int avatar_y = h / 2 + 10;
    
    int box_w = 320;
    int box_h = 40;
    int box_x = w / 2 - box_w / 2;
    int box_y = avatar_y + 100;

    // Restore background exactly behind the box
    restore_box_bg(box_x, box_y, box_w, box_h);

    // Draw Password Box (Glassmorphism effect)
    gui_draw_rounded_rect(box_x, box_y, box_w, box_h, 20, 0x00000000, 120);

    // If empty, draw placeholder text
    if (password_len == 0) {
        gui_draw_scaled_text("Enter Password", box_x + 40, box_y + 12, 0x00AAAAAA, 2);
    } else {
        // Draw dots for typed password
        for (int i = 0; i < password_len; i++) {
            gui_draw_circle(box_x + 40 + i * 15, box_y + 20, 5, 0x00FFFFFF);
        }
    }

    // Password Arrow Button
    gui_draw_circle(box_x + box_w - 24, box_y + 20, 15, 0x00555555);
    gui_draw_scaled_char('>', box_x + box_w - 28, box_y + 12, 0x00FFFFFF, 2);
}

static void lockscreen_draw_all(void) {
    int w = gui_get_width();
    int h = gui_get_height();

    // 1. Draw Wallpaper
    if (wallpaper_data) {
        bmp_draw_scaled(wallpaper_data, 0, 0, w, h);
    } else {
        gui_draw_rect(0, 0, w, h, 0x00112233);
    }

    // 2. Draw Top Bar
    gui_draw_rect(0, 0, w, 24, 0x00000000);

    // 3. Draw Clock & Date (Now done dynamically in lockscreen_compose!)
    // (Removed static text from cache)

    // 4. Draw Avatar
    int avatar_y = h / 2 + 10;
    if (avatar_data) {
        bmp_draw_circle(avatar_data, w / 2, avatar_y, 35);
    } else {
        gui_draw_circle(w / 2, avatar_y, 35, 0x00555555);
    }

    gui_draw_scaled_text("Diwakar", w / 2 - (9 * 8 * 2) / 2, avatar_y + 60, 0x00FFFFFF, 2);

    // 5. Draw Utility Pills
    int pill_w = 200;
    int pill_h = 40;
    int pill_y = avatar_y + 160;
    gui_draw_rounded_rect(w / 2 - pill_w / 2, pill_y, pill_w, pill_h, 20, 0x00000000, 120);
    
    int pill_center_x = w / 2;
    gui_draw_circle(pill_center_x - 60, pill_y + 20, 14, 0x002277FF);
    gui_draw_scaled_char('W', pill_center_x - 64, pill_y + 12, 0x00FFFFFF, 2);
    
    gui_draw_circle(pill_center_x - 20, pill_y + 20, 14, 0x002277FF);
    gui_draw_scaled_char('B', pill_center_x - 24, pill_y + 12, 0x00FFFFFF, 2);
    
    gui_draw_circle(pill_center_x + 20, pill_y + 20, 14, 0x00555555);
    gui_draw_scaled_char('V', pill_center_x + 16, pill_y + 12, 0x00FFFFFF, 2);
    
    gui_draw_circle(pill_center_x + 60, pill_y + 20, 14, 0x00555555);
    gui_draw_scaled_char('P', pill_center_x + 56, pill_y + 12, 0x00FFFFFF, 2);

    // 6. Draw Bottom Text
    gui_draw_scaled_text("INDAC OS 1.0V", w / 2 - (13 * 8 * 1) / 2, h - 80, 0x00FFFFFF, 1);
    gui_draw_scaled_text("Desh Ka Apna OS", w / 2 - (35 * 8 * 1) / 2, h - 50, 0x00AAAAAA, 1);

    // 7. Save password box background & draw it
    int box_w = 320;
    int box_h = 40;
    int box_x = w / 2 - box_w / 2;
    int box_y = avatar_y + 100;
    save_box_bg(box_x, box_y, box_w, box_h);
}

extern void* get_limine_module(const char* name, uint32_t* size_out);

void lockscreen_init(void) {
    lockscreen_active = 1;
    password_len = 0;
    password_buffer[0] = 0;

    uint32_t size;
    wallpaper_data = get_limine_module("wall.bmp", &size);
    avatar_data = get_limine_module("avatar.bmp", &size);
    
    // Pre-render the lockscreen background ONCE
    lockscreen_draw_all();
    gui_save_background();
}

static const char* get_month_name(int m) {
    switch(m) {
        case 1: return "January";
        case 2: return "February";
        case 3: return "March";
        case 4: return "April";
        case 5: return "May";
        case 6: return "June";
        case 7: return "July";
        case 8: return "August";
        case 9: return "September";
        case 10: return "October";
        case 11: return "November";
        case 12: return "December";
        default: return "Unknown";
    }
}

extern void itoa(int value, char* str, int base);
extern void itoa_pad(int value, char* str, int base, int padding);

// Explicitly declare smooth text functions to bypass header caching bugs
extern void gui_draw_smooth_char(char c, int x, int y, uint32_t fg_color);
extern void gui_draw_smooth_text(const char* text, int x, int y, uint32_t fg_color);

void lockscreen_compose(void) {
    // Instantly restore background (100x faster than redrawing!)
    gui_restore_background();
    
    // Draw Live RTC Clock
    static datetime_t dt;
    static int rtc_counter = 0;
    
    // Only read the hardware clock once every 60 frames (approx 1 second)
    // Reading I/O ports every single frame is too slow and crashes the mouse/keyboard!
    if (rtc_counter == 0) {
        rtc_read_datetime(&dt);
    }
    rtc_counter++;
    if (rtc_counter >= 60) {
        rtc_counter = 0;
    }
    
    char time_str[10];
    char hour_str[3];
    char min_str[3];
    itoa_pad(dt.hour, hour_str, 10, 2);
    itoa_pad(dt.minute, min_str, 10, 2);
    
    // Construct "HH:MM"
    int i = 0;
    time_str[i++] = hour_str[0]; time_str[i++] = hour_str[1];
    time_str[i++] = ':';
    time_str[i++] = min_str[0]; time_str[i++] = min_str[1];
    time_str[i++] = '\0';
    
    int w = gui_get_width();
    int h = gui_get_height();
    
    // Scale up the 16x32 font manually by drawing it twice as big, or just use it natively.
    // For now, let's use the native 32x64 smooth font!
    gui_draw_smooth_text(time_str, w / 2 - (5 * 24) / 2, h / 4 - 40, 0x00FFFFFF);
    
    // Construct Date String (e.g. "October 26, 2026")
    char date_str[32];
    const char* month_name = get_month_name(dt.month);
    
    int di = 0;
    while (*month_name) date_str[di++] = *month_name++;
    date_str[di++] = ' ';
    
    char day_str[3];
    itoa(dt.day, day_str, 10);
    int j = 0;
    while (day_str[j]) date_str[di++] = day_str[j++];
    
    date_str[di++] = ','; date_str[di++] = ' ';
    
    char year_str[5];
    itoa(dt.year, year_str, 10);
    j = 0;
    while (year_str[j]) date_str[di++] = year_str[j++];
    date_str[di++] = '\0';
    
    int date_len = strlen(date_str);
    gui_draw_smooth_text(date_str, w / 2 - (date_len * 24) / 2, h / 4 + 40, 0x00DDDDDD);

    lockscreen_update_password();
    
    // Draw mouse cursor on top of lockscreen!
    extern void mouse_draw_cursor(void);
    mouse_draw_cursor();
}

void lockscreen_handle_key(char c) {
    if (!lockscreen_active) return;
    
    if (c == '\b') {
        if (password_len > 0) {
            password_len--;
            password_buffer[password_len] = '\0';
            lockscreen_update_password();
        }
    } else if (c == '\n' || c == '\r') {
        extern void qemu_log(const char* str);
        qemu_log("[AUTH] Checking password...\n");
        password_buffer[password_len] = '\0';
        if (strcmp(password_buffer, "1234") == 0) {
            qemu_log("[AUTH] Password SUCCESS! Transitioning to Desktop.\n");
            lockscreen_active = 0;
        } else {
            qemu_log("[AUTH] Password INCORRECT. Buffer was: '");
            qemu_log(password_buffer);
            qemu_log("'\n");
            password_len = 0;
            for (int i = 0; i < 32; i++) password_buffer[i] = 0;
            lockscreen_update_password();
        }
    } else {
        if (password_len < 12) {
            password_buffer[password_len++] = c;
            password_buffer[password_len] = '\0'; // Fix: Always null-terminate!
            lockscreen_update_password();
        }
    }
}

void lockscreen_handle_click(int x, int y) {
    if (!lockscreen_active) return;
    int w = gui_get_width();
    int h = gui_get_height();
    int avatar_y = h / 2 + 10;
    int box_w = 320;
    int box_x = w / 2 - box_w / 2;
    int box_y = avatar_y + 100;
    int btn_cx = box_x + box_w - 24;
    int btn_cy = box_y + 20;
    int dx = x - btn_cx;
    int dy = y - btn_cy;
    // Click on '>' arrow button submits password
    if (dx * dx + dy * dy <= 25 * 25) {
        lockscreen_handle_key('\n');
    }
}
