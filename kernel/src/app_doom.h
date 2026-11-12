#pragma once
#include <stdint.h>
#include "wm.h"

#define DOOM_FB_WIDTH  320
#define DOOM_FB_HEIGHT 200
#define DOOM_WIN_WIDTH 640
#define DOOM_WIN_HEIGHT 400

// Initialize DOOM retro window
void app_doom_init(window_t* win);

// Draw the DOOM window canvas
void app_doom_draw(window_t* win);

// Mouse click handler
void app_doom_click(window_t* win, int local_x, int local_y);

// Keyboard input handler
void app_doom_keyboard(window_t* win, char c);

// Launch or focus DOOM window
window_t* app_doom_open(void);

// Buffer interface for doomgeneric engine
uint32_t* app_doom_get_framebuffer(void);
void app_doom_set_framebuffer(const uint32_t* fb_320x200);
void app_doom_submit_frame(void);

// Key input interface for doomgeneric
void app_doom_send_key(int keycode, int pressed);
int app_doom_get_key(int* pressed);
