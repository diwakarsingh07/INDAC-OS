#include "app_viewer.h"
#include "gui.h"
#include "wm.h"
#include "string.h"
#include <string.h>
#include "bmp.h"
#include <stdbool.h>
#include <stdint.h>
#include <stddef.h>

extern void itoa(int value, char* str, int base);
extern void* get_limine_module(const char* name, uint32_t* size_out);

// ============================================================================
// IMAGE VIEWER IMPLEMENTATION
// ============================================================================

typedef enum {
    IMG_ZOOM_FIT = 0,
    IMG_ZOOM_1X  = 1,
    IMG_ZOOM_2X  = 2
} img_zoom_t;

typedef struct {
    char filename[48];
    void* raw_data;
    uint32_t file_size;
    int src_width;
    int src_height;
    int bpp;
    img_zoom_t zoom;
    int pan_x;
    int pan_y;
    bool is_bmp;
} image_viewer_state_t;

static image_viewer_state_t g_img_state;

// Helper to copy strings safely
static void str_copy(char* dst, const char* src, int max_len) {
    int i = 0;
    while (src && src[i] && i < max_len - 1) {
        dst[i] = src[i];
        i++;
    }
    dst[i] = '\0';
}

static void img_parse_metadata(image_viewer_state_t* st) {
    st->src_width = 320;
    st->src_height = 240;
    st->bpp = 24;
    st->is_bmp = false;

    if (!st->raw_data || st->file_size < 54) return;

    uint8_t* p = (uint8_t*)st->raw_data;
    if (p[0] == 'B' && p[1] == 'M') {
        st->is_bmp = true;
        // DIB Header width & height
        int32_t w = *(int32_t*)(p + 18);
        int32_t h = *(int32_t*)(p + 22);
        if (h < 0) h = -h;
        uint16_t bits = *(uint16_t*)(p + 28);
        if (w > 0 && h > 0) {
            st->src_width = w;
            st->src_height = h;
            st->bpp = (bits > 0) ? bits : 24;
        }
    }
}

void app_viewer_image_init(window_t* win, const char* filename) {
    if (!win) return;
    win->draw = app_viewer_image_draw;
    win->click = app_viewer_image_click;
    win->keyboard = app_viewer_image_keyboard;

    str_copy(g_img_state.filename, filename ? filename : "image.bmp", sizeof(g_img_state.filename));
    g_img_state.zoom = IMG_ZOOM_FIT;
    g_img_state.pan_x = 0;
    g_img_state.pan_y = 0;

    // Fetch data from Limine module
    uint32_t sz = 0;
    g_img_state.raw_data = get_limine_module(g_img_state.filename, &sz);
    g_img_state.file_size = sz;

    img_parse_metadata(&g_img_state);
}

// Procedural test pattern if BMP is not loaded
static void draw_procedural_artwork(int x, int y, int w, int h) {
    // Draw an aesthetic sunset horizon pattern with pure integer math
    gui_draw_gradient_rect(x, y, w, (h * 3) / 5, 0x001A0B2E, 0x00D94B76, 255);
    gui_draw_gradient_rect(x, y + (h * 3) / 5, w, (h * 2) / 5, 0x00101432, 0x00060919, 255);

    // Glowing sun
    int sun_cx = x + w / 2;
    int sun_cy = y + (h * 3) / 5 - 20;
    int sun_r = (w < h ? w : h) / 6;
    for (int r = sun_r; r > 0; r--) {
        uint32_t sun_col = 0x00FFE066;
        if (r > (sun_r * 2) / 3) sun_col = 0x00FF8E53;
        gui_draw_circle(sun_cx, sun_cy, r, sun_col);
    }

    // Grid lines for retro synthwave plane
    int horizon_y = y + (h * 3) / 5;
    for (int step = 0; step < 6; step++) {
        int gy = horizon_y + (step * step * (h / 5)) / 25;
        if (gy < y + h) {
            gui_draw_line(x, gy, x + w, gy, 0x0000E5FF);
        }
    }
}

