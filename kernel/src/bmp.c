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

void bmp_draw(void* bmp_data, int center_x, int center_y) {
    if (!bmp_data) return;
    
    bmp_file_header_t* file_header = (bmp_file_header_t*)bmp_data;
    if (file_header->signature != 0x4D42) return; // Not 'BM'
    
    bmp_info_header_t* info_header = (bmp_info_header_t*)((uint8_t*)bmp_data + sizeof(bmp_file_header_t));
    
    if (info_header->bpp != 24 && info_header->bpp != 32) return; // Only support 24-bit and 32-bit for now
    if (info_header->compression != 0) return; // No compression supported
    
    int width = info_header->width;
    int height = info_header->height;
    int is_bottom_up = 1;
    if (height < 0) {
        is_bottom_up = 0;
        height = -height;
    }
    
    uint8_t* pixel_data = (uint8_t*)bmp_data + file_header->data_offset;
    
    int row_stride = (width * (info_header->bpp / 8) + 3) & ~3; // 4-byte aligned
    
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
                // Ignore alpha for now
                color = (r << 16) | (g << 8) | b;
            }
            gui_draw_pixel(start_x + x, start_y + y, color);
        }
    }
}

// Draws a BMP image but masked into a circle with radius 'r'
void bmp_draw_circle(void* bmp_data, int center_x, int center_y, int r);

// Draws a BMP image scaled to fill a specific width and height at (x, y)
void bmp_draw_scaled(void* bmp_data, int dest_x, int dest_y, int dest_w, int dest_h) {
    if (!bmp_data) return;
    
    bmp_file_header_t* header = (bmp_file_header_t*)bmp_data;
    if (header->signature != 0x4D42) return;
    
    bmp_info_header_t* info = (bmp_info_header_t*)((uint8_t*)bmp_data + sizeof(bmp_file_header_t));
    uint8_t* pixel_data = (uint8_t*)bmp_data + header->data_offset;
    
    int src_w = info->width;
    int src_h = info->height;
    int bpp = info->bpp;
    
    if (bpp != 24 && bpp != 32) return;
    
    int row_size = (src_w * (bpp / 8) + 3) & ~3;
    int bytes_per_pixel = bpp / 8;
    
    for (int y = 0; y < dest_h; y++) {
        // Nearest neighbor interpolation for Y
        int src_y = (y * src_h) / dest_h;
        // BMP is bottom-up
        int bmp_y = src_h - 1 - src_y;
        
        uint8_t* row_ptr = pixel_data + (bmp_y * row_size);
        
        for (int x = 0; x < dest_w; x++) {
            // Nearest neighbor interpolation for X
            int src_x = (x * src_w) / dest_w;
            
            uint8_t* ptr = row_ptr + (src_x * bytes_per_pixel);
            uint8_t b = ptr[0];
            uint8_t g = ptr[1];
            uint8_t r = ptr[2];
            
            uint32_t color = (r << 16) | (g << 8) | b;
            gui_draw_pixel(dest_x + x, dest_y + y, color);
        }
    }
}

void bmp_draw_circle(void* bmp_data, int center_x, int center_y, int r) {
    if (!bmp_data) return;
    
    bmp_file_header_t* header = (bmp_file_header_t*)bmp_data;
    if (header->signature != 0x4D42) {
        return; // Not a valid BMP
    }
    
    bmp_info_header_t* info = (bmp_info_header_t*)((uint8_t*)bmp_data + sizeof(bmp_file_header_t));
    
    uint8_t* pixel_data = (uint8_t*)bmp_data + header->data_offset;
    int width = info->width;
    int height = info->height;
    int bpp = info->bpp;
    
    int row_size = (width * (bpp / 8) + 3) & ~3;
    
    int start_x = center_x - (width / 2);
    int start_y = center_y - (height / 2);
    
    int r_sq = r * r;
    
    if (bpp == 24 || bpp == 32) {
        int bytes_per_pixel = bpp / 8;
        uint8_t* ptr = pixel_data;
        int padding = row_size - (width * bytes_per_pixel);
        
        for (int y = height - 1; y >= 0; y--) {
            for (int x = 0; x < width; x++) {
                uint8_t b = *ptr++;
                uint8_t g = *ptr++;
                uint8_t r_col = *ptr++;
                if (bpp == 32) ptr++; // Alpha
                
                uint32_t color = (r_col << 16) | (g << 8) | b;
                
                int draw_x = start_x + x;
                int draw_y = start_y + y;
                
                int dx = draw_x - center_x;
                int dy = draw_y - center_y;
                
                if ((dx * dx + dy * dy) <= r_sq) {
                    gui_draw_pixel(draw_x, draw_y, color);
                }
            }
            ptr += padding;
        }
    }
}


