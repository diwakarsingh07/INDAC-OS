#include "media_decoders.h"
#include "heap.h"
#include "string.h"
#include <string.h>
#include "gui.h"

/* ========================================================================= */
/*                          IMAGE DECODER SUBSYSTEM                          */
/* ========================================================================= */

#pragma pack(push, 1)
typedef struct {
    uint16_t signature;     // 'BM' (0x4D42)
    uint32_t file_size;
    uint16_t reserved1;
    uint16_t reserved2;
    uint32_t data_offset;
} bmp_file_header_t;

typedef struct {
    uint32_t header_size;
    int32_t  width;
    int32_t  height;
    uint16_t planes;
    uint16_t bpp;
    uint32_t compression;
    uint32_t image_size;
    int32_t  x_pixels_per_m;
    int32_t  y_pixels_per_m;
    uint32_t colors_used;
    uint32_t colors_important;
} bmp_info_header_t;

typedef struct {
    uint8_t  id_length;
    uint8_t  color_map_type;
    uint8_t  image_type;
    uint16_t color_map_origin;
    uint16_t color_map_length;
    uint8_t  color_map_depth;
    uint16_t x_origin;
    uint16_t y_origin;
    uint16_t width;
    uint16_t height;
    uint8_t  pixel_depth;
    uint8_t  image_descriptor;
} tga_header_t;
#pragma pack(pop)

image_t* image_create(uint32_t width, uint32_t height, uint32_t bpp) {
    if (width == 0 || height == 0) return NULL;
    
    image_t* img = (image_t*)kmalloc(sizeof(image_t));
    if (!img) return NULL;

    size_t pixel_bytes = (size_t)width * height * sizeof(uint32_t);
    img->pixels = (uint32_t*)kmalloc(pixel_bytes);
    if (!img->pixels) {
        kfree(img);
        return NULL;
    }

    img->width  = width;
    img->height = height;
    img->bpp    = (bpp == 24 || bpp == 32) ? bpp : 32;
    img->pitch  = width * sizeof(uint32_t);

    memset(img->pixels, 0, pixel_bytes);
    return img;
}

void image_free(image_t* img) {
    if (!img) return;
    if (img->pixels) {
        kfree(img->pixels);
        img->pixels = NULL;
    }
    kfree(img);
}

image_t* decode_bmp(const void* data, size_t size) {
    if (!data || size < (sizeof(bmp_file_header_t) + sizeof(bmp_info_header_t))) {
        return NULL;
    }

    const bmp_file_header_t* file_header = (const bmp_file_header_t*)data;
    if (file_header->signature != 0x4D42) {
        return NULL; // Not 'BM'
    }

    if (file_header->data_offset >= size) {
        return NULL;
    }

    const bmp_info_header_t* info_header = (const bmp_info_header_t*)((const uint8_t*)data + sizeof(bmp_file_header_t));
    if (info_header->bpp != 24 && info_header->bpp != 32) {
        return NULL; // Only 24bpp & 32bpp supported
    }

    if (info_header->compression != 0) {
        return NULL; // Uncompressed BI_RGB only
    }

    int32_t raw_w = info_header->width;
    int32_t raw_h = info_header->height;
    if (raw_w <= 0 || raw_w > 8192 || raw_h == 0) {
        return NULL;
    }

    uint32_t width = (uint32_t)raw_w;
    int is_bottom_up = (raw_h > 0);
    uint32_t height = (uint32_t)(is_bottom_up ? raw_h : -raw_h);
    if (height > 8192) return NULL;

    image_t* img = image_create(width, height, 32);
    if (!img) return NULL;

    const uint8_t* pixel_src = (const uint8_t*)data + file_header->data_offset;
    uint32_t bytes_per_src_pixel = info_header->bpp / 8;
    uint32_t row_stride = ((width * bytes_per_src_pixel) + 3) & ~3;

    for (uint32_t y = 0; y < height; y++) {
        uint32_t bmp_y = is_bottom_up ? (height - 1 - y) : y;
        size_t row_offset = (size_t)bmp_y * row_stride;
        
        if (file_header->data_offset + row_offset + (width * bytes_per_src_pixel) > size) {
            // Partial buffer safety
            break;
        }

        const uint8_t* row = pixel_src + row_offset;
        uint32_t* dst_row = img->pixels + (y * width);

        for (uint32_t x = 0; x < width; x++) {
            if (info_header->bpp == 24) {
                uint8_t b = row[x * 3 + 0];
                uint8_t g = row[x * 3 + 1];
                uint8_t r = row[x * 3 + 2];
                dst_row[x] = (0xFF << 24) | ((uint32_t)r << 16) | ((uint32_t)g << 8) | b;
            } else {
                uint8_t b = row[x * 4 + 0];
                uint8_t g = row[x * 4 + 1];
                uint8_t r = row[x * 4 + 2];
                uint8_t a = (row[x * 4 + 3] != 0) ? row[x * 4 + 3] : 0xFF;
                dst_row[x] = ((uint32_t)a << 24) | ((uint32_t)r << 16) | ((uint32_t)g << 8) | b;
            }
        }
    }

    return img;
}

