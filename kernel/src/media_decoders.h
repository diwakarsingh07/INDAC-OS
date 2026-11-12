#pragma once
#include <stdint.h>
#include <stddef.h>
#include <stdbool.h>
#include "string.h"

/* ========================================================================= */
/*                          IMAGE DECODER SUBSYSTEM                          */
/* ========================================================================= */

typedef enum {
    IMAGE_FORMAT_UNKNOWN = 0,
    IMAGE_FORMAT_BMP,
    IMAGE_FORMAT_TGA
} image_format_t;

typedef struct {
    uint32_t width;
    uint32_t height;
    uint32_t bpp;         // Bits per pixel (usually 32 for ARGB: 0xAARRGGBB)
    uint32_t pitch;       // Row pitch in bytes (width * sizeof(uint32_t))
    uint32_t* pixels;     // 32-bit ARGB pixel buffer (0xAARRGGBB, row-major)
} image_t;

// Image lifecycle
image_t* image_create(uint32_t width, uint32_t height, uint32_t bpp);
void image_free(image_t* img);

// Format-specific decoders (pure integer arithmetic)
image_t* decode_bmp(const void* data, size_t size);
image_t* decode_tga(const void* data, size_t size);

// Format detection & unified decoder
image_format_t image_detect_format(const void* data, size_t size);
image_t* decode_image(const void* data, size_t size);

// GUI Rendering helpers (integer Bresenham / nearest-neighbor)
void image_draw(const image_t* img, int dest_x, int dest_y);
void image_draw_scaled(const image_t* img, int dest_x, int dest_y, int dest_w, int dest_h);
void image_draw_circle(const image_t* img, int center_x, int center_y, int radius);

/* ========================================================================= */
/*                       DOCUMENT & TEXT PARSER SUBSYSTEM                    */
/* ========================================================================= */

#define DOC_DEFAULT_LINES_PER_PAGE 40
#define DOC_MAX_LINE_LENGTH        512

typedef struct {
    char** lines;
    uint32_t line_count;
    uint32_t line_capacity;
} doc_page_t;

typedef struct {
    char title[64];
    doc_page_t* pages;
    uint32_t page_count;
    uint32_t page_capacity;
    uint32_t total_lines;
    uint32_t lines_per_page;
    char* raw_buffer;
    size_t raw_size;
} document_t;

// Document lifecycle
document_t* doc_create(const char* title, uint32_t lines_per_page);
void doc_free(document_t* doc);

// Document parser & builder
int doc_load_text(document_t* doc, const char* text, size_t length);
int doc_add_line(document_t* doc, const char* line);
int doc_add_new_page(document_t* doc);

// Document query API
uint32_t doc_get_page_count(const document_t* doc);
uint32_t doc_get_page_line_count(const document_t* doc, uint32_t page_index);
const char* doc_get_line(const document_t* doc, uint32_t page_index, uint32_t line_index);
