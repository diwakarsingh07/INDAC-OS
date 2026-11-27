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
// FILE MANAGER DATA STRUCTURES & DEFINITIONS (Modernized with ToaruOS inspiration)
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
    char size_str[16];      // "1.6 MiB", "3.4 KiB"
    char date_str[16];      // "2026-10-30"
    char type_desc[28];     // "Folder", "BMP Image", "ELF Binary", "Plain Text"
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
    VIEW_MODE_GRID  = 0, // Large 64x64 Icons with Acrylic Cards
    VIEW_MODE_TILES = 1, // ToaruOS/Nautilus Detailed 2-column Tiles
    VIEW_MODE_LIST  = 2  // Compact Column Table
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
    int last_click_tick;
    int click_ticks;

    // Current Folder File Items
    file_item_t items[MAX_ITEMS];
    int item_count;
    uint64_t total_folder_bytes;
} filemgr_state_t;

static filemgr_state_t g_fm_state;

// Pure-integer human readable size formatter (B, KiB, MiB, GiB)
static void fm_format_size(uint64_t bytes, char* out) {
    if (bytes == 0) {
        strcpy(out, "--");
        return;
    }
    char num_buf[16];
    if (bytes >= (1ULL << 30)) {
        uint64_t gib = bytes / (1ULL << 30);
        uint64_t frac = (bytes % (1ULL << 30)) * 10 / (1ULL << 30);
        itoa((int)gib, num_buf, 10);
        strcpy(out, num_buf);
        strcat(out, ".");
        itoa((int)frac, num_buf, 10);
        strcat(out, num_buf);
        strcat(out, " GiB");
    } else if (bytes >= (1ULL << 20)) {
        uint64_t mib = bytes / (1ULL << 20);
        uint64_t frac = (bytes % (1ULL << 20)) * 10 / (1ULL << 20);
        itoa((int)mib, num_buf, 10);
        strcpy(out, num_buf);
        strcat(out, ".");
        itoa((int)frac, num_buf, 10);
        strcat(out, num_buf);
        strcat(out, " MiB");
    } else if (bytes >= (1ULL << 10)) {
        uint64_t kib = bytes / (1ULL << 10);
        itoa((int)kib, num_buf, 10);
        strcpy(out, num_buf);
        strcat(out, " KiB");
    } else {
        itoa((int)bytes, num_buf, 10);
        strcpy(out, num_buf);
        strcat(out, " B");
    }
}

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
                        uint32_t size_bytes, const char* date_str, const char* type_desc, uint32_t color) {
    if (g_fm_state.item_count >= MAX_ITEMS) return;
    file_item_t* it = &g_fm_state.items[g_fm_state.item_count++];
    fm_strcpy(it->name, name, sizeof(it->name));
    fm_strcpy(it->badge, badge, sizeof(it->badge));
    it->cat = cat;
    it->size_bytes = size_bytes;
    fm_format_size(size_bytes, it->size_str);
    fm_strcpy(it->date_str, date_str, sizeof(it->date_str));
    fm_strcpy(it->type_desc, type_desc, sizeof(it->type_desc));
    it->badge_color = color;
    g_fm_state.total_folder_bytes += size_bytes;
}