image_t* decode_tga(const void* data, size_t size) {
    if (!data || size < sizeof(tga_header_t)) {
        return NULL;
    }

    const tga_header_t* header = (const tga_header_t*)data;
    if (header->color_map_type != 0) {
        return NULL; // True-color unmapped only
    }

    if (header->image_type != 2 && header->image_type != 10) {
        return NULL; // 2 = uncompressed true-color, 10 = RLE true-color
    }

    if (header->pixel_depth != 24 && header->pixel_depth != 32) {
        return NULL;
    }

    uint32_t width  = header->width;
    uint32_t height = header->height;
    if (width == 0 || width > 8192 || height == 0 || height > 8192) {
        return NULL;
    }

    image_t* img = image_create(width, height, 32);
    if (!img) return NULL;

    size_t data_offset = sizeof(tga_header_t) + header->id_length;
    if (data_offset >= size) {
        image_free(img);
        return NULL;
    }

    const uint8_t* src = (const uint8_t*)data + data_offset;
    const uint8_t* src_end = (const uint8_t*)data + size;
    uint32_t bytes_per_pixel = header->pixel_depth / 8;

    int top_down = (header->image_descriptor & 0x20) != 0;
    int right_to_left = (header->image_descriptor & 0x10) != 0;

    if (header->image_type == 2) {
        // Uncompressed true-color
        for (uint32_t y = 0; y < height; y++) {
            uint32_t target_y = top_down ? y : (height - 1 - y);
            for (uint32_t x = 0; x < width; x++) {
                uint32_t target_x = right_to_left ? (width - 1 - x) : x;
                if (src + bytes_per_pixel > src_end) break;

                uint8_t b = src[0];
                uint8_t g = src[1];
                uint8_t r = src[2];
                uint8_t a = (bytes_per_pixel == 4) ? src[3] : 0xFF;
                src += bytes_per_pixel;

                img->pixels[target_y * width + target_x] =
                    ((uint32_t)a << 24) | ((uint32_t)r << 16) | ((uint32_t)g << 8) | b;
            }
        }
    } else if (header->image_type == 10) {
        // RLE true-color
        uint32_t total_pixels = width * height;
        uint32_t current_pixel = 0;

        while (current_pixel < total_pixels && src < src_end) {
            uint8_t packet_header = *src++;
            uint32_t count = (packet_header & 0x7F) + 1;

            if (packet_header & 0x80) {
                // Run-Length Packet: repeat single pixel
                if (src + bytes_per_pixel > src_end) break;
                uint8_t b = src[0];
                uint8_t g = src[1];
                uint8_t r = src[2];
                uint8_t a = (bytes_per_pixel == 4) ? src[3] : 0xFF;
                src += bytes_per_pixel;

                uint32_t color = ((uint32_t)a << 24) | ((uint32_t)r << 16) | ((uint32_t)g << 8) | b;

                for (uint32_t i = 0; i < count && current_pixel < total_pixels; i++) {
                    uint32_t px = current_pixel % width;
                    uint32_t py = current_pixel / width;
                    uint32_t target_y = top_down ? py : (height - 1 - py);
                    uint32_t target_x = right_to_left ? (width - 1 - px) : px;
                    img->pixels[target_y * width + target_x] = color;
                    current_pixel++;
                }
            } else {
                // Raw Packet: sequence of distinct pixels
                for (uint32_t i = 0; i < count && current_pixel < total_pixels; i++) {
                    if (src + bytes_per_pixel > src_end) break;
                    uint8_t b = src[0];
                    uint8_t g = src[1];
                    uint8_t r = src[2];
                    uint8_t a = (bytes_per_pixel == 4) ? src[3] : 0xFF;
                    src += bytes_per_pixel;

                    uint32_t color = ((uint32_t)a << 24) | ((uint32_t)r << 16) | ((uint32_t)g << 8) | b;

                    uint32_t px = current_pixel % width;
                    uint32_t py = current_pixel / width;
                    uint32_t target_y = top_down ? py : (height - 1 - py);
                    uint32_t target_x = right_to_left ? (width - 1 - px) : px;
                    img->pixels[target_y * width + target_x] = color;
                    current_pixel++;
                }
            }
        }
    }

    return img;
}

