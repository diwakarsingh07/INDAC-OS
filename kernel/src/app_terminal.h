#pragma once
#include <stdint.h>
#include "wm.h"

// Initialize the Quantum Terminal
void app_term_init(window_t* win);

// Draw the terminal interface inside its window
void app_term_draw(window_t* win);

// Mouse click handler
void app_term_click(window_t* win, int x, int y);

// Keyboard input handler
void app_term_keyboard(window_t* win, char c);
