#include "app_doom.h"
#include "gui.h"
#include "wm.h"
#include "string.h"
#include <string.h>
#include <stdbool.h>
#include <stdint.h>
#include <stddef.h>

extern void itoa(int value, char* str, int base);

// Native DOOM 320x200 Framebuffer
static uint32_t doom_native_fb[DOOM_FB_WIDTH * DOOM_FB_HEIGHT];

// Fire simulation buffer for attract/demo mode (320x200)
static uint8_t doom_fire_buf[DOOM_FB_WIDTH * DOOM_FB_HEIGHT];
static bool doom_external_active = false;
static int doom_frame_counter = 0;

// Key Event Buffer for doomgeneric
#define KEY_BUF_SIZE 32
static int key_queue_code[KEY_BUF_SIZE];
static int key_queue_pressed[KEY_BUF_SIZE];
static int key_head = 0;
static int key_tail = 0;

// Classic 36-color DOOM fire palette (RGB888)
static const uint32_t doom_fire_palette[37] = {
    0x00070707, 0x001F0707, 0x002F0F07, 0x00470F07, 0x00571707, 0x00671F07, 0x00771F07,
    0x008F2707, 0x009F2F07, 0x00AF3F07, 0x00BF4707, 0x00C74707, 0x00DF4F07, 0x00DF5707,
    0x00DF5707, 0x00D75F07, 0x00D7670F, 0x00CF6F0F, 0x00CF770F, 0x00CF7F0F, 0x00CF8717,
    0x00C78717, 0x00C78F17, 0x00C7971F, 0x00BF9F1F, 0x00BF9F1F, 0x00BFA727, 0x00BFA727,
    0x00BFAF2F, 0x00B7AF2F, 0x00B7B72F, 0x00B7B737, 0x00CFCF6F, 0x00DFDF9F, 0x00EFEFCF,
    0x00FFFFFF, 0x00FFFFFF
};

static uint32_t doom_rand_seed = 0x1337BEEF;
static uint32_t doom_rand(void) {
    doom_rand_seed = doom_rand_seed * 1103515245 + 12345;
    return (doom_rand_seed >> 16) & 0x7FFF;
}

// DOOM Attract Fire Generator (Pure Integer Arithmetic)
static void doom_fire_step(void) {
    // Bottom fuel row
    for (int x = 0; x < DOOM_FB_WIDTH; x++) {
        doom_fire_buf[(DOOM_FB_HEIGHT - 1) * DOOM_FB_WIDTH + x] = 36;
    }

    // Spread fire upwards
    for (int x = 0; x < DOOM_FB_WIDTH; x++) {
        for (int y = 1; y < DOOM_FB_HEIGHT; y++) {
            int src_idx = y * DOOM_FB_WIDTH + x;
            uint8_t pixel = doom_fire_buf[src_idx];

            if (pixel == 0) {
                doom_fire_buf[src_idx - DOOM_FB_WIDTH] = 0;
            } else {
                int rand_val = doom_rand() % 3;
                int dst_idx = src_idx - DOOM_FB_WIDTH - rand_val + 1;
                if (dst_idx >= 0 && dst_idx < DOOM_FB_WIDTH * DOOM_FB_HEIGHT) {
                    doom_fire_buf[dst_idx] = (pixel >= (rand_val & 1)) ? (pixel - (rand_val & 1)) : 0;
                }
            }
        }
    }

    // Convert fire indices into 320x200 ARGB pixels
    for (int i = 0; i < DOOM_FB_WIDTH * DOOM_FB_HEIGHT; i++) {
        uint8_t pal_idx = doom_fire_buf[i];
        if (pal_idx > 36) pal_idx = 36;
        doom_native_fb[i] = doom_fire_palette[pal_idx];
    }
}

void app_doom_init(window_t* win) {
    if (!win) return;
    win->draw = app_doom_draw;
    win->click = app_doom_click;
    win->keyboard = app_doom_keyboard;

    // Clear framebuffers
    for (int i = 0; i < DOOM_FB_WIDTH * DOOM_FB_HEIGHT; i++) {
        doom_native_fb[i] = 0x00050508;
        doom_fire_buf[i] = 0;
    }
    doom_external_active = false;
    doom_frame_counter = 0;
}

uint32_t* app_doom_get_framebuffer(void) {
    return doom_native_fb;
}

void app_doom_set_framebuffer(const uint32_t* fb_320x200) {
    if (!fb_320x200) return;
    for (int i = 0; i < DOOM_FB_WIDTH * DOOM_FB_HEIGHT; i++) {
        doom_native_fb[i] = fb_320x200[i];
    }
    doom_external_active = true;
}

void app_doom_submit_frame(void) {
    doom_external_active = true;
}

void app_doom_send_key(int keycode, int pressed) {
    int next_head = (key_head + 1) % KEY_BUF_SIZE;
    if (next_head != key_tail) {
        key_queue_code[key_head] = keycode;
        key_queue_pressed[key_head] = pressed;
        key_head = next_head;
    }
}

int app_doom_get_key(int* pressed) {
    if (key_head == key_tail) return 0;
    int code = key_queue_code[key_tail];
    if (pressed) *pressed = key_queue_pressed[key_tail];
    key_tail = (key_tail + 1) % KEY_BUF_SIZE;
    return code;
}