image_format_t image_detect_format(const void* data, size_t size) {
    if (!data || size < 2) return IMAGE_FORMAT_UNKNOWN;

    const uint8_t* bytes = (const uint8_t*)data;
    if (bytes[0] == 'B' && bytes[1] == 'M') {
        return IMAGE_FORMAT_BMP;
    }

    if (size >= sizeof(tga_header_t)) {
        const tga_header_t* tga = (const tga_header_t*)data;
        if (tga->color_map_type == 0 &&
            (tga->image_type == 2 || tga->image_type == 10) &&
            (tga->pixel_depth == 24 || tga->pixel_depth == 32) &&
            tga->width > 0 && tga->height > 0) {
            return IMAGE_FORMAT_TGA;
        }
    }

    return IMAGE_FORMAT_UNKNOWN;
}

image_t* decode_image(const void* data, size_t size) {
    image_format_t fmt = image_detect_format(data, size);
    if (fmt == IMAGE_FORMAT_BMP) {
        return decode_bmp(data, size);
    } else if (fmt == IMAGE_FORMAT_TGA) {
        return decode_tga(data, size);
    }
    return NULL;
}

void image_draw(const image_t* img, int dest_x, int dest_y) {
    if (!img || !img->pixels) return;
    int scr_w = gui_get_width();
    int scr_h = gui_get_height();
    if (scr_w <= 0 || scr_h <= 0) return;

    for (uint32_t y = 0; y < img->height; y++) {
        int py = dest_y + (int)y;
        if (py < 0 || py >= scr_h) continue;

        const uint32_t* src_row = img->pixels + (y * img->width);
        for (uint32_t x = 0; x < img->width; x++) {
            int px = dest_x + (int)x;
            if (px < 0 || px >= scr_w) continue;

            uint32_t pixel = src_row[x];
            uint8_t alpha = (pixel >> 24) & 0xFF;
            if (alpha == 255) {
                gui_draw_pixel(px, py, pixel & 0x00FFFFFF);
            } else if (alpha > 0) {
                gui_draw_pixel_alpha(px, py, pixel & 0x00FFFFFF, alpha);
            }
        }
    }
}

void image_draw_scaled(const image_t* img, int dest_x, int dest_y, int dest_w, int dest_h) {
    if (!img || !img->pixels || dest_w <= 0 || dest_h <= 0) return;
    int scr_w = gui_get_width();
    int scr_h = gui_get_height();

    for (int y = 0; y < dest_h; y++) {
        int py = dest_y + y;
        if (py < 0 || py >= scr_h) continue;

        int src_y = (y * (int)img->height) / dest_h;
        const uint32_t* src_row = img->pixels + (src_y * img->width);

        for (int x = 0; x < dest_w; x++) {
            int px = dest_x + x;
            if (px < 0 || px >= scr_w) continue;

            int src_x = (x * (int)img->width) / dest_w;
            uint32_t pixel = src_row[src_x];
            uint8_t alpha = (pixel >> 24) & 0xFF;
            if (alpha == 255) {
                gui_draw_pixel(px, py, pixel & 0x00FFFFFF);
            } else if (alpha > 0) {
                gui_draw_pixel_alpha(px, py, pixel & 0x00FFFFFF, alpha);
            }
        }
    }
}

