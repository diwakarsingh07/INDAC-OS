#include "gui.h"
#include "gpu.h"
#include "virtio_gpu.h"
#include <stddef.h>
#include <stdbool.h>

static uint32_t* fb_ptr = NULL;
static uint32_t* backbuffer = NULL;
static int fb_width = 0;
static int fb_height = 0;
static int fb_pitch = 0;


void gui_init(uint32_t* fb, int width, int height, int pitch) {
    fb_ptr = fb;
    fb_width = width;
    fb_height = height;
    fb_pitch = pitch;
    
    extern void* kmalloc(uint64_t size);
    // Allocate exactly pitch * height bytes to account for hardware scanline padding!
    backbuffer = (uint32_t*)kmalloc((uint64_t)pitch * height);
}

uint32_t* gui_get_backbuffer(void) {
    return backbuffer;
}

void gui_flush_rect(int x, int y, int w, int h) {
    if (x < 0) { w += x; x = 0; }
    if (y < 0) { h += y; y = 0; }
    if (x + w > fb_width) w = fb_width - x;
    if (y + h > fb_height) h = fb_height - y;
    if (w <= 0 || h <= 0) return;

    // Automatically route to the fastest active hardware GPU driver
    gpu_driver_t* driver = gpu_get_driver();
    if (driver && driver->flush_rect) {
        driver->flush_rect(x, y, w, h);
    } else {
        // Fallback software blit to Limine GOP Framebuffer
        if (fb_ptr && backbuffer) {
            for (int r = 0; r < h; r++) {
                uint32_t* src_row = (uint32_t*)((uint8_t*)backbuffer + (y + r) * fb_pitch) + x;
                uint32_t* dst_row = (uint32_t*)((uint8_t*)fb_ptr + (y + r) * fb_pitch) + x;
                for (int c = 0; c < w; c++) {
                    dst_row[c] = src_row[c];
                }
            }
        }
    }
}

void gui_swap_buffers(void) {
    // Flush the full canvas
    gui_flush_rect(0, 0, fb_width, fb_height);
}

static uint32_t* cached_bg = NULL;

void gui_save_background(void) {
    if (!backbuffer) return;
    if (!cached_bg) {
        extern void* kmalloc(uint64_t size);
        cached_bg = (uint32_t*)kmalloc((uint64_t)fb_pitch * fb_height);
        if (!cached_bg) return;
    }
    
    // Fast copy backbuffer to cached_bg
    uint32_t total_pixels = (fb_pitch * fb_height) / 4;
    uint32_t* src = (uint32_t*)backbuffer;
    uint32_t* dst = (uint32_t*)cached_bg;
    for (uint32_t i = 0; i < total_pixels; i++) {
        dst[i] = src[i];
    }
}

void gui_restore_background(void) {
    if (!backbuffer || !cached_bg) return;
    
    // Fast copy cached_bg to backbuffer
    uint32_t total_pixels = (fb_pitch * fb_height) / 4;
    uint32_t* src = (uint32_t*)cached_bg;
    uint32_t* dst = (uint32_t*)backbuffer;
    for (uint32_t i = 0; i < total_pixels; i++) {
        dst[i] = src[i];
    }
}

void gui_clear_screen(uint32_t color) {
    if (!backbuffer) return;
    for (int y = 0; y < fb_height; y++) {
        uint32_t* row = (uint32_t*)((uint8_t*)backbuffer + y * fb_pitch);
        for (int x = 0; x < fb_width; x++) {
            row[x] = color;
        }
    }
}

void gui_draw_pixel(int x, int y, uint32_t color) {
    if (!backbuffer) return;
    if (x < 0 || x >= fb_width || y < 0 || y >= fb_height) return;
    uint32_t* row = (uint32_t*)((uint8_t*)backbuffer + y * fb_pitch);
    row[x] = color;
}

void gui_draw_pixel_front(int x, int y, uint32_t color) {
    if (!fb_ptr) return;
    if (x < 0 || x >= fb_width || y < 0 || y >= fb_height) return;
    uint32_t* row = (uint32_t*)((uint8_t*)fb_ptr + y * fb_pitch);
    row[x] = color;
}

