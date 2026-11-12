#include "app_filemgr.h"
#include "app_viewer.h"
#include "app_doom.h"
#include "gui.h"
#include "wm.h"
#include "string.h"
#include <string.h>
#include "icons.h"
#include <stdbool.h>
#include <stdint.h>
#include <stddef.h>

extern void itoa(int value, char* str, int base);

// ============================================================================
// FILE MANAGER DATA STRUCTURES & DEFINITIONS
// ============================================================================

typedef enum {
    FILE_TYPE_FOLDER = 0,
    FILE_TYPE_IMAGE,    // .bmp, .png, .tga, .jpg
    FILE_TYPE_DOC,      // .txt, .doc, .cfg, .log
    FILE_TYPE_EXEC,     // .elf, doom
    FILE_TYPE_OTHER
} file_category_t;

typedef struct {
    char name[32];
    char badge[8];          // "[BMP]", "[DIR]", etc.
    file_category_t cat;
    uint32_t size_bytes;
    char size_str[16];      // "1.6 MB", "3.4 KB"
    char date_str[16];      // "2026-10-30"
    uint32_t badge_color;
} file_item_t;

typedef enum {
    LOC_QUICK_DESKTOP = 0,
    LOC_QUICK_DOWNLOADS,
    LOC_QUICK_DOCUMENTS,
    LOC_QUICK_PICTURES,
    LOC_THIS_PC,
    LOC_DRIVE_C,
    LOC_DRIVE_C_BOOT,
    LOC_DRIVE_C_SYSTEM,
    LOC_DRIVE_C_APPS,
    LOC_DRIVE_D,
    LOC_COUNT
} file_loc_t;

typedef enum {
    VIEW_MODE_GRID = 0,
    VIEW_MODE_LIST = 1
} view_mode_t;

#define MAX_ITEMS 32
#define MAX_HISTORY 32

typedef struct {
    file_loc_t current_loc;
    char breadcrumb_str[128];
    view_mode_t view_mode;
    
    // Navigation History
    file_loc_t history_stack[MAX_HISTORY];
    int history_idx;
    int history_count;

    // Search Box State
    char search_buf[32];
    int search_len;
    bool search_active;

    // Selection & Double-Click tracking
    int selected_idx;
    int last_click_idx;
    int click_ticks;

    // Current Folder File Items
    file_item_t items[MAX_ITEMS];
    int item_count;
} filemgr_state_t;

static filemgr_state_t g_fm_state;

// Helper String Operations
static void fm_strcpy(char* dst, const char* src, int max_len) {
    int i = 0;
    while (src && src[i] && i < max_len - 1) {
        dst[i] = src[i];
        i++;
    }
    dst[i] = '\0';
}

static int fm_tolower(int c) {
    if (c >= 'A' && c <= 'Z') return c + 32;
    return c;
}

static bool fm_str_contains_ci(const char* haystack, const char* needle) {
    if (!needle || needle[0] == '\0') return true;
    if (!haystack) return false;

    int n_len = (int)strlen(needle);
    int h_len = (int)strlen(haystack);
    if (n_len > h_len) return false;

    for (int i = 0; i <= h_len - n_len; i++) {
        bool match = true;
        for (int j = 0; j < n_len; j++) {
            if (fm_tolower(haystack[i + j]) != fm_tolower(needle[j])) {
                match = false;
                break;
            }
        }
        if (match) return true;
    }
    return false;
}

// Add an item to the current folder view
static void fm_add_item(const char* name, const char* badge, file_category_t cat,
                        uint32_t size_bytes, const char* size_str, const char* date_str, uint32_t color) {
    if (g_fm_state.item_count >= MAX_ITEMS) return;
    file_item_t* it = &g_fm_state.items[g_fm_state.item_count++];
    fm_strcpy(it->name, name, sizeof(it->name));
    fm_strcpy(it->badge, badge, sizeof(it->badge));
    it->cat = cat;
    it->size_bytes = size_bytes;
    fm_strcpy(it->size_str, size_str, sizeof(it->size_str));
    fm_strcpy(it->date_str, date_str, sizeof(it->date_str));
    it->badge_color = color;
}