void image_draw_circle(const image_t* img, int center_x, int center_y, int radius) {
    if (!img || !img->pixels || radius <= 0) return;

    int start_x = center_x - (int)(img->width / 2);
    int start_y = center_y - (int)(img->height / 2);
    int r_sq = radius * radius;
    int scr_w = gui_get_width();
    int scr_h = gui_get_height();
    if (scr_w <= 0 || scr_h <= 0) return;

    for (uint32_t y = 0; y < img->height; y++) {
        int py = start_y + (int)y;
        if (py < 0 || py >= scr_h) continue;

        int dy = py - center_y;
        const uint32_t* src_row = img->pixels + (y * img->width);

        for (uint32_t x = 0; x < img->width; x++) {
            int px = start_x + (int)x;
            if (px < 0 || px >= scr_w) continue;

            int dx = px - center_x;
            if (dx * dx + dy * dy <= r_sq) {
                uint32_t pixel = src_row[x];
                uint8_t alpha = (pixel >> 24) & 0xFF;
                if (alpha == 255) {
                    gui_draw_pixel(px, py, pixel & 0x00FFFFFF);
                } else if (alpha > 0) {
                    gui_draw_pixel_alpha(px, py, pixel & 0x00FFFFFF, alpha);
                }
            }
        }
    }
}

/* ========================================================================= */
/*                       DOCUMENT & TEXT PARSER SUBSYSTEM                    */
/* ========================================================================= */

document_t* doc_create(const char* title, uint32_t lines_per_page) {
    document_t* doc = (document_t*)kmalloc(sizeof(document_t));
    if (!doc) return NULL;

    memset(doc, 0, sizeof(document_t));
    if (title) {
        strncpy(doc->title, title, sizeof(doc->title) - 1);
        doc->title[sizeof(doc->title) - 1] = '\0';
    } else {
        strcpy(doc->title, "Untitled Document");
    }

    doc->lines_per_page = (lines_per_page > 0) ? lines_per_page : DOC_DEFAULT_LINES_PER_PAGE;
    doc->page_capacity = 4;
    doc->pages = (doc_page_t*)kmalloc(doc->page_capacity * sizeof(doc_page_t));
    if (!doc->pages) {
        kfree(doc);
        return NULL;
    }
    memset(doc->pages, 0, doc->page_capacity * sizeof(doc_page_t));

    return doc;
}

void doc_free(document_t* doc) {
    if (!doc) return;

    if (doc->pages) {
        for (uint32_t p = 0; p < doc->page_count; p++) {
            doc_page_t* page = &doc->pages[p];
            if (page->lines) {
                for (uint32_t l = 0; l < page->line_count; l++) {
                    if (page->lines[l]) {
                        kfree(page->lines[l]);
                    }
                }
                kfree(page->lines);
            }
        }
        kfree(doc->pages);
    }

    if (doc->raw_buffer) {
        kfree(doc->raw_buffer);
    }

    kfree(doc);
}

int doc_add_new_page(document_t* doc) {
    if (!doc) return -1;

    if (doc->page_count >= doc->page_capacity) {
        uint32_t new_cap = doc->page_capacity * 2;
        doc_page_t* new_pages = (doc_page_t*)kmalloc(new_cap * sizeof(doc_page_t));
        if (!new_pages) return -1;

        memset(new_pages, 0, new_cap * sizeof(doc_page_t));
        memcpy(new_pages, doc->pages, doc->page_count * sizeof(doc_page_t));
        kfree(doc->pages);
        doc->pages = new_pages;
        doc->page_capacity = new_cap;
    }

    doc_page_t* page = &doc->pages[doc->page_count];
    page->line_capacity = doc->lines_per_page > 0 ? doc->lines_per_page : 32;
    page->lines = (char**)kmalloc(page->line_capacity * sizeof(char*));
    if (!page->lines) return -1;

    memset(page->lines, 0, page->line_capacity * sizeof(char*));
    page->line_count = 0;

    doc->page_count++;
    return (int)(doc->page_count - 1);
}