uint32_t gui_read_pixel(int x, int y) {
    if (!backbuffer) return 0;
    if (x < 0 || x >= fb_width || y < 0 || y >= fb_height) return 0;
    uint32_t* row = (uint32_t*)((uint8_t*)backbuffer + y * fb_pitch);
    return row[x];
}

void gui_draw_pixel_alpha(int x, int y, uint32_t color, uint8_t alpha) {
    if (!backbuffer) return;
    if (x < 0 || x >= fb_width || y < 0 || y >= fb_height) return;
    
    if (alpha == 255) {
        gui_draw_pixel(x, y, color);
        return;
    }
    if (alpha == 0) return;
    
    uint32_t* row = (uint32_t*)((uint8_t*)backbuffer + y * fb_pitch);
    uint32_t bg = row[x];
    
    uint32_t r1 = (color >> 16) & 0xFF;
    uint32_t g1 = (color >> 8) & 0xFF;
    uint32_t b1 = color & 0xFF;
    
    uint32_t r2 = (bg >> 16) & 0xFF;
    uint32_t g2 = (bg >> 8) & 0xFF;
    uint32_t b2 = bg & 0xFF;
    
    uint32_t inv = 255 - alpha;
    uint32_t tr = r1 * alpha + r2 * inv;
    uint32_t tg = g1 * alpha + g2 * inv;
    uint32_t tb = b1 * alpha + b2 * inv;

    uint32_t r = (tr + 1 + (tr >> 8)) >> 8;
    uint32_t g = (tg + 1 + (tg >> 8)) >> 8;
    uint32_t b = (tb + 1 + (tb >> 8)) >> 8;
    
    row[x] = (r << 16) | (g << 8) | b;
}

void gui_draw_rect(int x, int y, int w, int h, uint32_t color) {
    for (int i = 0; i < h; i++) {
        for (int j = 0; j < w; j++) {
            gui_draw_pixel(x + j, y + i, color);
        }
    }
}

// Integer square root for subpixel coverage anti-aliasing (ToaruOS / SerenityOS style)
static uint32_t gui_isqrt(uint32_t val) {
    uint32_t temp, g = 0;
    uint32_t b = 0x40000000;
    while (b > 0) {
        temp = g + b;
        if (val >= temp) {
            val -= temp;
            g = (g >> 1) + b;
        } else {
            g >>= 1;
        }
        b >>= 2;
    }
    return g;
}

// Distance squared from point (x, y) to center (cx, cy)
static inline int dist_sq(int x, int cx, int y, int cy) {
    return (x - cx) * (x - cx) + (y - cy) * (y - cy);
}

void gui_draw_rounded_rect(int x, int y, int w, int h, int r, uint32_t color, uint8_t alpha) {
    if (!backbuffer || w <= 0 || h <= 0) return;
    if (r > w / 2) r = w / 2;
    if (r > h / 2) r = h / 2;
    uint32_t r_fp = (uint32_t)r << 8;
    int r_inner_sq = (r > 1) ? (r - 1) * (r - 1) : 0;
    int r_outer_sq = (r + 1) * (r + 1);

    for (int i = 0; i < h; i++) {
        int py = y + i;
        if (py < 0 || py >= fb_height) continue;
        int is_corner_row = (i < r || i >= h - r);

        if (!is_corner_row && alpha == 255) {
            int start_x = (x < 0) ? 0 : x;
            int end_x = (x + w > fb_width) ? fb_width : (x + w);
            uint32_t* row = (uint32_t*)((uint8_t*)backbuffer + py * fb_pitch);
            for (int px = start_x; px < end_x; px++) {
                row[px] = color;
            }
            continue;
        }

        for (int j = 0; j < w; j++) {
            int px = x + j;
            if (px < 0 || px >= fb_width) continue;

            int in_corner = 0;
            int cx = 0, cy = 0;
            if (j < r && i < r) { in_corner = 1; cx = x + r; cy = y + r; }
            else if (j >= w - r && i < r) { in_corner = 1; cx = x + w - 1 - r; cy = y + r; }
            else if (j < r && i >= h - r) { in_corner = 1; cx = x + r; cy = y + h - 1 - r; }
            else if (j >= w - r && i >= h - r) { in_corner = 1; cx = x + w - 1 - r; cy = y + h - 1 - r; }
            
            if (in_corner) {
                int d2 = dist_sq(px, cx, py, cy);
                if (d2 > r_outer_sq) continue;
                if (d2 <= r_inner_sq) {
                    gui_draw_pixel_alpha(px, py, color, alpha);
                } else {
                    uint32_t dist_fp = gui_isqrt((uint32_t)d2 << 16);
                    if (dist_fp < r_fp + 256) {
                        uint8_t edge_a = alpha;
                        if (dist_fp > r_fp) {
                            uint32_t diff = dist_fp - r_fp;
                            uint32_t cov = (diff < 256) ? (256 - diff) : 0;
                            edge_a = (uint8_t)((alpha * cov) >> 8);
                        }
                        if (edge_a > 0) gui_draw_pixel_alpha(px, py, color, edge_a);
                    }
                }
            } else {
                gui_draw_pixel_alpha(px, py, color, alpha);
            }
        }
    }
}