void app_viewer_image_draw(window_t* win) {
    if (!win) return;

    // 1. Dark Acrylic Viewport Background
    gui_draw_gradient_rounded_rect(win->x, win->y, win->width, win->height, 12, 0x00161924, 0x000E1017, 245);
    gui_draw_line(win->x + 12, win->y, win->x + win->width - 12, win->y, 0x00323C52);

    // 2. Top Header & Metadata Pill
    gui_draw_gradient_rounded_rect(win->x + 12, win->y + 10, win->width - 24, 32, 8, 0x001F2536, 0x00141824, 220);
    gui_draw_text16(g_img_state.filename, win->x + 24, win->y + 18, 0x0000E5FF);

    // Metadata details: WxH bpp (size)
    char meta_str[64];
    char w_str[12], h_str[12], bpp_str[8], sz_str[12];
    itoa(g_img_state.src_width, w_str, 10);
    itoa(g_img_state.src_height, h_str, 10);
    itoa(g_img_state.bpp, bpp_str, 10);
    itoa((int)(g_img_state.file_size / 1024), sz_str, 10);

    int m_idx = 0;
    int k = 0;
    while (w_str[k]) meta_str[m_idx++] = w_str[k++];
    meta_str[m_idx++] = 'x';
    k = 0;
    while (h_str[k]) meta_str[m_idx++] = h_str[k++];
    meta_str[m_idx++] = ' ';
    k = 0;
    while (bpp_str[k]) meta_str[m_idx++] = bpp_str[k++];
    meta_str[m_idx++] = 'b'; meta_str[m_idx++] = 'p'; meta_str[m_idx++] = 'p';
    meta_str[m_idx++] = ' '; meta_str[m_idx++] = '(';
    k = 0;
    while (sz_str[k]) meta_str[m_idx++] = sz_str[k++];
    meta_str[m_idx++] = ' '; meta_str[m_idx++] = 'K'; meta_str[m_idx++] = 'B'; meta_str[m_idx++] = ')';
    meta_str[m_idx] = '\0';

    int meta_w = gui_text16_width(meta_str);
    int meta_x = win->x + win->width - 32 - meta_w;
    gui_draw_text16(meta_str, meta_x, win->y + 18, 0x009EABB8);

    // 3. Center Canvas Bounds
    int canv_x = win->x + 16;
    int canv_y = win->y + 50;
    int canv_w = win->width - 32;
    int canv_h = win->height - 110;

    // Canvas Frame & Subtle Dark Grid
    gui_draw_rect(canv_x, canv_y, canv_w, canv_h, 0x000A0C11);
    gui_draw_line(canv_x, canv_y, canv_x + canv_w, canv_y, 0x00202636);
    gui_draw_line(canv_x, canv_y + canv_h, canv_x + canv_w, canv_y + canv_h, 0x00202636);

    // Aspect-Ratio Scaling (Pure Integer Math, Zero Floats!)
    int draw_w = 0, draw_h = 0;
    int src_w = g_img_state.src_width;
    int src_h = g_img_state.src_height;
    if (src_w <= 0) src_w = 320;
    if (src_h <= 0) src_h = 240;

    if (g_img_state.zoom == IMG_ZOOM_FIT) {
        if (src_w * canv_h > canv_w * src_h) {
            draw_w = canv_w;
            draw_h = (src_h * canv_w) / src_w;
        } else {
            draw_h = canv_h;
            draw_w = (src_w * canv_h) / src_h;
        }
    } else if (g_img_state.zoom == IMG_ZOOM_1X) {
        draw_w = src_w;
        draw_h = src_h;
    } else if (g_img_state.zoom == IMG_ZOOM_2X) {
        draw_w = src_w * 2;
        draw_h = src_h * 2;
    }

    int draw_x = canv_x + (canv_w - draw_w) / 2 + g_img_state.pan_x;
    int draw_y = canv_y + (canv_h - draw_h) / 2 + g_img_state.pan_y;

    if (g_img_state.is_bmp && g_img_state.raw_data) {
        bmp_draw_scaled(g_img_state.raw_data, draw_x, draw_y, draw_w, draw_h);
    } else {
        draw_procedural_artwork(draw_x, draw_y, draw_w, draw_h);
    }

    // 4. Floating Glass Control Capsule at Bottom
    int cap_w = 280;
    int cap_h = 36;
    int cap_x = win->x + (win->width / 2) - (cap_w / 2);
    int cap_y = win->y + win->height - 48;

    gui_draw_shadow_rect(cap_x - 4, cap_y - 2, cap_w + 8, cap_h + 4, 12, 0x00000000, 160);
    gui_draw_gradient_rounded_rect(cap_x, cap_y, cap_w, cap_h, 16, 0x0022293C, 0x00131722, 235);
    gui_draw_line(cap_x + 16, cap_y, cap_x + cap_w - 16, cap_y, 0x004A597E);

    // Buttons inside capsule: [- Zoom Out]  [Fit]  [+ Zoom In]  [1:1]
    int btn_y = cap_y + 6;
    // Button 0: Zoom Out [-]
    gui_draw_gradient_rounded_rect(cap_x + 10, btn_y, 50, 24, 6, 0x002D364F, 0x001C2232, 220);
    gui_draw_text16("-", cap_x + 31, btn_y + 4, 0x00FFFFFF);

    // Button 1: Fit [Fit]
    uint32_t fit_bg1 = (g_img_state.zoom == IMG_ZOOM_FIT) ? 0x000078D4 : 0x002D364F;
    uint32_t fit_bg2 = (g_img_state.zoom == IMG_ZOOM_FIT) ? 0x00004E8C : 0x001C2232;
    gui_draw_gradient_rounded_rect(cap_x + 68, btn_y, 64, 24, 6, fit_bg1, fit_bg2, 230);
    gui_draw_text16("Fit", cap_x + 88, btn_y + 4, 0x00FFFFFF);

    // Button 2: Zoom In [+]
    gui_draw_gradient_rounded_rect(cap_x + 140, btn_y, 50, 24, 6, 0x002D364F, 0x001C2232, 220);
    gui_draw_text16("+", cap_x + 161, btn_y + 4, 0x00FFFFFF);

    // Button 3: 1:1 [1:1]
    uint32_t orig_bg1 = (g_img_state.zoom == IMG_ZOOM_1X) ? 0x000078D4 : 0x002D364F;
    uint32_t orig_bg2 = (g_img_state.zoom == IMG_ZOOM_1X) ? 0x00004E8C : 0x001C2232;
    gui_draw_gradient_rounded_rect(cap_x + 198, btn_y, 70, 24, 6, orig_bg1, orig_bg2, 230);
    gui_draw_text16("1:1", cap_x + 221, btn_y + 4, 0x00FFFFFF);
}

