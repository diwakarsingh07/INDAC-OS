#pragma once
#include <stdint.h>

void bmp_draw(void* bmp_data, int center_x, int center_y);

// Draws a BMP image but masked into a circle with radius 'r'
void bmp_draw_circle(void* bmp_data, int center_x, int center_y, int r);

// Draws a BMP image scaled to fill a specific width and height at (x, y)
void bmp_draw_scaled(void* bmp_data, int dest_x, int dest_y, int dest_w, int dest_h);