void gui_draw_gradient_rect(int x, int y, int w, int h, uint32_t color_top, uint32_t color_bottom, uint8_t alpha) {
    uint32_t r1 = (color_top >> 16) & 0xFF;
    uint32_t g1 = (color_top >> 8) & 0xFF;
    uint32_t b1 = color_top & 0xFF;
    
    uint32_t r2 = (color_bottom >> 16) & 0xFF;
    uint32_t g2 = (color_bottom >> 8) & 0xFF;
    uint32_t b2 = color_bottom & 0xFF;
    
    for (int i = 0; i < h; i++) {
        // Linear interpolation for each color channel using fast integer math
        uint32_t r = r1 + ((r2 - r1) * i) / h;
        uint32_t g = g1 + ((g2 - g1) * i) / h;
        uint32_t b = b1 + ((b2 - b1) * i) / h;
        
        uint32_t current_color = (r << 16) | (g << 8) | b;
        
        for (int j = 0; j < w; j++) {
            gui_draw_pixel_alpha(x + j, y + i, current_color, alpha);
        }
    }
}

void gui_draw_gradient_rounded_rect(int x, int y, int w, int h, int r, uint32_t color_top, uint32_t color_bottom, uint8_t alpha) {
    if (!backbuffer || w <= 0 || h <= 0) return;
    if (r > w / 2) r = w / 2;
    if (r > h / 2) r = h / 2;

    uint32_t r1 = (color_top >> 16) & 0xFF;
    uint32_t g1 = (color_top >> 8) & 0xFF;
    uint32_t b1 = color_top & 0xFF;
    
    uint32_t r2 = (color_bottom >> 16) & 0xFF;
    uint32_t g2 = (color_bottom >> 8) & 0xFF;
    uint32_t b2 = color_bottom & 0xFF;
    
    uint32_t r_fp = (uint32_t)r << 8;
    int r_inner_sq = (r > 1) ? (r - 1) * (r - 1) : 0;
    int r_outer_sq = (r + 1) * (r + 1);
    
    for (int i = 0; i < h; i++) {
        int py = y + i;
        if (py < 0 || py >= fb_height) continue;

        uint32_t red = r1 + ((r2 - r1) * i) / h;
        uint32_t green = g1 + ((g2 - g1) * i) / h;
        uint32_t blue = b1 + ((b2 - b1) * i) / h;
        uint32_t current_color = (red << 16) | (green << 8) | blue;

        int is_corner_row = (i < r || i >= h - r);
        if (!is_corner_row && alpha == 255) {
            int start_x = (x < 0) ? 0 : x;
            int end_x = (x + w > fb_width) ? fb_width : (x + w);
            uint32_t* row = (uint32_t*)((uint8_t*)backbuffer + py * fb_pitch);
            for (int px = start_x; px < end_x; px++) {
                row[px] = current_color;
            }
            continue;
        }
        
        for (int j = 0; j < w; j++) {
            int px = x + j;
            if (px < 0 || px >= fb_width) continue;

            int in_corner = 0;
            int cx = 0, cy = 0;
            if (j < r && i < r) { in_corner = 1; cx = x + r; cy = y + r; }
            else if (j >= w - r && i < r) { in_corner = 1; cx = x + w - 1 - r; cy = y + r; }
            else if (j < r && i >= h - r) { in_corner = 1; cx = x + r; cy = y + h - 1 - r; }
            else if (j >= w - r && i >= h - r) { in_corner = 1; cx = x + w - 1 - r; cy = y + h - 1 - r; }
            
            if (in_corner) {
                int d2 = dist_sq(px, cx, py, cy);
                if (d2 > r_outer_sq) continue;
                if (d2 <= r_inner_sq) {
                    gui_draw_pixel_alpha(px, py, current_color, alpha);
                } else {
                    uint32_t dist_fp = gui_isqrt((uint32_t)d2 << 16);
                    if (dist_fp < r_fp + 256) {
                        uint8_t edge_a = alpha;
                        if (dist_fp > r_fp) {
                            uint32_t diff = dist_fp - r_fp;
                            uint32_t cov = (diff < 256) ? (256 - diff) : 0;
                            edge_a = (uint8_t)((alpha * cov) >> 8);
                        }
                        if (edge_a > 0) gui_draw_pixel_alpha(px, py, current_color, edge_a);
                    }
                }
            } else {
                gui_draw_pixel_alpha(px, py, current_color, alpha);
            }
        }
    }
}