void app_viewer_image_click(window_t* win, int local_x, int local_y) {
    if (!win) return;

    int cap_w = 280;
    int cap_h = 36;
    int cap_x = (win->width / 2) - (cap_w / 2);
    int cap_y = win->height - 48;

    if (local_y >= cap_y && local_y <= cap_y + cap_h) {
        // Zoom Out [-]
        if (local_x >= cap_x + 10 && local_x <= cap_x + 60) {
            if (g_img_state.zoom == IMG_ZOOM_2X) g_img_state.zoom = IMG_ZOOM_1X;
            else g_img_state.zoom = IMG_ZOOM_FIT;
            g_img_state.pan_x = 0; g_img_state.pan_y = 0;
            return;
        }
        // Fit [Fit]
        if (local_x >= cap_x + 68 && local_x <= cap_x + 132) {
            g_img_state.zoom = IMG_ZOOM_FIT;
            g_img_state.pan_x = 0; g_img_state.pan_y = 0;
            return;
        }
        // Zoom In [+]
        if (local_x >= cap_x + 140 && local_x <= cap_x + 190) {
            if (g_img_state.zoom == IMG_ZOOM_FIT) g_img_state.zoom = IMG_ZOOM_1X;
            else g_img_state.zoom = IMG_ZOOM_2X;
            return;
        }
        // 1:1 [1:1]
        if (local_x >= cap_x + 198 && local_x <= cap_x + 268) {
            g_img_state.zoom = IMG_ZOOM_1X;
            g_img_state.pan_x = 0; g_img_state.pan_y = 0;
            return;
        }
    }
}

void app_viewer_image_keyboard(window_t* win, char c) {
    if (!win) return;
    if (c == '+' || c == '=') {
        if (g_img_state.zoom == IMG_ZOOM_FIT) g_img_state.zoom = IMG_ZOOM_1X;
        else g_img_state.zoom = IMG_ZOOM_2X;
    } else if (c == '-' || c == '_') {
        if (g_img_state.zoom == IMG_ZOOM_2X) g_img_state.zoom = IMG_ZOOM_1X;
        else g_img_state.zoom = IMG_ZOOM_FIT;
    } else if (c == '0' || c == 'f' || c == 'F') {
        g_img_state.zoom = IMG_ZOOM_FIT;
        g_img_state.pan_x = 0; g_img_state.pan_y = 0;
    } else if (c == '1') {
        g_img_state.zoom = IMG_ZOOM_1X;
        g_img_state.pan_x = 0; g_img_state.pan_y = 0;
    }
}