// Populate file items according to active location
static void fm_load_location(file_loc_t loc) {
    g_fm_state.current_loc = loc;
    g_fm_state.item_count = 0;
    g_fm_state.selected_idx = -1;

    switch (loc) {
        case LOC_THIS_PC:
            fm_strcpy(g_fm_state.breadcrumb_str, "This PC", sizeof(g_fm_state.breadcrumb_str));
            fm_add_item("Local Disk (C:)", "C:", FILE_TYPE_FOLDER, 0, "1.8 GB free", "2026-10-30", 0x000078D4);
            fm_add_item("Media Drive (D:)", "D:", FILE_TYPE_FOLDER, 0, "512 MB free", "2026-10-30", 0x0000B294);
            break;

        case LOC_DRIVE_C:
            fm_strcpy(g_fm_state.breadcrumb_str, "This PC > Local Disk (C:)", sizeof(g_fm_state.breadcrumb_str));
            fm_add_item("boot", "DIR", FILE_TYPE_FOLDER, 0, "--", "2026-10-30", 0x00FFB300);
            fm_add_item("system", "DIR", FILE_TYPE_FOLDER, 0, "--", "2026-10-30", 0x00FFB300);
            fm_add_item("apps", "DIR", FILE_TYPE_FOLDER, 0, "--", "2026-10-30", 0x00FFB300);
            fm_add_item("kernel.sys", "ELF", FILE_TYPE_EXEC, 319488, "312 KB", "2026-10-30", 0x0000E676);
            fm_add_item("limine.cfg", "CFG", FILE_TYPE_DOC, 1228, "1.2 KB", "2026-10-30", 0x008E24AA);
            fm_add_item("system.log", "LOG", FILE_TYPE_DOC, 4608, "4.5 KB", "2026-10-30", 0x000288D1);
            break;

        case LOC_DRIVE_C_BOOT:
            fm_strcpy(g_fm_state.breadcrumb_str, "This PC > Local Disk (C:) > boot", sizeof(g_fm_state.breadcrumb_str));
            fm_add_item("kernel", "ELF", FILE_TYPE_EXEC, 319488, "312 KB", "2026-10-30", 0x0000E676);
            fm_add_item("limine.sys", "CFG", FILE_TYPE_DOC, 49152, "48 KB", "2026-10-30", 0x008E24AA);
            fm_add_item("limine-uefi.bin", "ELF", FILE_TYPE_EXEC, 131072, "128 KB", "2026-10-30", 0x0000E676);
            break;

        case LOC_DRIVE_C_SYSTEM:
            fm_strcpy(g_fm_state.breadcrumb_str, "This PC > Local Disk (C:) > system", sizeof(g_fm_state.breadcrumb_str));
            fm_add_item("drivers.cfg", "CFG", FILE_TYPE_DOC, 2150, "2.1 KB", "2026-10-30", 0x008E24AA);
            fm_add_item("font_smooth.bin", "BIN", FILE_TYPE_OTHER, 1258291, "1.2 MB", "2026-10-30", 0x005E35B1);
            fm_add_item("readme.txt", "DOC", FILE_TYPE_DOC, 3480, "3.4 KB", "2026-10-30", 0x001E88E5);
            fm_add_item("services.txt", "DOC", FILE_TYPE_DOC, 1843, "1.8 KB", "2026-10-30", 0x001E88E5);
            break;

        case LOC_DRIVE_C_APPS:
            fm_strcpy(g_fm_state.breadcrumb_str, "This PC > Local Disk (C:) > apps", sizeof(g_fm_state.breadcrumb_str));
            fm_add_item("test_app.elf", "ELF", FILE_TYPE_EXEC, 24576, "24 KB", "2026-10-30", 0x0000E676);
            fm_add_item("doom.elf", "ELF", FILE_TYPE_EXEC, 1887436, "1.8 MB", "2026-10-30", 0x00FF3300);
            fm_add_item("terminal.elf", "ELF", FILE_TYPE_EXEC, 32768, "32 KB", "2026-10-30", 0x0000E676);
            fm_add_item("calculator.elf", "ELF", FILE_TYPE_EXEC, 28672, "28 KB", "2026-10-30", 0x0000E676);
            fm_add_item("settings.cfg", "CFG", FILE_TYPE_DOC, 1536, "1.5 KB", "2026-10-30", 0x008E24AA);
            break;

        case LOC_DRIVE_D:
            fm_strcpy(g_fm_state.breadcrumb_str, "This PC > Media Drive (D:)", sizeof(g_fm_state.breadcrumb_str));
            fm_add_item("wall.bmp", "BMP", FILE_TYPE_IMAGE, 1704094, "1.6 MB", "2026-10-30", 0x00FF8F00);
            fm_add_item("avatar.bmp", "BMP", FILE_TYPE_IMAGE, 1080054, "1.0 MB", "2026-10-30", 0x00FF8F00);
            fm_add_item("logo1.bmp", "BMP", FILE_TYPE_IMAGE, 1008054, "984 KB", "2026-10-30", 0x00FF8F00);
            fm_add_item("logo2.bmp", "BMP", FILE_TYPE_IMAGE, 988854, "965 KB", "2026-10-30", 0x00FF8F00);
            fm_add_item("doom.elf", "ELF", FILE_TYPE_EXEC, 1887436, "1.8 MB", "2026-10-30", 0x00FF3300);
            fm_add_item("indacos.png", "PNG", FILE_TYPE_IMAGE, 460800, "450 KB", "2026-10-30", 0x0000B0FF);
            break;

        case LOC_QUICK_DESKTOP:
            fm_strcpy(g_fm_state.breadcrumb_str, "Quick Access > Desktop", sizeof(g_fm_state.breadcrumb_str));
            fm_add_item("wall.bmp", "BMP", FILE_TYPE_IMAGE, 1704094, "1.6 MB", "2026-10-30", 0x00FF8F00);
            fm_add_item("doom.elf", "ELF", FILE_TYPE_EXEC, 1887436, "1.8 MB", "2026-10-30", 0x00FF3300);
            fm_add_item("test_app.elf", "ELF", FILE_TYPE_EXEC, 24576, "24 KB", "2026-10-30", 0x0000E676);
            fm_add_item("readme.txt", "DOC", FILE_TYPE_DOC, 3480, "3.4 KB", "2026-10-30", 0x001E88E5);
            break;

        case LOC_QUICK_DOWNLOADS:
            fm_strcpy(g_fm_state.breadcrumb_str, "Quick Access > Downloads", sizeof(g_fm_state.breadcrumb_str));
            fm_add_item("doom.elf", "ELF", FILE_TYPE_EXEC, 1887436, "1.8 MB", "2026-10-30", 0x00FF3300);
            fm_add_item("patch_v2.cfg", "CFG", FILE_TYPE_DOC, 12288, "12 KB", "2026-10-30", 0x008E24AA);
            fm_add_item("notes.doc", "DOC", FILE_TYPE_DOC, 5120, "5.0 KB", "2026-10-30", 0x001E88E5);
            break;

        case LOC_QUICK_DOCUMENTS:
            fm_strcpy(g_fm_state.breadcrumb_str, "Quick Access > Documents", sizeof(g_fm_state.breadcrumb_str));
            fm_add_item("readme.txt", "DOC", FILE_TYPE_DOC, 3480, "3.4 KB", "2026-10-30", 0x001E88E5);
            fm_add_item("license.txt", "DOC", FILE_TYPE_DOC, 1228, "1.2 KB", "2026-10-30", 0x001E88E5);
            fm_add_item("services.txt", "DOC", FILE_TYPE_DOC, 1843, "1.8 KB", "2026-10-30", 0x001E88E5);
            fm_add_item("notes.doc", "DOC", FILE_TYPE_DOC, 5120, "5.0 KB", "2026-10-30", 0x001E88E5);
            break;

        case LOC_QUICK_PICTURES:
            fm_strcpy(g_fm_state.breadcrumb_str, "Quick Access > Pictures", sizeof(g_fm_state.breadcrumb_str));
            fm_add_item("wall.bmp", "BMP", FILE_TYPE_IMAGE, 1704094, "1.6 MB", "2026-10-30", 0x00FF8F00);
            fm_add_item("avatar.bmp", "BMP", FILE_TYPE_IMAGE, 1080054, "1.0 MB", "2026-10-30", 0x00FF8F00);
            fm_add_item("logo1.bmp", "BMP", FILE_TYPE_IMAGE, 1008054, "984 KB", "2026-10-30", 0x00FF8F00);
            fm_add_item("logo2.bmp", "BMP", FILE_TYPE_IMAGE, 988854, "965 KB", "2026-10-30", 0x00FF8F00);
            break;

        default:
            break;
    }
}