void gui_draw_shadow_rect(int x, int y, int w, int h, int blur_radius, uint32_t shadow_color, uint8_t max_alpha) {
    for (int i = 1; i <= blur_radius; i++) {
        uint8_t alpha = max_alpha * (blur_radius - i) / blur_radius;
        if (alpha == 0) continue;
        
        // Top edge
        for (int j = 0; j < w + 2*i; j++) gui_draw_pixel_alpha(x - i + j, y - i, shadow_color, alpha);
        // Bottom edge
        for (int j = 0; j < w + 2*i; j++) gui_draw_pixel_alpha(x - i + j, y + h + i - 1, shadow_color, alpha);
        // Left edge
        for (int j = 0; j < h; j++) gui_draw_pixel_alpha(x - i, y + j, shadow_color, alpha);
        // Right edge
        for (int j = 0; j < h; j++) gui_draw_pixel_alpha(x + w + i - 1, y + j, shadow_color, alpha);
    }
}
#include "font.h"

void gui_draw_scaled_char(char c, int x, int y, uint32_t fg_color, int scale) {
    if ((unsigned char)c >= 128) return;
    
    for (int row = 0; row < 8; row++) {
        unsigned char row_data = font8x8[(unsigned char)c][row];
        for (int col = 0; col < 8; col++) {
            if ((row_data >> (7 - col)) & 1) {
                // Draw a scale x scale block
                for (int sy = 0; sy < scale; sy++) {
                    for (int sx = 0; sx < scale; sx++) {
                        gui_draw_pixel(x + (col * scale) + sx, y + (row * scale) + sy, fg_color);
                    }
                }
            }
        }
    }
}

void gui_draw_scaled_text(const char* text, int x, int y, uint32_t fg_color, int scale) {
    int current_x = x;
    while (*text) {
        gui_draw_scaled_char(*text, current_x, y, fg_color, scale);
        current_x += 8 * scale;
        text++;
    }
}

#include "font_smooth.h"

void gui_draw_smooth_char(char c, int x, int y, uint32_t fg_color) {
    if (c < 32 || c > 126) return;
    int index = c - 32;
    
    for (int row = 0; row < 64; row++) {
        for (int col = 0; col < 32; col++) {
            uint8_t alpha = font32x64_alpha[index][row * 32 + col];
            if (alpha > 0) {
                gui_draw_pixel_alpha(x + col, y + row, fg_color, alpha);
            }
        }
    }
}

void gui_draw_smooth_text(const char* text, int x, int y, uint32_t fg_color) {
    int current_x = x;
    while (*text) {
        gui_draw_smooth_char(*text, current_x, y, fg_color);
        current_x += 24; // Character width is 32, tighter kerning (24) looks better
        text++;
    }
}

int gui_get_width(void) { return fb_width; }
int gui_get_height(void) { return fb_height; }

void gui_draw_line(int x1, int y1, int x2, int y2, uint32_t color) {
    int dx = x2 - x1;
    if (dx < 0) dx = -dx;
    int dy = y2 - y1;
    if (dy < 0) dy = -dy;
    int sx = x1 < x2 ? 1 : -1;
    int sy = y1 < y2 ? 1 : -1;
    int err = (dx > dy ? dx : -dy) / 2;
    int e2;
    
    for (;;) {
        gui_draw_pixel(x1, y1, color);
        if (x1 == x2 && y1 == y2) break;
        e2 = err;
        if (e2 > -dx) { err -= dy; x1 += sx; }
        if (e2 < dy) { err += dx; y1 += sy; }
    }
}