window_t* app_viewer_open_image(const char* filename) {
    char title_buf[80];
    str_copy(title_buf, "Photos - ", sizeof(title_buf));
    str_copy(title_buf + 9, filename ? filename : "image.bmp", sizeof(title_buf) - 9);

    window_t* win = wm_create_window(580, 420, title_buf);
    if (win) {
        win->x = 140;
        win->y = 70;
        app_viewer_image_init(win, filename);
    }
    return win;
}


// ============================================================================
// DOCUMENT READER IMPLEMENTATION
// ============================================================================

#define MAX_DOC_LINES 128
#define MAX_DOC_LINE_LEN 96

typedef struct {
    char filename[48];
    char lines[MAX_DOC_LINES][MAX_DOC_LINE_LEN];
    int line_count;
    int scroll_line;
    int font_scale;
    bool word_wrap;
} doc_reader_state_t;

static doc_reader_state_t g_doc_state;

static void doc_add_line(doc_reader_state_t* st, const char* str) {
    if (st->line_count >= MAX_DOC_LINES) return;
    str_copy(st->lines[st->line_count], str, MAX_DOC_LINE_LEN);
    st->line_count++;
}

static void doc_load_content(doc_reader_state_t* st, const char* filename) {
    st->line_count = 0;
    st->scroll_line = 0;
    st->font_scale = 1;
    st->word_wrap = true;
    str_copy(st->filename, filename ? filename : "readme.txt", sizeof(st->filename));

    // Try loading Limine module if it exists
    uint32_t sz = 0;
    char* mod_data = (char*)get_limine_module(st->filename, &sz);
    if (mod_data && sz > 0) {
        char temp_line[MAX_DOC_LINE_LEN];
        int t_idx = 0;
        for (uint32_t i = 0; i < sz && st->line_count < MAX_DOC_LINES; i++) {
            char c = mod_data[i];
            if (c == '\r') continue;
            if (c == '\n') {
                temp_line[t_idx] = '\0';
                doc_add_line(st, temp_line);
                t_idx = 0;
            } else if (t_idx < MAX_DOC_LINE_LEN - 1) {
                temp_line[t_idx++] = c;
            }
        }
        if (t_idx > 0 && st->line_count < MAX_DOC_LINES) {
            temp_line[t_idx] = '\0';
            doc_add_line(st, temp_line);
        }
        return;
    }

    // Default rich sample documents
    if (strcmp(st->filename, "limine.cfg") == 0) {
        doc_add_line(st, "# Limine Bootloader Configuration File");
        doc_add_line(st, "timeout: 3");
        doc_add_line(st, "");
        doc_add_line(st, "/IndacOS Modern Kernel");
        doc_add_line(st, "    protocol: limine");
        doc_add_line(st, "    path: boot():/boot/kernel");
        doc_add_line(st, "    module_path: boot():/wall.bmp");
        doc_add_line(st, "    module_path: boot():/avatar.bmp");
        doc_add_line(st, "    module_path: boot():/logo1.bmp");
        doc_add_line(st, "    module_path: boot():/test_app.elf");
        doc_add_line(st, "    module_path: boot():/doom.elf");
    } else if (strcmp(st->filename, "drivers.cfg") == 0) {
        doc_add_line(st, "[GPU_CONFIG]");
        doc_add_line(st, "driver = virtio-gpu");
        doc_add_line(st, "oasis_dma = enabled");
        doc_add_line(st, "backbuffer = double_buffered");
        doc_add_line(st, "");
        doc_add_line(st, "[STORAGE_CONFIG]");
        doc_add_line(st, "controller = ahci_sata");
        doc_add_line(st, "filesystem = fat32");
        doc_add_line(st, "cluster_cache = 64KB");
        doc_add_line(st, "");
        doc_add_line(st, "[INPUT_CONFIG]");
        doc_add_line(st, "mouse_rate = 60Hz");
        doc_add_line(st, "kbd_scancode_set = 2");
    } else if (strcmp(st->filename, "system.log") == 0) {
        doc_add_line(st, "[0.000100] [BOOT] IndacOS x86_64 Long Mode Initialized.");
        doc_add_line(st, "[0.001420] [PMM] Usable Physical Memory: 2048 MB.");
        doc_add_line(st, "[0.002810] [VMM] Recursive PML4 Paging Active.");
        doc_add_line(st, "[0.005120] [PCI] Bus scan completed. 8 devices enumerated.");
        doc_add_line(st, "[0.008940] [AHCI] SATA Controller found at PCI 00:1F.2.");
        doc_add_line(st, "[0.012300] [FAT32] Volume mounted: 'INDACOS' (Drive C:).");
        doc_add_line(st, "[0.016700] [GPU] VirtIO 1.0 OASIS Hardware Framebuffer ready.");
        doc_add_line(st, "[0.021000] [WM] Desktop Compositor started at 60 FPS.");
    } else {
        doc_add_line(st, "# ==================================================");
        doc_add_line(st, "# INDACOS - MULTIMEDIA & FLUENT DESKTOP ARCHITECTURE");
        doc_add_line(st, "# ==================================================");
        doc_add_line(st, "");
        doc_add_line(st, "IndacOS is an advanced 64-bit operating system engineered");
        doc_add_line(st, "with a Windows 11 Fluent glassmorphism desktop environment.");
        doc_add_line(st, "");
        doc_add_line(st, "Key Features:");
        doc_add_line(st, "* Pure-integer graphics engine: Zero floats, zero SSE.");
        doc_add_line(st, "* Double-buffered 60 FPS dirty-rectangle compositor.");
        doc_add_line(st, "* Windows 11 Fluent File Manager with Grid & List views.");
        doc_add_line(st, "* Universal Image Viewer with aspect-ratio preservation.");
        doc_add_line(st, "* Native DOOM gaming engine pipeline (320x200 -> 640x400).");
        doc_add_line(st, "* VirtIO-GPU OASIS hardware acceleration.");
        doc_add_line(st, "");
        doc_add_line(st, "Keyboard Shortcuts:");
        doc_add_line(st, "- Arrow Up / Down : Scroll lines");
        doc_add_line(st, "- Page Up / Down  : Scroll full page");
        doc_add_line(st, "- Key '+' / '-'   : Change typography scale");
    }
}

