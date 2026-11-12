#pragma once
#include <stdint.h>
#include "wm.h"

// Image Viewer Application
void app_viewer_image_init(window_t* win, const char* filename);
void app_viewer_image_draw(window_t* win);
void app_viewer_image_click(window_t* win, int local_x, int local_y);
void app_viewer_image_keyboard(window_t* win, char c);
window_t* app_viewer_open_image(const char* filename);

// Document Reader Application
void app_viewer_doc_init(window_t* win, const char* filename);
void app_viewer_doc_draw(window_t* win);
void app_viewer_doc_click(window_t* win, int local_x, int local_y);
void app_viewer_doc_keyboard(window_t* win, char c);
window_t* app_viewer_open_doc(const char* filename);