static void fm_navigate_to(file_loc_t new_loc) {
    if (g_fm_state.history_idx < MAX_HISTORY - 1) {
        g_fm_state.history_idx++;
        g_fm_state.history_stack[g_fm_state.history_idx] = new_loc;
        g_fm_state.history_count = g_fm_state.history_idx + 1;
    }
    fm_load_location(new_loc);
}

void app_filemgr_init(window_t* win) {
    if (!win) return;
    win->draw = app_filemgr_draw;
    win->click = app_filemgr_click;
    win->keyboard = app_filemgr_keyboard;

    g_fm_state.view_mode = VIEW_MODE_GRID;
    g_fm_state.search_buf[0] = '\0';
    g_fm_state.search_len = 0;
    g_fm_state.search_active = false;
    g_fm_state.selected_idx = -1;
    g_fm_state.last_click_idx = -1;
    g_fm_state.click_ticks = 0;

    // Initialize history
    g_fm_state.history_idx = 0;
    g_fm_state.history_count = 1;
    g_fm_state.history_stack[0] = LOC_DRIVE_C;

    fm_load_location(LOC_DRIVE_C);
}

// ============================================================================
// DRAWING ROUTINES
// ============================================================================

void app_filemgr_draw(window_t* win) {
    if (!win) return;
    g_fm_state.click_ticks++;

    // 1. Sleek Acrylic Background Frame
    gui_draw_gradient_rounded_rect(win->x, win->y, win->width, win->height, 12, 0x00181B26, 0x000F1118, 245);
    gui_draw_line(win->x + 12, win->y, win->x + win->width - 12, win->y, 0x003A455E);

    // 2. Top Header - Address Bar & Toolbar (y = 6 to 64)
    int nav_btn_y = win->y + 8;

    // Back Button [<]
    bool can_back = (g_fm_state.history_idx > 0);
    uint32_t back_col = can_back ? 0x00FFFFFF : 0x00556677;
    gui_draw_gradient_rounded_rect(win->x + 10, nav_btn_y, 26, 26, 6, 0x00232B3C, 0x00161C28, 220);
    gui_draw_text16("<", win->x + 18, nav_btn_y + 5, back_col);

    // Forward Button [>]
    bool can_fwd = (g_fm_state.history_idx < g_fm_state.history_count - 1);
    uint32_t fwd_col = can_fwd ? 0x00FFFFFF : 0x00556677;
    gui_draw_gradient_rounded_rect(win->x + 40, nav_btn_y, 26, 26, 6, 0x00232B3C, 0x00161C28, 220);
    gui_draw_text16(">", win->x + 48, nav_btn_y + 5, fwd_col);

    // Breadcrumb Address Bar (x = 72, w = 360)
    int addr_w = 360;
    gui_draw_rounded_rect(win->x + 72, nav_btn_y, addr_w, 26, 6, 0x000A0D14, 200);
    gui_draw_line(win->x + 72, nav_btn_y, win->x + 72 + addr_w, nav_btn_y, 0x002D364A);
    gui_draw_text16(g_fm_state.breadcrumb_str, win->x + 82, nav_btn_y + 5, 0x0000E5FF);

    // Search Input Box (x = win->width - 194, w = 184)
    int search_x = win->x + win->width - 194;
    int search_w = 184;
    uint32_t srch_border = g_fm_state.search_active ? 0x0000E5FF : 0x002D364A;
    gui_draw_rounded_rect(search_x, nav_btn_y, search_w, 26, 6, 0x000A0D14, 220);
    gui_draw_line(search_x, nav_btn_y, search_x + search_w, nav_btn_y, srch_border);

    if (g_fm_state.search_len > 0) {
        gui_draw_text16(g_fm_state.search_buf, search_x + 8, nav_btn_y + 5, 0x00FFFFFF);
    } else {
        gui_draw_text16("Search files...", search_x + 8, nav_btn_y + 5, 0x00556677);
    }

    // Action Toolbar (y = win->y + 40, h = 24)
    int tool_y = win->y + 40;
    // [+ New]
    gui_draw_gradient_rounded_rect(win->x + 10, tool_y, 60, 22, 5, 0x00262F42, 0x0019202D, 220);
    gui_draw_text16("+ New", win->x + 16, tool_y + 3, 0x0000E676);

    // [View: Grid / List]
    gui_draw_gradient_rounded_rect(win->x + 76, tool_y, 90, 22, 5, 0x00262F42, 0x0019202D, 220);
    const char* view_lbl = (g_fm_state.view_mode == VIEW_MODE_GRID) ? "View: Grid" : "View: List";
    gui_draw_text16(view_lbl, win->x + 82, tool_y + 3, 0x00FFFFFF);

    // [Refresh]
    gui_draw_gradient_rounded_rect(win->x + 172, tool_y, 68, 22, 5, 0x00262F42, 0x0019202D, 220);
    gui_draw_text16("Refresh", win->x + 178, tool_y + 3, 0x00FFAA00);

    // Horizontal Separator Line below toolbar
    gui_draw_line(win->x, win->y + 68, win->x + win->width, win->y + 68, 0x002A3245);

    // 3. Left Navigation Pane (x = win->x, w = 160, y = win->y + 69 to win->y + win->height - 24)
    int pane_w = 160;
    int pane_y = win->y + 69;
    int pane_h = win->height - 69 - 24;

    gui_draw_rect(win->x, pane_y, pane_w, pane_h, 0x0012151F);
    gui_draw_line(win->x + pane_w, pane_y, win->x + pane_w, pane_y + pane_h, 0x00283042);

    // Section 1: QUICK ACCESS
    gui_draw_text16("QUICK ACCESS", win->x + 12, pane_y + 10, 0x0000E5FF);

    const char* qa_names[4] = { "Desktop", "Downloads", "Documents", "Pictures" };
    file_loc_t qa_locs[4] = { LOC_QUICK_DESKTOP, LOC_QUICK_DOWNLOADS, LOC_QUICK_DOCUMENTS, LOC_QUICK_PICTURES };

    for (int i = 0; i < 4; i++) {
        int item_y = pane_y + 30 + (i * 24);
        bool is_sel = (g_fm_state.current_loc == qa_locs[i]);
        if (is_sel) {
            gui_draw_rounded_rect(win->x + 6, item_y - 2, pane_w - 12, 22, 6, 0x000078D4, 90);
            gui_draw_rect(win->x + 6, item_y + 2, 3, 14, 0x0000E5FF);
        }
        gui_draw_text16(qa_names[i], win->x + 20, item_y + 1, is_sel ? 0x00FFFFFF : 0x009FB0C0);
    }

    // Section 2: THIS PC
    int pc_y = pane_y + 138;
    gui_draw_text16("THIS PC", win->x + 12, pc_y, 0x007889A0);

    const char* pc_names[2] = { "Local Disk (C:)", "Media Drive (D:)" };
    file_loc_t pc_locs[2] = { LOC_DRIVE_C, LOC_DRIVE_D };

    for (int i = 0; i < 2; i++) {
        int item_y = pc_y + 20 + (i * 24);
        bool is_sel = (g_fm_state.current_loc == pc_locs[i] ||
                      (pc_locs[i] == LOC_DRIVE_C && (g_fm_state.current_loc == LOC_DRIVE_C_BOOT ||
                                                     g_fm_state.current_loc == LOC_DRIVE_C_SYSTEM ||
                                                     g_fm_state.current_loc == LOC_DRIVE_C_APPS)));
        if (is_sel) {
            gui_draw_rounded_rect(win->x + 6, item_y - 2, pane_w - 12, 22, 6, 0x000078D4, 90);
            gui_draw_rect(win->x + 6, item_y + 2, 3, 14, 0x0000E5FF);
        }
        gui_draw_text16(pc_names[i], win->x + 20, item_y + 1, is_sel ? 0x00FFFFFF : 0x009FB0C0);
    }

    // 4. Main Viewport Area (x = win->x + pane_w + 1, w = win->width - pane_w - 1)
    int view_x = win->x + pane_w + 1;
    int view_y = pane_y;
    int view_w = win->width - pane_w - 1;
    int view_h = pane_h;

    // Viewport dark canvas
    gui_draw_rect(view_x, view_y, view_w, view_h, 0x000B0D13);

    int displayed_count = 0;

    if (g_fm_state.view_mode == VIEW_MODE_GRID) {
        // Luxury 64x64/88x76 Glass Cards Grid
        int card_w = 110;
        int card_h = 80;
        int pad_x = 12;
        int pad_y = 12;
        int cols = (view_w - 16) / (card_w + pad_x);
        if (cols < 1) cols = 1;

        for (int i = 0; i < g_fm_state.item_count; i++) {
            file_item_t* it = &g_fm_state.items[i];
            if (g_fm_state.search_len > 0 && !fm_str_contains_ci(it->name, g_fm_state.search_buf)) {
                continue;
            }

            int r = displayed_count / cols;
            int c = displayed_count % cols;
            int cx = view_x + 12 + c * (card_w + pad_x);
            int cy = view_y + 12 + r * (card_h + pad_y);

            bool is_selected = (g_fm_state.selected_idx == i);

            // Card frosted background
            if (is_selected) {
                gui_draw_gradient_rounded_rect(cx, cy, card_w, card_h, 8, 0x001B3356, 0x00112138, 240);
                gui_draw_rounded_rect(cx - 1, cy - 1, card_w + 2, card_h + 2, 8, 0x0000E5FF, 180);
            } else {
                gui_draw_gradient_rounded_rect(cx, cy, card_w, card_h, 8, 0x001E2436, 0x00131825, 200);
                gui_draw_line(cx + 6, cy, cx + card_w - 6, cy, 0x00333E59);
            }

            // Real visual icons from icons.h (scaled from 24x24 to 32x32)
            const uint32_t* icon_to_use = icon_document;
            if (it->cat == FILE_TYPE_FOLDER) icon_to_use = icon_folder;
            else if (it->cat == FILE_TYPE_IMAGE) icon_to_use = icon_image;
            else if (it->cat == FILE_TYPE_DOC) icon_to_use = icon_document;
            else if (it->cat == FILE_TYPE_EXEC) {
                if (it->name[0] == 'd' && it->name[1] == 'o') icon_to_use = icon_doom;
                else icon_to_use = icon_binary;
            }

            int icon_x = cx + (card_w / 2) - 16;
            int icon_y = cy + 10;
            gui_draw_icon_scaled(icon_to_use, ICON_SIZE, ICON_SIZE, icon_x, icon_y, 32, 32);

            // File Name Text beneath badge
            char display_name[14];
            int n_len = (int)strlen(it->name);
            if (n_len > 11) {
                for (int k = 0; k < 8; k++) display_name[k] = it->name[k];
                display_name[8] = '.'; display_name[9] = '.'; display_name[10] = '.'; display_name[11] = '\0';
                n_len = 11;
            } else {
                fm_strcpy(display_name, it->name, sizeof(display_name));
            }

            int name_tw = gui_text16_width(display_name);
            int name_x = cx + (card_w / 2) - (name_tw / 2);
            gui_draw_text16(display_name, name_x, cy + 50, is_selected ? 0x00FFFFFF : 0x00D0DBE5);

            displayed_count++;
        }
    } else {
        // Detailed Table List View
        int th_y = view_y + 6;
        gui_draw_gradient_rounded_rect(view_x + 8, th_y, view_w - 16, 24, 4, 0x001C2233, 0x00121724, 230);
        gui_draw_text16("Name", view_x + 18, th_y + 4, 0x0000E5FF);
        gui_draw_text16("Date Modified", view_x + 220, th_y + 4, 0x007889A0);
        gui_draw_text16("Type", view_x + 340, th_y + 4, 0x007889A0);
        gui_draw_text16("Size", view_x + 420, th_y + 4, 0x007889A0);

        for (int i = 0; i < g_fm_state.item_count; i++) {
            file_item_t* it = &g_fm_state.items[i];
            if (g_fm_state.search_len > 0 && !fm_str_contains_ci(it->name, g_fm_state.search_buf)) {
                continue;
            }

            int row_y = view_y + 36 + (displayed_count * 24);
            bool is_selected = (g_fm_state.selected_idx == i);

            if (is_selected) {
                gui_draw_rounded_rect(view_x + 8, row_y - 2, view_w - 16, 22, 4, 0x000078D4, 90);
                gui_draw_rect(view_x + 8, row_y + 2, 3, 14, 0x0000E5FF);
            } else if (displayed_count % 2 == 1) {
                gui_draw_rect(view_x + 8, row_y - 2, view_w - 16, 22, 0x000E1119);
            }

            // Small icon next to row
            const uint32_t* row_icon = icon_document;
            if (it->cat == FILE_TYPE_FOLDER) row_icon = icon_folder;
            else if (it->cat == FILE_TYPE_IMAGE) row_icon = icon_image;
            else if (it->cat == FILE_TYPE_DOC) row_icon = icon_document;
            else if (it->cat == FILE_TYPE_EXEC) row_icon = (it->name[0] == 'd') ? icon_doom : icon_binary;

            gui_draw_icon_scaled(row_icon, ICON_SIZE, ICON_SIZE, view_x + 16, row_y + 1, 18, 18);

            gui_draw_text16(it->name, view_x + 42, row_y + 1, is_selected ? 0x00FFFFFF : 0x00D0DBE5);
            gui_draw_text16(it->date_str, view_x + 220, row_y + 1, 0x007889A0);

            const char* type_str = "File";
            if (it->cat == FILE_TYPE_FOLDER) type_str = "Folder";
            else if (it->cat == FILE_TYPE_IMAGE) type_str = "Image";
            else if (it->cat == FILE_TYPE_DOC) type_str = "Doc";
            else if (it->cat == FILE_TYPE_EXEC) type_str = "Program";
            gui_draw_text16(type_str, view_x + 340, row_y + 1, 0x009FB0C0);

            gui_draw_text16(it->size_str, view_x + 420, row_y + 1, 0x009FB0C0);

            displayed_count++;
        }
    }

    // 5. Bottom Status Bar (y = win->y + win->height - 24, h = 24)
    int sb_y = win->y + win->height - 24;
    gui_draw_rect(win->x, sb_y, win->width, 24, 0x000E1017);
    gui_draw_line(win->x, sb_y, win->x + win->width, sb_y, 0x00242B3C);

    // Left count
    char c_str[12];
    itoa(displayed_count, c_str, 10);
    char items_msg[32];
    int im_idx = 0;
    int p = 0; while (c_str[p]) items_msg[im_idx++] = c_str[p++];
    items_msg[im_idx++] = ' '; items_msg[im_idx++] = 'i'; items_msg[im_idx++] = 't';
    items_msg[im_idx++] = 'e'; items_msg[im_idx++] = 'm'; items_msg[im_idx++] = 's';
    items_msg[im_idx] = '\0';
    gui_draw_text16(items_msg, win->x + 14, sb_y + 4, 0x008899AA);

    // Right selected item details
    if (g_fm_state.selected_idx >= 0 && g_fm_state.selected_idx < g_fm_state.item_count) {
        file_item_t* sel = &g_fm_state.items[g_fm_state.selected_idx];
        char sel_msg[64];
        fm_strcpy(sel_msg, "Selected: ", sizeof(sel_msg));
        int s_len = (int)strlen(sel_msg);
        int q = 0; while (sel->name[q] && s_len < 40) sel_msg[s_len++] = sel->name[q++];
        sel_msg[s_len++] = ' '; sel_msg[s_len++] = '(';
        q = 0; while (sel->size_str[q] && s_len < 55) sel_msg[s_len++] = sel->size_str[q++];
        sel_msg[s_len++] = ')'; sel_msg[s_len] = '\0';

        int sel_tw = gui_text16_width(sel_msg);
        gui_draw_text16(sel_msg, win->x + win->width - 20 - sel_tw, sb_y + 4, 0x0000E5FF);
    }
}