void app_viewer_doc_init(window_t* win, const char* filename) {
    if (!win) return;
    win->draw = app_viewer_doc_draw;
    win->click = app_viewer_doc_click;
    win->keyboard = app_viewer_doc_keyboard;

    doc_load_content(&g_doc_state, filename);
}

void app_viewer_doc_draw(window_t* win) {
    if (!win) return;

    // 1. Sleek Glass Acrylic Background
    gui_draw_gradient_rounded_rect(win->x, win->y, win->width, win->height, 12, 0x00161822, 0x000E0F16, 245);
    gui_draw_line(win->x + 12, win->y, win->x + win->width - 12, win->y, 0x0032394E);

    // 2. Top Page Toolbar
    gui_draw_gradient_rounded_rect(win->x + 10, win->y + 8, win->width - 20, 32, 6, 0x001D2232, 0x00131722, 220);
    gui_draw_line(win->x + 10, win->y + 40, win->x + win->width - 10, win->y + 40, 0x002B3248);

    // Document Badge [DOC] & File Path
    gui_draw_rounded_rect(win->x + 18, win->y + 14, 40, 20, 4, 0x001E88E5, 220);
    gui_draw_text16("DOC", win->x + 24, win->y + 16, 0x00FFFFFF);
    gui_draw_text16(g_doc_state.filename, win->x + 66, win->y + 16, 0x0000E5FF);

    // Right Toolbar Controls: [Zoom: 1x/2x] & Line Count
    char l_str[12];
    itoa(g_doc_state.line_count, l_str, 10);
    char cnt_buf[32];
    int c_idx = 0;
    cnt_buf[c_idx++] = 'L'; cnt_buf[c_idx++] = 'i'; cnt_buf[c_idx++] = 'n'; cnt_buf[c_idx++] = 'e'; cnt_buf[c_idx++] = 's'; cnt_buf[c_idx++] = ':'; cnt_buf[c_idx++] = ' ';
    int q = 0; while (l_str[q]) cnt_buf[c_idx++] = l_str[q++];
    cnt_buf[c_idx] = '\0';

    int cnt_w = gui_text16_width(cnt_buf);
    int cnt_x = win->x + win->width - 28 - cnt_w;
    gui_draw_text16(cnt_buf, cnt_x, win->y + 16, 0x008899AA);

    // 3. Line Number Gutter on Left
    int gutter_w = 44;
    int content_y = win->y + 46;
    int content_h = win->height - 56;
    gui_draw_rect(win->x + 10, content_y, gutter_w, content_h, 0x0010121A);
    gui_draw_line(win->x + 10 + gutter_w, content_y, win->x + 10 + gutter_w, content_y + content_h, 0x00262C3E);

    // 4. Render Formatted Lines
    int visible_lines = content_h / 20;
    int text_x = win->x + 10 + gutter_w + 12;

    for (int i = 0; i < visible_lines; i++) {
        int line_idx = g_doc_state.scroll_line + i;
        if (line_idx >= g_doc_state.line_count) break;

        int line_y = content_y + 4 + (i * 20);

        // Render line number in gutter
        char num_str[8];
        itoa(line_idx + 1, num_str, 10);
        int n_w = gui_text16_width(num_str);
        int num_x = win->x + 10 + gutter_w - 8 - n_w;
        gui_draw_text16(num_str, num_x, line_y, 0x00556678);

        // Highlight active line row subtly
        if (i == 0) {
            gui_draw_rounded_rect(text_x - 6, line_y - 2, win->width - gutter_w - 56, 18, 4, 0x0000E5FF, 15);
        }

        const char* l_text = g_doc_state.lines[line_idx];

        // Formatted typography color selection
        uint32_t col = 0x00E0E0E0; // Standard text off-white
        if (l_text[0] == '#' || (l_text[0] == '/' && l_text[1] == '/')) {
            col = 0x0078909C; // Comment / Slate
        } else if (l_text[0] == '[') {
            col = 0x00FFB300; // Section header / Gold
        } else if (l_text[0] == '*' || l_text[0] == '-') {
            col = 0x0000E676; // Bullet point / Emerald
        }

        gui_draw_text16(l_text, text_x, line_y, col);
    }

    // 5. Scrollbar Track & Slider on Right
    int bar_x = win->x + win->width - 20;
    int bar_y = content_y + 4;
    int bar_w = 8;
    int bar_h = content_h - 8;

    gui_draw_rounded_rect(bar_x, bar_y, bar_w, bar_h, 4, 0x00151822, 200);

    if (g_doc_state.line_count > visible_lines) {
        int thumb_h = (bar_h * visible_lines) / g_doc_state.line_count;
        if (thumb_h < 18) thumb_h = 18;
        int max_scroll = g_doc_state.line_count - visible_lines;
        int thumb_y = bar_y + (g_doc_state.scroll_line * (bar_h - thumb_h)) / (max_scroll > 0 ? max_scroll : 1);

        gui_draw_rounded_rect(bar_x, thumb_y, bar_w, thumb_h, 4, 0x004A5570, 240);
    }
}

