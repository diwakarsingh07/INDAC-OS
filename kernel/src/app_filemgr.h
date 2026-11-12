#pragma once
#include <stdint.h>
#include "wm.h"

// Initialize the File Manager inside a window
void app_filemgr_init(window_t* win);

// Draw the File Manager window contents
void app_filemgr_draw(window_t* win);

// Mouse click handler
void app_filemgr_click(window_t* win, int local_x, int local_y);

// Keyboard input handler
void app_filemgr_keyboard(window_t* win, char c);

// Helper to launch or focus the File Manager window
window_t* app_filemgr_open(void);
