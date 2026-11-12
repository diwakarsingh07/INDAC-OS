#ifndef APPS_H
#define APPS_H

#include <stdint.h>
#include "wm.h"
#include "app_filemgr.h"
#include "app_viewer.h"
#include "app_doom.h"

// Initialize applications
void app_calc_init(window_t* win);
void app_term_init(window_t* win);
void app_settings_init(window_t* win);
void app_hub_init(window_t* win);

// Draw handlers
void app_calc_draw(window_t* win);
void app_term_draw(window_t* win);
void app_settings_draw(window_t* win);
void app_hub_draw(window_t* win);

// Click handlers
void app_calc_click(window_t* win, int x, int y);
void app_term_click(window_t* win, int x, int y);
void app_settings_click(window_t* win, int x, int y);
void app_hub_click(window_t* win, int x, int y);

// Keyboard handlers
void app_calc_keyboard(window_t* win, char c);

#endif