// Populate file items according to active location
static void fm_load_location(file_loc_t loc) {
    g_fm_state.current_loc = loc;
    g_fm_state.item_count = 0;
    g_fm_state.selected_idx = -1;
    g_fm_state.total_folder_bytes = 0;

    switch (loc) {
        case LOC_THIS_PC:
            fm_strcpy(g_fm_state.breadcrumb_str, "This PC", sizeof(g_fm_state.breadcrumb_str));
            fm_add_item("Local Disk (C:)", "C:", FILE_TYPE_FOLDER, 0, "2026-10-30", "System Drive", 0x000078D4);
            fm_add_item("Media Drive (D:)", "D:", FILE_TYPE_FOLDER, 0, "2026-10-30", "Media Partition", 0x0000B294);
            break;

        case LOC_DRIVE_C:
            fm_strcpy(g_fm_state.breadcrumb_str, "This PC > Local Disk (C:)", sizeof(g_fm_state.breadcrumb_str));
            fm_add_item("boot", "DIR", FILE_TYPE_FOLDER, 0, "2026-10-30", "File Folder", 0x00FFB300);
            fm_add_item("system", "DIR", FILE_TYPE_FOLDER, 0, "2026-10-30", "File Folder", 0x00FFB300);
            fm_add_item("apps", "DIR", FILE_TYPE_FOLDER, 0, "2026-10-30", "File Folder", 0x00FFB300);
            fm_add_item("kernel.sys", "ELF", FILE_TYPE_EXEC, 319488, "2026-10-30", "Kernel Core Executable", 0x0000E676);
            fm_add_item("limine.cfg", "CFG", FILE_TYPE_DOC, 1228, "2026-10-30", "Bootloader Config", 0x008E24AA);
            fm_add_item("system.log", "LOG", FILE_TYPE_DOC, 4608, "2026-10-30", "System Event Log", 0x000288D1);
            break;

        case LOC_DRIVE_C_BOOT:
            fm_strcpy(g_fm_state.breadcrumb_str, "This PC > Local Disk (C:) > boot", sizeof(g_fm_state.breadcrumb_str));
            fm_add_item("kernel", "ELF", FILE_TYPE_EXEC, 319488, "2026-10-30", "x86_64 ELF Kernel", 0x0000E676);
            fm_add_item("limine.sys", "SYS", FILE_TYPE_DOC, 49152, "2026-10-30", "Limine System Stage", 0x008E24AA);
            fm_add_item("limine-uefi.bin", "BIN", FILE_TYPE_EXEC, 131072, "2026-10-30", "UEFI Boot Image", 0x0000E676);
            break;

        case LOC_DRIVE_C_SYSTEM:
            fm_strcpy(g_fm_state.breadcrumb_str, "This PC > Local Disk (C:) > system", sizeof(g_fm_state.breadcrumb_str));
            fm_add_item("drivers.cfg", "CFG", FILE_TYPE_DOC, 2150, "2026-10-30", "Driver Configuration", 0x008E24AA);
            fm_add_item("font_smooth.bin", "BIN", FILE_TYPE_OTHER, 1258291, "2026-10-30", "Typography Glyph Table", 0x005E35B1);
            fm_add_item("readme.txt", "DOC", FILE_TYPE_DOC, 3480, "2026-10-30", "Text Document", 0x001E88E5);
            fm_add_item("services.txt", "DOC", FILE_TYPE_DOC, 1843, "2026-10-30", "Text Document", 0x001E88E5);
            break;

        case LOC_DRIVE_C_APPS:
            fm_strcpy(g_fm_state.breadcrumb_str, "This PC > Local Disk (C:) > apps", sizeof(g_fm_state.breadcrumb_str));
            fm_add_item("test_app.elf", "ELF", FILE_TYPE_EXEC, 24576, "2026-10-30", "User-space App", 0x0000E676);
            fm_add_item("doom.elf", "ELF", FILE_TYPE_EXEC, 1887436, "2026-10-30", "DOOM Classic Game", 0x00FF3300);
            fm_add_item("terminal.elf", "ELF", FILE_TYPE_EXEC, 32768, "2026-10-30", "Quantum Terminal", 0x0000E676);
            fm_add_item("calculator.elf", "ELF", FILE_TYPE_EXEC, 28672, "2026-10-30", "Calculator Tool", 0x0000E676);
            fm_add_item("settings.cfg", "CFG", FILE_TYPE_DOC, 1536, "2026-10-30", "Settings Profile", 0x008E24AA);
            break;

        case LOC_DRIVE_D:
            fm_strcpy(g_fm_state.breadcrumb_str, "This PC > Media Drive (D:)", sizeof(g_fm_state.breadcrumb_str));
            fm_add_item("wall.bmp", "BMP", FILE_TYPE_IMAGE, 1704094, "2026-10-30", "24-bit TrueColor Image", 0x00FF8F00);
            fm_add_item("avatar.bmp", "BMP", FILE_TYPE_IMAGE, 1080054, "2026-10-30", "24-bit TrueColor Image", 0x00FF8F00);
            fm_add_item("logo1.bmp", "BMP", FILE_TYPE_IMAGE, 1008054, "2026-10-30", "Bitmap Graphic", 0x00FF8F00);
            fm_add_item("logo2.bmp", "BMP", FILE_TYPE_IMAGE, 988854, "2026-10-30", "Bitmap Graphic", 0x00FF8F00);
            fm_add_item("doom.elf", "ELF", FILE_TYPE_EXEC, 1887436, "2026-10-30", "DOOM Game Engine", 0x00FF3300);
            fm_add_item("indacos.png", "PNG", FILE_TYPE_IMAGE, 460800, "2026-10-30", "Portable Network Graphic", 0x0000B0FF);
            break;

        case LOC_QUICK_DESKTOP:
            fm_strcpy(g_fm_state.breadcrumb_str, "Quick Access > Desktop", sizeof(g_fm_state.breadcrumb_str));
            fm_add_item("wall.bmp", "BMP", FILE_TYPE_IMAGE, 1704094, "2026-10-30", "24-bit TrueColor Image", 0x00FF8F00);
            fm_add_item("doom.elf", "ELF", FILE_TYPE_EXEC, 1887436, "2026-10-30", "DOOM Game Engine", 0x00FF3300);
            fm_add_item("test_app.elf", "ELF", FILE_TYPE_EXEC, 24576, "2026-10-30", "User Program", 0x0000E676);
            fm_add_item("readme.txt", "DOC", FILE_TYPE_DOC, 3480, "2026-10-30", "Text Document", 0x001E88E5);
            break;

        case LOC_QUICK_DOWNLOADS:
            fm_strcpy(g_fm_state.breadcrumb_str, "Quick Access > Downloads", sizeof(g_fm_state.breadcrumb_str));
            fm_add_item("doom.elf", "ELF", FILE_TYPE_EXEC, 1887436, "2026-10-30", "DOOM Game Engine", 0x00FF3300);
            fm_add_item("patch_v2.cfg", "CFG", FILE_TYPE_DOC, 12288, "2026-10-30", "Update Patch File", 0x008E24AA);
            fm_add_item("notes.doc", "DOC", FILE_TYPE_DOC, 5120, "2026-10-30", "Document File", 0x001E88E5);
            break;

        case LOC_QUICK_DOCUMENTS:
            fm_strcpy(g_fm_state.breadcrumb_str, "Quick Access > Documents", sizeof(g_fm_state.breadcrumb_str));
            fm_add_item("readme.txt", "DOC", FILE_TYPE_DOC, 3480, "2026-10-30", "Text Document", 0x001E88E5);
            fm_add_item("license.txt", "DOC", FILE_TYPE_DOC, 1228, "2026-10-30", "Software License", 0x001E88E5);
            fm_add_item("services.txt", "DOC", FILE_TYPE_DOC, 1843, "2026-10-30", "Text Document", 0x001E88E5);
            fm_add_item("notes.doc", "DOC", FILE_TYPE_DOC, 5120, "2026-10-30", "Document File", 0x001E88E5);
            break;

        case LOC_QUICK_PICTURES:
            fm_strcpy(g_fm_state.breadcrumb_str, "Quick Access > Pictures", sizeof(g_fm_state.breadcrumb_str));
            fm_add_item("wall.bmp", "BMP", FILE_TYPE_IMAGE, 1704094, "2026-10-30", "24-bit TrueColor Image", 0x00FF8F00);
            fm_add_item("avatar.bmp", "BMP", FILE_TYPE_IMAGE, 1080054, "2026-10-30", "Profile Avatar", 0x00FF8F00);
            fm_add_item("logo1.bmp", "BMP", FILE_TYPE_IMAGE, 1008054, "2026-10-30", "Bitmap Graphic", 0x00FF8F00);
            fm_add_item("logo2.bmp", "BMP", FILE_TYPE_IMAGE, 988854, "2026-10-30", "Bitmap Graphic", 0x00FF8F00);
            break;

        default:
            break;
    }
}