void gui_draw_circle(int x0, int y0, int r, uint32_t color) {
    if (r <= 0) return;
    uint32_t r_fp = (uint32_t)r << 8;
    int r_inner_sq = (r > 1) ? (r - 1) * (r - 1) : 0;
    int r_outer_sq = (r + 1) * (r + 1);

    for (int y = -r - 1; y <= r + 1; y++) {
        int dy2 = y * y;
        for (int x = -r - 1; x <= r + 1; x++) {
            int d2 = x * x + dy2;
            if (d2 <= r_inner_sq) {
                gui_draw_pixel(x0 + x, y0 + y, color);
            } else if (d2 <= r_outer_sq) {
                uint32_t dist_fp = gui_isqrt((uint32_t)d2 << 16);
                if (dist_fp < r_fp + 256) {
                    uint8_t alpha = 255;
                    if (dist_fp > r_fp) {
                        uint32_t diff = dist_fp - r_fp;
                        alpha = (diff < 256) ? (uint8_t)(255 - diff) : 0;
                    }
                    if (alpha > 0) gui_draw_pixel_alpha(x0 + x, y0 + y, color, alpha);
                }
            }
        }
    }
}

void gui_draw_icon(const uint32_t* icon, int x, int y, int w, int h) {
    for (int j = 0; j < h; j++) {
        for (int i = 0; i < w; i++) {
            uint32_t pixel = icon[j * w + i];
            uint8_t alpha = (pixel >> 24) & 0xFF;
            if (alpha > 0) {
                gui_draw_pixel_alpha(x + i, y + j, pixel & 0xFFFFFF, alpha);
            }
        }
    }
}

// ============================================================================
// MODERN RENDERING APIS: Font16, Box Blur, AA Rounded Rects, Soft Shadows, Icons
// ============================================================================
#include "font16.h"

// Integer square root for coverage calculations
static uint32_t isqrt(uint32_t val) {
    uint32_t temp, g = 0;
    uint32_t b = 0x40000000;
    while (b > 0) {
        temp = g + b;
        if (val >= temp) {
            val -= temp;
            g = (g >> 1) + b;
        } else {
            g >>= 1;
        }
        b >>= 2;
    }
    return g;
}

// 1. Smooth Anti-Aliased 16x16 Text
int gui_text16_width(const char* text) {
    if (!text) return 0;
    int total = 0;
    while (*text) {
        int idx = (unsigned char)*text - 32;
        if (idx >= 0 && idx < 95) {
            total += font16_advance[idx];
        } else {
            total += 10;
        }
        text++;
    }
    return total;
}

void gui_draw_text16(const char* text, int x, int y, uint32_t color) {
    if (!text) return;
    int cur_x = x;
    while (*text) {
        int idx = (unsigned char)*text - 32;
        if (idx >= 0 && idx < 95) {
            for (int r = 0; r < 16; r++) {
                int py = y + r;
                if (py < 0 || py >= fb_height) continue;
                for (int c = 0; c < 16; c++) {
                    int px = cur_x + c;
                    if (px < 0 || px >= fb_width) continue;
                    uint8_t alpha = font16_glyphs[idx][r][c];
                    if (alpha > 0) {
                        gui_draw_pixel_alpha(px, py, color, alpha);
                    }
                }
            }
            cur_x += font16_advance[idx];
        } else {
            cur_x += 10;
        }
        text++;
    }
}

void gui_draw_text16_scaled(const char* text, int x, int y, uint32_t color, int scale) {
    if (!text || scale <= 0) return;
    if (scale == 1) {
        gui_draw_text16(text, x, y, color);
        return;
    }
    int cur_x = x;
    while (*text) {
        int idx = (unsigned char)*text - 32;
        if (idx >= 0 && idx < 95) {
            for (int r = 0; r < 16; r++) {
                for (int c = 0; c < 16; c++) {
                    uint8_t alpha = font16_glyphs[idx][r][c];
                    if (alpha > 0) {
                        for (int sy = 0; sy < scale; sy++) {
                            for (int sx = 0; sx < scale; sx++) {
                                gui_draw_pixel_alpha(cur_x + c * scale + sx, y + r * scale + sy, color, alpha);
                            }
                        }
                    }
                }
            }
            cur_x += font16_advance[idx] * scale;
        } else {
            cur_x += 10 * scale;
        }
        text++;
    }
}

