#pragma once
#include <stdint.h>
#include <stdbool.h>

void gui_init(uint32_t* fb, int width, int height, int pitch);
uint32_t* gui_get_backbuffer(void);
void gui_swap_buffers(void);
void gui_flush_rect(int x, int y, int w, int h);

// Background Caching for 60 FPS performance
void gui_save_background(void);
void gui_restore_background(void);

void gui_clear_screen(uint32_t color);
void gui_draw_pixel(int x, int y, uint32_t color);
void gui_draw_pixel_front(int x, int y, uint32_t color);
uint32_t gui_read_pixel(int x, int y);
void gui_draw_pixel_alpha(int x, int y, uint32_t color, uint8_t alpha);
void gui_draw_rect(int x, int y, int w, int h, uint32_t color);
void gui_draw_rounded_rect(int x, int y, int w, int h, int r, uint32_t color, uint8_t alpha);
void gui_draw_scaled_char(char c, int x, int y, uint32_t fg_color, int scale);
void gui_draw_scaled_text(const char* text, int x, int y, uint32_t fg_color, int scale);

void gui_draw_smooth_char(char c, int x, int y, uint32_t fg_color);
void gui_draw_smooth_text(const char* text, int x, int y, uint32_t fg_color);
int gui_get_width(void);
int gui_get_height(void);
void gui_draw_line(int x1, int y1, int x2, int y2, uint32_t color);
void gui_draw_circle(int x0, int y0, int r, uint32_t color);
void gui_draw_icon(const uint32_t* icon, int x, int y, int w, int h);
void gui_draw_gradient_rect(int x, int y, int w, int h, uint32_t color_top, uint32_t color_bottom, uint8_t alpha);
void gui_draw_shadow_rect(int x, int y, int w, int h, int blur_radius, uint32_t shadow_color, uint8_t max_alpha);
void gui_draw_gradient_rounded_rect(int x, int y, int w, int h, int r, uint32_t color_top, uint32_t color_bottom, uint8_t alpha);

// Modern Rendering APIs (Font16, Blur, AA Rounded Rects, Soft Shadows, Icons)
void gui_draw_text16(const char* text, int x, int y, uint32_t color);
void gui_draw_text16_scaled(const char* text, int x, int y, uint32_t color, int scale);
int  gui_text16_width(const char* text);
void gui_blur_rect(int x, int y, int w, int h, int radius);
void gui_draw_aa_rounded_rect(int x, int y, int w, int h, int r, uint32_t color, uint8_t alpha);
void gui_draw_soft_shadow(int x, int y, int w, int h, int r, int blur, uint32_t shadow_color);
void gui_draw_icon_alpha(const uint32_t* icon, int x, int y, int w, int h);
void gui_draw_icon_scaled(const uint32_t* icon, int src_w, int src_h, int x, int y, int dest_w, int dest_h);