// Navigate up one folder level (ToaruOS / Windows 11 feature)
static void fm_navigate_up(void) {
    switch (g_fm_state.current_loc) {
        case LOC_DRIVE_C_BOOT:
        case LOC_DRIVE_C_SYSTEM:
        case LOC_DRIVE_C_APPS:
            fm_load_location(LOC_DRIVE_C);
            break;
        case LOC_DRIVE_C:
        case LOC_DRIVE_D:
            fm_load_location(LOC_THIS_PC);
            break;
        case LOC_QUICK_DESKTOP:
        case LOC_QUICK_DOWNLOADS:
        case LOC_QUICK_DOCUMENTS:
        case LOC_QUICK_PICTURES:
            fm_load_location(LOC_THIS_PC);
            break;
        default:
            break;
    }
}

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
    gui_draw_gradient_rounded_rect(win->x + 10, nav_btn_y, 24, 24, 6, 0x00232B3C, 0x00161C28, 220);
    gui_draw_text16("<", win->x + 17, nav_btn_y + 4, back_col);

    // Forward Button [>]
    bool can_fwd = (g_fm_state.history_idx < g_fm_state.history_count - 1);
    uint32_t fwd_col = can_fwd ? 0x00FFFFFF : 0x00556677;
    gui_draw_gradient_rounded_rect(win->x + 38, nav_btn_y, 24, 24, 6, 0x00232B3C, 0x00161C28, 220);
    gui_draw_text16(">", win->x + 45, nav_btn_y + 4, fwd_col);

    // Up Button [^] (ToaruOS / Nautilus parent directory)
    gui_draw_gradient_rounded_rect(win->x + 66, nav_btn_y, 24, 24, 6, 0x00232B3C, 0x00161C28, 220);
    gui_draw_text16("^", win->x + 74, nav_btn_y + 4, 0x0000E5FF);

    // Home Button [~]
    gui_draw_gradient_rounded_rect(win->x + 94, nav_btn_y, 24, 24, 6, 0x00232B3C, 0x00161C28, 220);
    gui_draw_text16("~", win->x + 101, nav_btn_y + 4, 0x0000E676);

    // Breadcrumb Address Bar (x = 124, w = win->width - 328)
    int addr_x = win->x + 124;
    int addr_w = win->width - 328;
    if (addr_w < 160) addr_w = 160;
    gui_draw_rounded_rect(addr_x, nav_btn_y, addr_w, 24, 6, 0x000A0D14, 200);
    gui_draw_line(addr_x, nav_btn_y, addr_x + addr_w, nav_btn_y, 0x002D364A);
    gui_draw_text16(g_fm_state.breadcrumb_str, addr_x + 8, nav_btn_y + 4, 0x0000E5FF);

    // Search Input Box (x = win->width - 194, w = 184)
    int search_x = win->x + win->width - 194;
    int search_w = 184;
    uint32_t srch_border = g_fm_state.search_active ? 0x0000E5FF : 0x002D364A;
    gui_draw_rounded_rect(search_x, nav_btn_y, search_w, 24, 6, 0x000A0D14, 220);
    gui_draw_line(search_x, nav_btn_y, search_x + search_w, nav_btn_y, srch_border);

    if (g_fm_state.search_len > 0) {
        gui_draw_text16(g_fm_state.search_buf, search_x + 8, nav_btn_y + 4, 0x00FFFFFF);
    } else {
        gui_draw_text16("Search files...", search_x + 8, nav_btn_y + 4, 0x00556677);
    }

    // Action Toolbar (y = win->y + 38, h = 24)
    int tool_y = win->y + 38;
    // [+ New]
    gui_draw_gradient_rounded_rect(win->x + 10, tool_y, 60, 22, 5, 0x00262F42, 0x0019202D, 220);
    gui_draw_text16("+ New", win->x + 16, tool_y + 3, 0x0000E676);

    // [View Mode Toggle: Grid -> Tiles -> List]
    gui_draw_gradient_rounded_rect(win->x + 76, tool_y, 114, 22, 5, 0x00262F42, 0x0019202D, 220);
    const char* view_lbl = "View: Grid";
    if (g_fm_state.view_mode == VIEW_MODE_TILES) view_lbl = "View: Tiles";
    else if (g_fm_state.view_mode == VIEW_MODE_LIST) view_lbl = "View: List";
    gui_draw_text16(view_lbl, win->x + 84, tool_y + 3, 0x00FFFFFF);

    // [Refresh]
    gui_draw_gradient_rounded_rect(win->x + 196, tool_y, 68, 22, 5, 0x00262F42, 0x0019202D, 220);
    gui_draw_text16("Refresh", win->x + 202, tool_y + 3, 0x00FFAA00);

    // Horizontal Separator Line below toolbar
    gui_draw_line(win->x, win->y + 66, win->x + win->width, win->y + 66, 0x002A3245);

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
    } else if (g_fm_state.view_mode == VIEW_MODE_TILES) {
        // Detailed 2-Column Tiles (inspired by ToaruOS / GNOME Nautilus)
        int tile_w = (view_w - 32) / 2;
        if (tile_w < 180) tile_w = 180;
        int tile_h = 58;
        int pad_x = 10;
        int pad_y = 8;
        int cols = (view_w - 16) / (tile_w + pad_x);
        if (cols < 1) cols = 1;

        for (int i = 0; i < g_fm_state.item_count; i++) {
            file_item_t* it = &g_fm_state.items[i];
            if (g_fm_state.search_len > 0 && !fm_str_contains_ci(it->name, g_fm_state.search_buf)) {
                continue;
            }

            int r = displayed_count / cols;
            int c = displayed_count % cols;
            int cx = view_x + 10 + c * (tile_w + pad_x);
            int cy = view_y + 10 + r * (tile_h + pad_y);

            bool is_selected = (g_fm_state.selected_idx == i);

            if (is_selected) {
                gui_draw_gradient_rounded_rect(cx, cy, tile_w, tile_h, 8, 0x001B3356, 0x00112138, 240);
                gui_draw_rounded_rect(cx - 1, cy - 1, tile_w + 2, tile_h + 2, 8, 0x0000E5FF, 180);
            } else {
                gui_draw_gradient_rounded_rect(cx, cy, tile_w, tile_h, 8, 0x001C2234, 0x00121624, 210);
                gui_draw_line(cx + 6, cy, cx + tile_w - 6, cy, 0x002E3850);
            }

            // Tile Icon
            const uint32_t* icon_to_use = icon_document;
            if (it->cat == FILE_TYPE_FOLDER) icon_to_use = icon_folder;
            else if (it->cat == FILE_TYPE_IMAGE) icon_to_use = icon_image;
            else if (it->cat == FILE_TYPE_DOC) icon_to_use = icon_document;
            else if (it->cat == FILE_TYPE_EXEC) {
                if (it->name[0] == 'd' && it->name[1] == 'o') icon_to_use = icon_doom;
                else icon_to_use = icon_binary;
            }
            gui_draw_icon_scaled(icon_to_use, ICON_SIZE, ICON_SIZE, cx + 10, cy + 12, 32, 32);

            // Row 1: File Name
            gui_draw_text16(it->name, cx + 50, cy + 6, is_selected ? 0x00FFFFFF : 0x00E0E8F0);

            // Row 2: File Type Description (ToaruOS f->filetype)
            gui_draw_text16(it->type_desc, cx + 50, cy + 22, 0x008899AA);

            // Row 3: Human-Readable Size & Date
            char det_buf[48];
            fm_strcpy(det_buf, it->size_str, sizeof(det_buf));
            strcat(det_buf, " | ");
            strcat(det_buf, it->date_str);
            gui_draw_text16(det_buf, cx + 50, cy + 38, 0x0000E676);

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
            gui_draw_text16(it->type_desc, view_x + 340, row_y + 1, 0x009FB0C0);
            gui_draw_text16(it->size_str, view_x + 420, row_y + 1, 0x009FB0C0);

            displayed_count++;
        }
    }

    // 5. Bottom Status Bar (y = win->y + win->height - 24, h = 24)
    int sb_y = win->y + win->height - 24;
    gui_draw_rect(win->x, sb_y, win->width, 24, 0x000E1017);
    gui_draw_line(win->x, sb_y, win->x + win->width, sb_y, 0x00242B3C);

    if (g_fm_state.selected_idx < 0) {
        // Status Bar: Total items & human-readable total folder size (from ToaruOS update_status)
        char c_str[12], tot_sz_str[24];
        itoa(displayed_count, c_str, 10);
        fm_format_size(g_fm_state.total_folder_bytes, tot_sz_str);

        char items_msg[64];
        fm_strcpy(items_msg, c_str, sizeof(items_msg));
        strcat(items_msg, " items (Total: ");
        strcat(items_msg, tot_sz_str);
        strcat(items_msg, ")");
        gui_draw_text16(items_msg, win->x + 14, sb_y + 4, 0x008899AA);
    } else if (g_fm_state.selected_idx >= 0 && g_fm_state.selected_idx < g_fm_state.item_count) {
        // Status Bar: Selected item details (Name, Size, Type)
        file_item_t* sel = &g_fm_state.items[g_fm_state.selected_idx];
        char sel_msg[96];
        sel_msg[0] = '\"';
        sel_msg[1] = '\0';
        strcat(sel_msg, sel->name);
        strcat(sel_msg, "\" (");
        strcat(sel_msg, sel->size_str);
        strcat(sel_msg, ") | ");
        strcat(sel_msg, sel->type_desc);

        gui_draw_text16(sel_msg, win->x + 14, sb_y + 4, 0x0000E5FF);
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

    // 1. Navigation Buttons: Back [<], Forward [>], Up [^], Home [~]
    if (local_y >= 8 && local_y <= 34) {
        if (local_x >= 10 && local_x <= 34) {
            // Back
            if (g_fm_state.history_idx > 0) {
                g_fm_state.history_idx--;
                fm_load_location(g_fm_state.history_stack[g_fm_state.history_idx]);
            }
            return;
        }
        if (local_x >= 38 && local_x <= 62) {
            // Forward
            if (g_fm_state.history_idx < g_fm_state.history_count - 1) {
                g_fm_state.history_idx++;
                fm_load_location(g_fm_state.history_stack[g_fm_state.history_idx]);
            }
            return;
        }
        if (local_x >= 66 && local_x <= 90) {
            // Up [^] (Navigate to parent directory)
            fm_navigate_up();
            return;
        }
        if (local_x >= 94 && local_x <= 118) {
            // Home [~] (Jump to Desktop)
            fm_navigate_to(LOC_QUICK_DESKTOP);
            return;
        }

        // Breadcrumb Click: clicking "This PC" returns to This PC!
        if (local_x >= 124 && local_x <= win->width - 200) {
            if (local_x <= 190) {
                fm_navigate_to(LOC_THIS_PC);
            } else if (local_x <= 310) {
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

    // 2. Action Toolbar: [+ New], [View Mode: Grid / Tiles / List], [Refresh]
    if (local_y >= 38 && local_y <= 62) {
        if (local_x >= 10 && local_x <= 70) {
            // [+ New File]
            fm_add_item("new_file.txt", "DOC", FILE_TYPE_DOC, 0, "2026-10-30", "Text Document", 0x001E88E5);
            return;
        }
        if (local_x >= 76 && local_x <= 190) {
            // 3-way View toggle: Grid -> Tiles -> List
            g_fm_state.view_mode = (view_mode_t)((g_fm_state.view_mode + 1) % 3);
            return;
        }
        if (local_x >= 196 && local_x <= 264) {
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
        } else if (g_fm_state.view_mode == VIEW_MODE_TILES) {
            int tile_w = (view_w - 32) / 2;
            if (tile_w < 180) tile_w = 180;
            int tile_h = 58;
            int pad_x = 10;
            int pad_y = 8;
            int cols = (view_w - 16) / (tile_w + pad_x);
            if (cols < 1) cols = 1;

            int displayed = 0;
            for (int i = 0; i < g_fm_state.item_count; i++) {
                file_item_t* it = &g_fm_state.items[i];
                if (g_fm_state.search_len > 0 && !fm_str_contains_ci(it->name, g_fm_state.search_buf)) {
                    continue;
                }
                int r = displayed / cols;
                int c = displayed % cols;
                int cx = view_x + 10 + c * (tile_w + pad_x);
                int cy = view_y + 10 + r * (tile_h + pad_y);

                if (local_x >= cx && local_x <= cx + tile_w &&
                    local_y >= cy && local_y <= cy + tile_h) {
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
            // Double Click: clicked already selected item within reasonable time
            if (g_fm_state.selected_idx == clicked_item) {
                fm_activate_item(&g_fm_state.items[clicked_item]);
            } else {
                g_fm_state.selected_idx = clicked_item;
            }
            g_fm_state.last_click_idx = clicked_item;
            g_fm_state.last_click_tick = g_fm_state.click_ticks;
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
        g_fm_state.view_mode = (view_mode_t)((g_fm_state.view_mode + 1) % 3);
    } else if (c == '\b') {
        fm_navigate_up();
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