// 2. Real Frosted Glass Box Blur (Pure Integer)
void gui_blur_rect(int x, int y, int w, int h, int radius) {
    if (!backbuffer || radius <= 0 || w <= 0 || h <= 0) return;
    if (x < 0) { w += x; x = 0; }
    if (y < 0) { h += y; y = 0; }
    if (x + w > fb_width) w = fb_width - x;
    if (y + h > fb_height) h = fb_height - y;
    if (w <= 1 || h <= 1) return;

    // Use a temporary row buffer of up to 1920 pixels
    static uint32_t temp_row[1920];
    int max_w = w < 1920 ? w : 1920;
    int div = radius * 2 + 1;

    // Horizontal pass
    for (int r = 0; r < h; r++) {
        uint32_t* row = (uint32_t*)((uint8_t*)backbuffer + (y + r) * fb_pitch) + x;
        for (int c = 0; c < max_w; c++) temp_row[c] = row[c];

        for (int c = 0; c < max_w; c++) {
            uint32_t sum_r = 0, sum_g = 0, sum_b = 0;
            for (int k = -radius; k <= radius; k++) {
                int sc = c + k;
                if (sc < 0) sc = 0;
                if (sc >= max_w) sc = max_w - 1;
                uint32_t p = temp_row[sc];
                sum_r += (p >> 16) & 0xFF;
                sum_g += (p >> 8) & 0xFF;
                sum_b += p & 0xFF;
            }
            row[c] = ((sum_r / div) << 16) | ((sum_g / div) << 8) | (sum_b / div);
        }
    }
}

// 3. Anti-Aliased Rounded Rectangle
void gui_draw_aa_rounded_rect(int x, int y, int w, int h, int r, uint32_t color, uint8_t alpha) {
    if (w <= 0 || h <= 0 || alpha == 0) return;
    if (r <= 0) {
        gui_draw_rounded_rect(x, y, w, h, 0, color, alpha);
        return;
    }
    if (r * 2 > w) r = w / 2;
    if (r * 2 > h) r = h / 2;

    int r2 = r * r;
    int r_outer = (r + 1) * (r + 1);

    for (int j = 0; j < h; j++) {
        int py = y + j;
        if (py < 0 || py >= fb_height) continue;

        for (int i = 0; i < w; i++) {
            int px = x + i;
            if (px < 0 || px >= fb_width) continue;

            // Check corner regions
            int in_corner = 0;
            int cx = 0, cy = 0;

            if (i < r && j < r) { // Top-left
                cx = r - 1 - i; cy = r - 1 - j; in_corner = 1;
            } else if (i >= w - r && j < r) { // Top-right
                cx = i - (w - r); cy = r - 1 - j; in_corner = 1;
            } else if (i < r && j >= h - r) { // Bottom-left
                cx = r - 1 - i; cy = j - (h - r); in_corner = 1;
            } else if (i >= w - r && j >= h - r) { // Bottom-right
                cx = i - (w - r); cy = j - (h - r); in_corner = 1;
            }

            if (!in_corner) {
                gui_draw_pixel_alpha(px, py, color, alpha);
            } else {
                int d2 = cx * cx + cy * cy;
                if (d2 <= r2) {
                    gui_draw_pixel_alpha(px, py, color, alpha);
                } else if (d2 < r_outer) {
                    // Edge anti-aliasing: coverage falloff
                    uint32_t dist = isqrt(d2);
                    if (dist <= (uint32_t)r) {
                        gui_draw_pixel_alpha(px, py, color, alpha);
                    } else {
                        uint32_t diff = dist - r;
                        if (diff < 1) diff = 1;
                        uint8_t aa_alpha = (alpha * (256 - diff * 128)) >> 8;
                        if (aa_alpha > 0) gui_draw_pixel_alpha(px, py, color, aa_alpha);
                    }
                }
            }
        }
    }
}