// ============================================================================
// FILE ACTIVATION / DOUBLE CLICK HANDLER
// ============================================================================

static void fm_activate_item(file_item_t* it) {
    if (!it) return;

    if (it->cat == FILE_TYPE_FOLDER) {
        // Subdirectory navigation
        if (strcmp(it->name, "Local Disk (C:)") == 0) fm_navigate_to(LOC_DRIVE_C);
        else if (strcmp(it->name, "Media Drive (D:)") == 0) fm_navigate_to(LOC_DRIVE_D);
        else if (strcmp(it->name, "boot") == 0) fm_navigate_to(LOC_DRIVE_C_BOOT);
        else if (strcmp(it->name, "system") == 0) fm_navigate_to(LOC_DRIVE_C_SYSTEM);
        else if (strcmp(it->name, "apps") == 0) fm_navigate_to(LOC_DRIVE_C_APPS);
        return;
    }

    if (it->cat == FILE_TYPE_IMAGE) {
        // Universal Image Viewer
        app_viewer_open_image(it->name);
        return;
    }

    if (it->cat == FILE_TYPE_DOC) {
        // Document Reader
        app_viewer_open_doc(it->name);
        return;
    }

    if (it->cat == FILE_TYPE_EXEC) {
        // Executable Launch
        if (strcmp(it->name, "doom.elf") == 0 || strcmp(it->name, "doom") == 0) {
            app_doom_open();
        } else if (strcmp(it->name, "test_app.elf") == 0) {
            // User Thread launcher notification
            app_viewer_open_doc("readme.txt");
        }
    }
}