void app_viewer_doc_click(window_t* win, int local_x, int local_y) {
    if (!win) return;

    int content_y = 46;
    int content_h = win->height - 56;
    int bar_x = win->width - 20;

    // Click on scrollbar
    if (local_x >= bar_x - 4 && local_x <= bar_x + 16 && local_y >= content_y && local_y <= content_y + content_h) {
        int visible_lines = content_h / 20;
        int max_scroll = g_doc_state.line_count - visible_lines;
        if (max_scroll > 0) {
            int ratio = ((local_y - content_y) * max_scroll) / content_h;
            if (ratio < 0) ratio = 0;
            if (ratio > max_scroll) ratio = max_scroll;
            g_doc_state.scroll_line = ratio;
        }
    }
}

void app_viewer_doc_keyboard(window_t* win, char c) {
    if (!win) return;

    int content_h = win->height - 56;
    int visible_lines = content_h / 20;
    int max_scroll = g_doc_state.line_count - visible_lines;
    if (max_scroll < 0) max_scroll = 0;

    if (c == 'j' || c == 's' || c == 0x1F) { // Scroll down
        if (g_doc_state.scroll_line < max_scroll) g_doc_state.scroll_line++;
    } else if (c == 'k' || c == 'w' || c == 0x1E) { // Scroll up
        if (g_doc_state.scroll_line > 0) g_doc_state.scroll_line--;
    } else if (c == ' ' || c == 0x22) { // Page down
        g_doc_state.scroll_line += visible_lines;
        if (g_doc_state.scroll_line > max_scroll) g_doc_state.scroll_line = max_scroll;
    } else if (c == 0x21) { // Page up
        g_doc_state.scroll_line -= visible_lines;
        if (g_doc_state.scroll_line < 0) g_doc_state.scroll_line = 0;
    }
}

window_t* app_viewer_open_doc(const char* filename) {
    char title_buf[80];
    str_copy(title_buf, "Reader - ", sizeof(title_buf));
    str_copy(title_buf + 9, filename ? filename : "readme.txt", sizeof(title_buf) - 9);

    window_t* win = wm_create_window(560, 420, title_buf);
    if (win) {
        win->x = 180;
        win->y = 90;
        app_viewer_doc_init(win, filename);
    }
    return win;
}