int doc_add_line(document_t* doc, const char* line) {
    if (!doc) return -1;

    if (doc->page_count == 0) {
        if (doc_add_new_page(doc) < 0) return -1;
    }

    doc_page_t* cur_page = &doc->pages[doc->page_count - 1];
    if (cur_page->line_count >= doc->lines_per_page) {
        if (doc_add_new_page(doc) < 0) return -1;
        cur_page = &doc->pages[doc->page_count - 1];
    }

    if (cur_page->line_count >= cur_page->line_capacity) {
        uint32_t new_cap = cur_page->line_capacity * 2;
        char** new_lines = (char**)kmalloc(new_cap * sizeof(char*));
        if (!new_lines) return -1;

        memset(new_lines, 0, new_cap * sizeof(char*));
        memcpy(new_lines, cur_page->lines, cur_page->line_count * sizeof(char*));
        kfree(cur_page->lines);
        cur_page->lines = new_lines;
        cur_page->line_capacity = new_cap;
    }

    size_t len = line ? strlen(line) : 0;
    char* copy = (char*)kmalloc(len + 1);
    if (!copy) return -1;

    if (line) {
        memcpy(copy, line, len);
    }
    copy[len] = '\0';

    cur_page->lines[cur_page->line_count++] = copy;
    doc->total_lines++;
    return 0;
}

int doc_load_text(document_t* doc, const char* text, size_t length) {
    if (!doc || !text || length == 0) return -1;

    char line_buf[DOC_MAX_LINE_LENGTH];
    size_t line_pos = 0;

    for (size_t i = 0; i < length; i++) {
        char c = text[i];

        // Form feed '\f' forces a page break
        if (c == '\f') {
            line_buf[line_pos] = '\0';
            doc_add_line(doc, line_buf);
            line_pos = 0;
            doc_add_new_page(doc);
            continue;
        }

        if (c == '\r') {
            // Check for \r\n
            if (i + 1 < length && text[i + 1] == '\n') {
                i++;
            }
            line_buf[line_pos] = '\0';
            
            // Explicit page break marker check
            if (strncmp(line_buf, "--- PAGE ---", 12) == 0 ||
                strncmp(line_buf, "=== PAGE ===", 12) == 0) {
                doc_add_new_page(doc);
            } else {
                doc_add_line(doc, line_buf);
            }
            line_pos = 0;
        } else if (c == '\n') {
            line_buf[line_pos] = '\0';
            if (strncmp(line_buf, "--- PAGE ---", 12) == 0 ||
                strncmp(line_buf, "=== PAGE ===", 12) == 0) {
                doc_add_new_page(doc);
            } else {
                doc_add_line(doc, line_buf);
            }
            line_pos = 0;
        } else {
            if (line_pos + 1 < DOC_MAX_LINE_LENGTH) {
                line_buf[line_pos++] = c;
            }
        }
    }

    // Flush any remaining characters in the last line
    if (line_pos > 0) {
        line_buf[line_pos] = '\0';
        doc_add_line(doc, line_buf);
    }

    return 0;
}

uint32_t doc_get_page_count(const document_t* doc) {
    return doc ? doc->page_count : 0;
}

uint32_t doc_get_page_line_count(const document_t* doc, uint32_t page_index) {
    if (!doc || page_index >= doc->page_count) return 0;
    return doc->pages[page_index].line_count;
}

const char* doc_get_line(const document_t* doc, uint32_t page_index, uint32_t line_index) {
    if (!doc || page_index >= doc->page_count) return NULL;
    if (line_index >= doc->pages[page_index].line_count) return NULL;
    return doc->pages[page_index].lines[line_index];
}