// ============================================================================
// MOUSE CLICK HANDLER
// ============================================================================

void app_filemgr_click(window_t* win, int local_x, int local_y) {
    if (!win) return;

    // 1. Navigation Buttons: Back [<] & Forward [>]
    if (local_y >= 8 && local_y <= 34) {
        if (local_x >= 10 && local_x <= 36) {
            // Back
            if (g_fm_state.history_idx > 0) {
                g_fm_state.history_idx--;
                fm_load_location(g_fm_state.history_stack[g_fm_state.history_idx]);
            }
            return;
        }
        if (local_x >= 40 && local_x <= 66) {
            // Forward
            if (g_fm_state.history_idx < g_fm_state.history_count - 1) {
                g_fm_state.history_idx++;
                fm_load_location(g_fm_state.history_stack[g_fm_state.history_idx]);
            }
            return;
        }

        // Breadcrumb Click: clicking "This PC" returns to This PC!
        if (local_x >= 72 && local_x <= 432) {
            if (local_x <= 140) {
                fm_navigate_to(LOC_THIS_PC);
            } else if (local_x <= 280) {
                fm_navigate_to(LOC_DRIVE_C);
            }
            return;
        }

        // Search Input Focus
        if (local_x >= win->width - 194 && local_x <= win->width - 10) {
            g_fm_state.search_active = true;
            return;
        }
    }

    // 2. Action Toolbar: [+ New], [View], [Refresh]
    if (local_y >= 40 && local_y <= 62) {
        if (local_x >= 10 && local_x <= 70) {
            // [+ New File]
            fm_add_item("new_file.txt", "DOC", FILE_TYPE_DOC, 0, "0 KB", "2026-10-30", 0x001E88E5);
            return;
        }
        if (local_x >= 76 && local_x <= 166) {
            // Toggle Grid / List
            g_fm_state.view_mode = (g_fm_state.view_mode == VIEW_MODE_GRID) ? VIEW_MODE_LIST : VIEW_MODE_GRID;
            return;
        }
        if (local_x >= 172 && local_x <= 240) {
            // Refresh
            fm_load_location(g_fm_state.current_loc);
            return;
        }
    }

    // 3. Left Navigation Pane (x <= 160)
    int pane_w = 160;
    int pane_y = 69;
    if (local_x <= pane_w && local_y >= pane_y && local_y <= win->height - 24) {
        g_fm_state.search_active = false;

        // Quick Access items (y in [pane_y + 30, pane_y + 126])
        if (local_y >= pane_y + 28 && local_y <= pane_y + 126) {
            int q_idx = (local_y - (pane_y + 28)) / 24;
            if (q_idx == 0) fm_navigate_to(LOC_QUICK_DESKTOP);
            else if (q_idx == 1) fm_navigate_to(LOC_QUICK_DOWNLOADS);
            else if (q_idx == 2) fm_navigate_to(LOC_QUICK_DOCUMENTS);
            else if (q_idx == 3) fm_navigate_to(LOC_QUICK_PICTURES);
            return;
        }

        // This PC items (y in [pane_y + 158, pane_y + 206])
        int pc_y = pane_y + 138;
        if (local_y >= pc_y + 18 && local_y <= pc_y + 68) {
            int p_idx = (local_y - (pc_y + 18)) / 24;
            if (p_idx == 0) fm_navigate_to(LOC_DRIVE_C);
            else if (p_idx == 1) fm_navigate_to(LOC_DRIVE_D);
            return;
        }
        return;
    }

    // 4. Main Viewport Item Clicks & Double Clicks
    int view_x = pane_w + 1;
    int view_y = pane_y;
    int view_w = win->width - pane_w - 1;

    if (local_x >= view_x && local_y >= view_y && local_y <= win->height - 24) {
        g_fm_state.search_active = false;
        int clicked_item = -1;

        if (g_fm_state.view_mode == VIEW_MODE_GRID) {
            int card_w = 110;
            int card_h = 80;
            int pad_x = 12;
            int pad_y = 12;
            int cols = (view_w - 16) / (card_w + pad_x);
            if (cols < 1) cols = 1;

            int displayed = 0;
            for (int i = 0; i < g_fm_state.item_count; i++) {
                file_item_t* it = &g_fm_state.items[i];
                if (g_fm_state.search_len > 0 && !fm_str_contains_ci(it->name, g_fm_state.search_buf)) {
                    continue;
                }
                int r = displayed / cols;
                int c = displayed % cols;
                int cx = view_x + 12 + c * (card_w + pad_x);
                int cy = view_y + 12 + r * (card_h + pad_y);

                if (local_x >= cx && local_x <= cx + card_w &&
                    local_y >= cy && local_y <= cy + card_h) {
                    clicked_item = i;
                    break;
                }
                displayed++;
            }
        } else {
            // List View
            int displayed = 0;
            for (int i = 0; i < g_fm_state.item_count; i++) {
                file_item_t* it = &g_fm_state.items[i];
                if (g_fm_state.search_len > 0 && !fm_str_contains_ci(it->name, g_fm_state.search_buf)) {
                    continue;
                }
                int row_y = view_y + 36 + (displayed * 24);
                if (local_y >= row_y - 2 && local_y <= row_y + 22) {
                    clicked_item = i;
                    break;
                }
                displayed++;
            }
        }

        if (clicked_item >= 0) {
            // Check Double Click: same item clicked or already selected
            if (g_fm_state.selected_idx == clicked_item) {
                fm_activate_item(&g_fm_state.items[clicked_item]);
            } else {
                g_fm_state.selected_idx = clicked_item;
            }
            g_fm_state.last_click_idx = clicked_item;
        } else {
            g_fm_state.selected_idx = -1;
        }
    }
}