// 4. Soft Multi-Layer Drop Shadow (Fast 2-pass approximation)
void gui_draw_soft_shadow(int x, int y, int w, int h, int r, int blur, uint32_t shadow_color) {
    if (blur <= 0) return;
    gui_draw_rounded_rect(x - 2, y, w + 4, h + 6, r + 2, shadow_color, 45);
    gui_draw_rounded_rect(x - 5, y + 2, w + 10, h + 10, r + 5, shadow_color, 25);
}

// 5. Alpha-Blended Icons
void gui_draw_icon_alpha(const uint32_t* icon, int x, int y, int w, int h) {
    if (!icon) return;
    for (int j = 0; j < h; j++) {
        int py = y + j;
        if (py < 0 || py >= fb_height) continue;
        for (int i = 0; i < w; i++) {
            int px = x + i;
            if (px < 0 || px >= fb_width) continue;
            uint32_t p = icon[j * w + i];
            uint8_t a = (p >> 24) & 0xFF;
            if (a > 0) {
                gui_draw_pixel_alpha(px, py, p & 0xFFFFFF, a);
            }
        }
    }
}

void gui_draw_icon_scaled(const uint32_t* icon, int src_w, int src_h, int x, int y, int dest_w, int dest_h) {
    if (!icon || src_w <= 0 || src_h <= 0 || dest_w <= 0 || dest_h <= 0) return;

    // 8-bit fixed-point bilinear ARGB interpolation (ToaruOS / SerenityOS LibGfx quality)
    uint32_t x_ratio = ((uint32_t)(src_w - 1) << 8) / (uint32_t)(dest_w > 1 ? dest_w - 1 : 1);
    uint32_t y_ratio = ((uint32_t)(src_h - 1) << 8) / (uint32_t)(dest_h > 1 ? dest_h - 1 : 1);

    for (int j = 0; j < dest_h; j++) {
        int py = y + j;
        if (py < 0 || py >= fb_height) continue;

        uint32_t gy = (uint32_t)j * y_ratio;
        int sy0 = (int)(gy >> 8);
        int sy1 = (sy0 + 1 < src_h) ? sy0 + 1 : sy0;
        uint32_t fy = gy & 0xFF;
        uint32_t inv_fy = 256 - fy;

        const uint32_t* row0 = icon + sy0 * src_w;
        const uint32_t* row1 = icon + sy1 * src_w;

        for (int i = 0; i < dest_w; i++) {
            int px = x + i;
            if (px < 0 || px >= fb_width) continue;

            uint32_t gx = (uint32_t)i * x_ratio;
            int sx0 = (int)(gx >> 8);
            int sx1 = (sx0 + 1 < src_w) ? sx0 + 1 : sx0;
            uint32_t fx = gx & 0xFF;
            uint32_t inv_fx = 256 - fx;

            uint32_t p00 = row0[sx0];
            uint32_t p10 = row0[sx1];
            uint32_t p01 = row1[sx0];
            uint32_t p11 = row1[sx1];

            uint32_t w00 = inv_fx * inv_fy;
            uint32_t w10 = fx * inv_fy;
            uint32_t w01 = inv_fx * fy;
            uint32_t w11 = fx * fy;

            uint32_t a = (((p00 >> 24) & 0xFF) * w00 + ((p10 >> 24) & 0xFF) * w10 +
                          ((p01 >> 24) & 0xFF) * w01 + ((p11 >> 24) & 0xFF) * w11) >> 16;

            if (a > 0) {
                uint32_t r = (((p00 >> 16) & 0xFF) * w00 + ((p10 >> 16) & 0xFF) * w10 +
                              ((p01 >> 16) & 0xFF) * w01 + ((p11 >> 16) & 0xFF) * w11) >> 16;
                uint32_t g = (((p00 >> 8) & 0xFF) * w00 + ((p10 >> 8) & 0xFF) * w10 +
                              ((p01 >> 8) & 0xFF) * w01 + ((p11 >> 8) & 0xFF) * w11) >> 16;
                uint32_t b = ((p00 & 0xFF) * w00 + (p10 & 0xFF) * w10 +
                              (p01 & 0xFF) * w01 + (p11 & 0xFF) * w11) >> 16;
                gui_draw_pixel_alpha(px, py, (r << 16) | (g << 8) | b, (uint8_t)a);
            }
        }
    }
}