void app_doom_draw(window_t* win) {
    if (!win) return;

    // Advance fire simulation if not actively receiving external engine frames
    if (!doom_external_active) {
        doom_fire_step();
    }
    doom_frame_counter++;

    // 1. 2x Nearest-Neighbor Scaler: 320x200 -> 640x400
    // Scales each 1x1 native pixel into a 2x2 integer pixel block
    int base_x = win->x;
    int base_y = win->y;

    for (int y = 0; y < DOOM_FB_HEIGHT; y++) {
        int dst_y0 = base_y + (y * 2);
        int dst_y1 = dst_y0 + 1;
        const uint32_t* src_row = &doom_native_fb[y * DOOM_FB_WIDTH];

        for (int x = 0; x < DOOM_FB_WIDTH; x++) {
            uint32_t col = src_row[x];
            int dst_x0 = base_x + (x * 2);
            int dst_x1 = dst_x0 + 1;

            gui_draw_pixel(dst_x0, dst_y0, col);
            gui_draw_pixel(dst_x1, dst_y0, col);
            gui_draw_pixel(dst_x0, dst_y1, col);
            gui_draw_pixel(dst_x1, dst_y1, col);
        }
    }

    // 2. Retro DOOM Attract Mode Overlays (when engine is awaiting game loop)
    if (!doom_external_active) {
        // Glowing Title Banner
        gui_draw_shadow_rect(base_x + 80, base_y + 30, 480, 72, 16, 0x00000000, 200);
        gui_draw_gradient_rounded_rect(base_x + 80, base_y + 30, 480, 72, 10, 0x002B0808, 0x00120202, 230);
        gui_draw_line(base_x + 90, base_y + 30, base_x + 550, base_y + 30, 0x00FF3300);

        gui_draw_text16_scaled("DOOM CLASSIC", base_x + 210, base_y + 40, 0x00FF3300, 1);
        gui_draw_text16("INDACOS RETRO ENGINE PIPELINE", base_x + 190, base_y + 68, 0x00FFAA00);

        // Hardware Pipeline Pill
        gui_draw_rounded_rect(base_x + 100, base_y + 120, 440, 48, 8, 0x00000000, 180);
        gui_draw_text16("BUFFER: 320x200 @ 35 FPS -> 640x400 (2x SCALER)", base_x + 116, base_y + 126, 0x0000E5FF);
        gui_draw_text16("READY FOR doomgeneric LINK & WAD ASSETS", base_x + 140, base_y + 146, 0x0000E676);

        // Controls Instruction Card
        gui_draw_rounded_rect(base_x + 140, base_y + 280, 360, 32, 6, 0x00101018, 200);
        gui_draw_text16("[W,A,S,D] Move | [SPACE] Fire | [M] Audio", base_x + 154, base_y + 288, 0x00DDDDDD);

        // Retro Status Bar HUD (Classic DOOM HUD Look)
        gui_draw_gradient_rect(base_x, base_y + 350, 640, 50, 0x002B2B2B, 0x00151515, 255);
        gui_draw_line(base_x, base_y + 350, base_x + 640, base_y + 350, 0x004A4A4A);

        // HUD Metrics
        gui_draw_text16("AMMO", base_x + 20, base_y + 356, 0x00888888);
        gui_draw_text16("50", base_x + 28, base_y + 374, 0x00FF3300);

        gui_draw_text16("HEALTH", base_x + 130, base_y + 356, 0x00888888);
        gui_draw_text16("100%", base_x + 136, base_y + 374, 0x00FF3300);

        // Center Doomguy Face Tile
        gui_draw_rect(base_x + 280, base_y + 354, 80, 42, 0x003A3A3A);
        gui_draw_rect(base_x + 284, base_y + 358, 72, 34, 0x00000000);
        gui_draw_text16("DOOM", base_x + 300, base_y + 368, 0x0000E5FF);

        gui_draw_text16("ARMOR", base_x + 420, base_y + 356, 0x00888888);
        gui_draw_text16("100%", base_x + 426, base_y + 374, 0x00FF3300);

        gui_draw_text16("ARMS", base_x + 540, base_y + 356, 0x00888888);
        gui_draw_text16("2 3 4", base_x + 542, base_y + 374, 0x0000E676);
    }
}

void app_doom_click(window_t* win, int local_x, int local_y) {
    if (!win) return;
    (void)local_x; (void)local_y;
    // Clicking triggers weapon burst / fuel explosion in demo mode
    for (int i = 0; i < 40; i++) {
        int rx = (doom_rand() % 60) + 130;
        int ry = (doom_rand() % 30) + 160;
        doom_fire_buf[ry * DOOM_FB_WIDTH + rx] = 36;
    }
}

void app_doom_keyboard(window_t* win, char c) {
    if (!win) return;
    // Map keys to DOOM queue
    app_doom_send_key((int)c, 1);

    // In demo mode, trigger flame ripples on movement keys
    if (c == ' ' || c == 'w' || c == 's' || c == 'a' || c == 'd') {
        int center_x = DOOM_FB_WIDTH / 2;
        int row = DOOM_FB_HEIGHT - 2;
        for (int dx = -30; dx <= 30; dx++) {
            doom_fire_buf[row * DOOM_FB_WIDTH + center_x + dx] = 36;
        }
    }
}

window_t* app_doom_open(void) {
    window_t* win = wm_create_window(DOOM_WIN_WIDTH, DOOM_WIN_HEIGHT, "DOOM - Classic E1M1 [IndacOS]");
    if (win) {
        win->x = 90;
        win->y = 50;
        app_doom_init(win);
    }
    return win;
}