// ============================================================================
// KEYBOARD HANDLER
// ============================================================================

void app_filemgr_keyboard(window_t* win, char c) {
    if (!win) return;

    if (g_fm_state.search_active) {
        if (c == '\b') { // Backspace
            if (g_fm_state.search_len > 0) {
                g_fm_state.search_len--;
                g_fm_state.search_buf[g_fm_state.search_len] = '\0';
            }
        } else if (c == 27) { // Escape
            g_fm_state.search_active = false;
            g_fm_state.search_len = 0;
            g_fm_state.search_buf[0] = '\0';
        } else if (c >= 32 && c <= 126 && g_fm_state.search_len < 30) {
            g_fm_state.search_buf[g_fm_state.search_len++] = c;
            g_fm_state.search_buf[g_fm_state.search_len] = '\0';
        }
        return;
    }

    // Enter activates selected item
    if (c == '\n' || c == '\r') {
        if (g_fm_state.selected_idx >= 0 && g_fm_state.selected_idx < g_fm_state.item_count) {
            fm_activate_item(&g_fm_state.items[g_fm_state.selected_idx]);
        }
    } else if (c == 'v' || c == 'V') {
        g_fm_state.view_mode = (g_fm_state.view_mode == VIEW_MODE_GRID) ? VIEW_MODE_LIST : VIEW_MODE_GRID;
    } else if (c == 'r' || c == 'R') {
        fm_load_location(g_fm_state.current_loc);
    }
}

window_t* app_filemgr_open(void) {
    window_t* win = wm_create_window(660, 440, "File Explorer");
    if (win) {
        win->x = 100;
        win->y = 50;
        app_filemgr_init(win);
    }
    return win;
}
