#include "bmp.h"
#include "gui.h"

#pragma pack(push, 1)
typedef struct {
    uint16_t signature; // 'BM'
    uint32_t file_size;
    uint32_t reserved;
    uint32_t data_offset;
} bmp_file_header_t;

typedef struct {
    uint32_t header_size;
    int32_t width;
    int32_t height;
    uint16_t planes;
    uint16_t bpp;
    uint32_t compression;
    uint32_t image_size;
    int32_t x_pixels_per_m;
    int32_t y_pixels_per_m;
    uint32_t colors_used;
    uint32_t colors_important;
} bmp_info_header_t;
#pragma pack(pop)

// Integer square root for anti-aliased distance falloff (SerenityOS / ToaruOS style)
static uint32_t bmp_isqrt(uint32_t val) {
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

void bmp_draw(void* bmp_data, int center_x, int center_y) {
    if (!bmp_data) return;
    
    bmp_file_header_t* file_header = (bmp_file_header_t*)bmp_data;
    if (file_header->signature != 0x4D42) return; // Not 'BM'
    
    bmp_info_header_t* info_header = (bmp_info_header_t*)((uint8_t*)bmp_data + sizeof(bmp_file_header_t));
    
    if (info_header->bpp != 24 && info_header->bpp != 32) return;
    if (info_header->compression != 0) return;
    
    int width = info_header->width;
    int height = info_header->height;
    int is_bottom_up = 1;
    if (height < 0) {
        is_bottom_up = 0;
        height = -height;
    }
    
    uint8_t* pixel_data = (uint8_t*)bmp_data + file_header->data_offset;
    int row_stride = (width * (info_header->bpp / 8) + 3) & ~3;
    
    int start_x = center_x - (width / 2);
    int start_y = center_y - (height / 2);
    
    for (int y = 0; y < height; y++) {
        int bmp_y = is_bottom_up ? (height - 1 - y) : y;
        uint8_t* row = pixel_data + (bmp_y * row_stride);
        
        for (int x = 0; x < width; x++) {
            uint32_t color = 0;
            if (info_header->bpp == 24) {
                uint8_t b = row[x * 3 + 0];
                uint8_t g = row[x * 3 + 1];
                uint8_t r = row[x * 3 + 2];
                color = (r << 16) | (g << 8) | b;
            } else if (info_header->bpp == 32) {
                uint8_t b = row[x * 4 + 0];
                uint8_t g = row[x * 4 + 1];
                uint8_t r = row[x * 4 + 2];
                color = (r << 16) | (g << 8) | b;
            }
            gui_draw_pixel(start_x + x, start_y + y, color);
        }
    }
}

// Draws a BMP image scaled using 8-bit Fixed-Point Bilinear Interpolation (Zero-Float, Smooth Quality)
void bmp_draw_scaled(void* bmp_data, int dest_x, int dest_y, int dest_w, int dest_h) {
    if (!bmp_data || dest_w <= 0 || dest_h <= 0) return;
    
    bmp_file_header_t* header = (bmp_file_header_t*)bmp_data;
    if (header->signature != 0x4D42) return;
    
    bmp_info_header_t* info = (bmp_info_header_t*)((uint8_t*)bmp_data + sizeof(bmp_file_header_t));
    uint8_t* pixel_data = (uint8_t*)bmp_data + header->data_offset;
    
    int src_w = info->width;
    int src_h = info->height;
    int is_bottom_up = 1;
    if (src_h < 0) {
        is_bottom_up = 0;
        src_h = -src_h;
    }
    int bpp = info->bpp;
    if ((bpp != 24 && bpp != 32) || src_w <= 0 || src_h <= 0) return;
    
    int row_size = (src_w * (bpp / 8) + 3) & ~3;
    int bytes_per_pixel = bpp / 8;

    // 8-bit fixed point scaling ratios
    uint32_t x_ratio = ((uint32_t)(src_w - 1) << 8) / (uint32_t)(dest_w > 1 ? dest_w - 1 : 1);
    uint32_t y_ratio = ((uint32_t)(src_h - 1) << 8) / (uint32_t)(dest_h > 1 ? dest_h - 1 : 1);

    for (int y = 0; y < dest_h; y++) {
        uint32_t gy = (uint32_t)y * y_ratio;
        int sy0 = (int)(gy >> 8);
        int sy1 = (sy0 + 1 < src_h) ? sy0 + 1 : sy0;
        uint32_t fy = gy & 0xFF;
        uint32_t inv_fy = 256 - fy;

        int by0 = is_bottom_up ? (src_h - 1 - sy0) : sy0;
        int by1 = is_bottom_up ? (src_h - 1 - sy1) : sy1;
        uint8_t* row0 = pixel_data + (by0 * row_size);
        uint8_t* row1 = pixel_data + (by1 * row_size);

        for (int x = 0; x < dest_w; x++) {
            uint32_t gx = (uint32_t)x * x_ratio;
            int sx0 = (int)(gx >> 8);
            int sx1 = (sx0 + 1 < src_w) ? sx0 + 1 : sx0;
            uint32_t fx = gx & 0xFF;
            uint32_t inv_fx = 256 - fx;

            uint8_t* p00 = row0 + (sx0 * bytes_per_pixel);
            uint8_t* p10 = row0 + (sx1 * bytes_per_pixel);
            uint8_t* p01 = row1 + (sx0 * bytes_per_pixel);
            uint8_t* p11 = row1 + (sx1 * bytes_per_pixel);

            uint32_t w00 = inv_fx * inv_fy;
            uint32_t w10 = fx * inv_fy;
            uint32_t w01 = inv_fx * fy;
            uint32_t w11 = fx * fy;

            uint32_t b = (p00[0] * w00 + p10[0] * w10 + p01[0] * w01 + p11[0] * w11) >> 16;
            uint32_t g = (p00[1] * w00 + p10[1] * w10 + p01[1] * w01 + p11[1] * w11) >> 16;
            uint32_t r = (p00[2] * w00 + p10[2] * w10 + p01[2] * w01 + p11[2] * w11) >> 16;

            gui_draw_pixel(dest_x + x, dest_y + y, (r << 16) | (g << 8) | b);
        }
    }
}

// Draws a BMP image masked into a smooth Anti-Aliased Circle with radius 'r'
void bmp_draw_circle(void* bmp_data, int center_x, int center_y, int r) {
    if (!bmp_data || r <= 0) return;
    
    bmp_file_header_t* header = (bmp_file_header_t*)bmp_data;
    if (header->signature != 0x4D42) return;
    
    bmp_info_header_t* info = (bmp_info_header_t*)((uint8_t*)bmp_data + sizeof(bmp_file_header_t));
    uint8_t* pixel_data = (uint8_t*)bmp_data + header->data_offset;
    int width = info->width;
    int height = info->height;
    int is_bottom_up = 1;
    if (height < 0) {
        is_bottom_up = 0;
        height = -height;
    }
    int bpp = info->bpp;
    if ((bpp != 24 && bpp != 32) || width <= 0 || height <= 0) return;
    
    int row_size = (width * (bpp / 8) + 3) & ~3;
    int bytes_per_pixel = bpp / 8;

    int start_x = center_x - (width / 2);
    int start_y = center_y - (height / 2);

    // 8x fixed-point anti-aliasing boundary (r * 256)
    uint32_t r_fp = (uint32_t)r << 8;
    uint32_t r_outer_sq = (uint32_t)(r + 1) * (uint32_t)(r + 1);
    uint32_t r_inner_sq = (r > 1) ? (uint32_t)(r - 1) * (uint32_t)(r - 1) : 0;

    for (int y = 0; y < height; y++) {
        int draw_y = start_y + y;
        int dy = draw_y - center_y;
        int dy2 = dy * dy;
        if (dy2 > (int)r_outer_sq) continue;

        int bmp_y = is_bottom_up ? (height - 1 - y) : y;
        uint8_t* row = pixel_data + (bmp_y * row_size);

        for (int x = 0; x < width; x++) {
            int draw_x = start_x + x;
            int dx = draw_x - center_x;
            uint32_t d2 = (uint32_t)(dx * dx + dy2);

            if (d2 <= r_inner_sq) {
                uint8_t* p = row + (x * bytes_per_pixel);
                uint32_t color = ((uint32_t)p[2] << 16) | ((uint32_t)p[1] << 8) | p[0];
                gui_draw_pixel(draw_x, draw_y, color);
            } else if (d2 <= r_outer_sq) {
                // Smooth subpixel anti-aliased edge
                uint32_t dist_fp = bmp_isqrt(d2 << 16);
                if (dist_fp < r_fp + 256) {
                    uint8_t alpha = 255;
                    if (dist_fp > r_fp) {
                        uint32_t diff = dist_fp - r_fp;
                        alpha = (diff < 256) ? (uint8_t)(255 - diff) : 0;
                    }
                    if (alpha > 0) {
                        uint8_t* p = row + (x * bytes_per_pixel);
                        uint32_t color = ((uint32_t)p[2] << 16) | ((uint32_t)p[1] << 8) | p[0];
                        gui_draw_pixel_alpha(draw_x, draw_y, color, alpha);
                    }
                }
            }
        }
    }
}
