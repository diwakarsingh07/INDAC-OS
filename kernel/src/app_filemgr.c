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
// FILE MANAGER DATA STRUCTURES & DEFINITIONS (Windows 11 Fluent + ToaruOS)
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
    LOC_QUICK_HOME = 0,
    LOC_QUICK_DESKTOP,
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
    VIEW_MODE_GRID  = 0, // Fluent Acrylic 116x90 Cards
    VIEW_MODE_TILES = 1, // Detailed 2-column Metadata Tiles
    VIEW_MODE_LIST  = 2  // Compact Column Table
} view_mode_t;

#define MAX_ITEMS 32
#define MAX_HISTORY 32

typedef struct {
    file_loc_t current_loc;
    char breadcrumb_str[128];
    view_mode_t view_mode;
    
    // Windows 11 Tabs
    int active_tab;
    char tab_titles[2][32];

    // Details / Inspector Pane Toggle
    bool inspector_open;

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
        case LOC_QUICK_HOME:
        case LOC_THIS_PC:
            fm_strcpy(g_fm_state.breadcrumb_str, "This PC", sizeof(g_fm_state.breadcrumb_str));
            fm_strcpy(g_fm_state.tab_titles[g_fm_state.active_tab], "This PC", 32);
            fm_add_item("Local Disk (C:)", "C:", FILE_TYPE_FOLDER, 0, "2026-10-30", "System Drive", 0x000078D4);
            fm_add_item("Media Drive (D:)", "D:", FILE_TYPE_FOLDER, 0, "2026-10-30", "Media Partition", 0x0000B294);
            break;

        case LOC_DRIVE_C:
            fm_strcpy(g_fm_state.breadcrumb_str, "This PC > Local Disk (C:)", sizeof(g_fm_state.breadcrumb_str));
            fm_strcpy(g_fm_state.tab_titles[g_fm_state.active_tab], "Local Disk (C:)", 32);
            fm_add_item("boot", "DIR", FILE_TYPE_FOLDER, 0, "2026-10-30", "File Folder", 0x00FFB300);
            fm_add_item("system", "DIR", FILE_TYPE_FOLDER, 0, "2026-10-30", "File Folder", 0x00FFB300);
            fm_add_item("apps", "DIR", FILE_TYPE_FOLDER, 0, "2026-10-30", "File Folder", 0x00FFB300);
            fm_add_item("kernel.sys", "ELF", FILE_TYPE_EXEC, 319488, "2026-10-30", "Kernel Core Executable", 0x0000E676);
            fm_add_item("limine.cfg", "CFG", FILE_TYPE_DOC, 1228, "2026-10-30", "Bootloader Config", 0x008E24AA);
            fm_add_item("system.log", "LOG", FILE_TYPE_DOC, 4608, "2026-10-30", "System Event Log", 0x000288D1);
            break;

        case LOC_DRIVE_C_BOOT:
            fm_strcpy(g_fm_state.breadcrumb_str, "This PC > Local Disk (C:) > boot", sizeof(g_fm_state.breadcrumb_str));
            fm_strcpy(g_fm_state.tab_titles[g_fm_state.active_tab], "boot", 32);
            fm_add_item("kernel", "ELF", FILE_TYPE_EXEC, 319488, "2026-10-30", "x86_64 ELF Kernel", 0x0000E676);
            fm_add_item("limine.sys", "SYS", FILE_TYPE_DOC, 49152, "2026-10-30", "Limine System Stage", 0x008E24AA);
            fm_add_item("limine-uefi.bin", "BIN", FILE_TYPE_EXEC, 131072, "2026-10-30", "UEFI Boot Image", 0x0000E676);
            break;

        case LOC_DRIVE_C_SYSTEM:
            fm_strcpy(g_fm_state.breadcrumb_str, "This PC > Local Disk (C:) > system", sizeof(g_fm_state.breadcrumb_str));
            fm_strcpy(g_fm_state.tab_titles[g_fm_state.active_tab], "system", 32);
            fm_add_item("drivers.cfg", "CFG", FILE_TYPE_DOC, 2150, "2026-10-30", "Driver Configuration", 0x008E24AA);
            fm_add_item("font_smooth.bin", "BIN", FILE_TYPE_OTHER, 1258291, "2026-10-30", "Typography Glyph Table", 0x005E35B1);
            fm_add_item("readme.txt", "DOC", FILE_TYPE_DOC, 3480, "2026-10-30", "Text Document", 0x001E88E5);
            fm_add_item("services.txt", "DOC", FILE_TYPE_DOC, 1843, "2026-10-30", "Text Document", 0x001E88E5);
            break;

        case LOC_DRIVE_C_APPS:
            fm_strcpy(g_fm_state.breadcrumb_str, "This PC > Local Disk (C:) > apps", sizeof(g_fm_state.breadcrumb_str));
            fm_strcpy(g_fm_state.tab_titles[g_fm_state.active_tab], "apps", 32);
            fm_add_item("test_app.elf", "ELF", FILE_TYPE_EXEC, 24576, "2026-10-30", "User-space App", 0x0000E676);
            fm_add_item("doom.elf", "ELF", FILE_TYPE_EXEC, 1887436, "2026-10-30", "DOOM Classic Game", 0x00FF3300);
            fm_add_item("terminal.elf", "ELF", FILE_TYPE_EXEC, 32768, "2026-10-30", "Quantum Terminal", 0x0000E676);
            fm_add_item("calculator.elf", "ELF", FILE_TYPE_EXEC, 28672, "2026-10-30", "Calculator Tool", 0x0000E676);
            fm_add_item("settings.cfg", "CFG", FILE_TYPE_DOC, 1536, "2026-10-30", "Settings Profile", 0x008E24AA);
            break;

        case LOC_DRIVE_D:
            fm_strcpy(g_fm_state.breadcrumb_str, "This PC > Media Drive (D:)", sizeof(g_fm_state.breadcrumb_str));
            fm_strcpy(g_fm_state.tab_titles[g_fm_state.active_tab], "Media Drive (D:)", 32);
            fm_add_item("wall.bmp", "BMP", FILE_TYPE_IMAGE, 1704094, "2026-10-30", "24-bit TrueColor Image", 0x00FF8F00);
            fm_add_item("avatar.bmp", "BMP", FILE_TYPE_IMAGE, 1080054, "2026-10-30", "24-bit TrueColor Image", 0x00FF8F00);
            fm_add_item("logo1.bmp", "BMP", FILE_TYPE_IMAGE, 1008054, "2026-10-30", "Bitmap Graphic", 0x00FF8F00);
            fm_add_item("logo2.bmp", "BMP", FILE_TYPE_IMAGE, 988854, "2026-10-30", "Bitmap Graphic", 0x00FF8F00);
            fm_add_item("doom.elf", "ELF", FILE_TYPE_EXEC, 1887436, "2026-10-30", "DOOM Game Engine", 0x00FF3300);
            fm_add_item("indacos.png", "PNG", FILE_TYPE_IMAGE, 460800, "2026-10-30", "Portable Network Graphic", 0x0000B0FF);
            break;

        case LOC_QUICK_DESKTOP:
            fm_strcpy(g_fm_state.breadcrumb_str, "Quick Access > Desktop", sizeof(g_fm_state.breadcrumb_str));
            fm_strcpy(g_fm_state.tab_titles[g_fm_state.active_tab], "Desktop", 32);
            fm_add_item("wall.bmp", "BMP", FILE_TYPE_IMAGE, 1704094, "2026-10-30", "24-bit TrueColor Image", 0x00FF8F00);
            fm_add_item("doom.elf", "ELF", FILE_TYPE_EXEC, 1887436, "2026-10-30", "DOOM Game Engine", 0x00FF3300);
            fm_add_item("test_app.elf", "ELF", FILE_TYPE_EXEC, 24576, "2026-10-30", "User Program", 0x0000E676);
            fm_add_item("readme.txt", "DOC", FILE_TYPE_DOC, 3480, "2026-10-30", "Text Document", 0x001E88E5);
            break;

        case LOC_QUICK_DOWNLOADS:
            fm_strcpy(g_fm_state.breadcrumb_str, "Quick Access > Downloads", sizeof(g_fm_state.breadcrumb_str));
            fm_strcpy(g_fm_state.tab_titles[g_fm_state.active_tab], "Downloads", 32);
            fm_add_item("doom.elf", "ELF", FILE_TYPE_EXEC, 1887436, "2026-10-30", "DOOM Game Engine", 0x00FF3300);
            fm_add_item("patch_v2.cfg", "CFG", FILE_TYPE_DOC, 12288, "2026-10-30", "Update Patch File", 0x008E24AA);
            fm_add_item("notes.doc", "DOC", FILE_TYPE_DOC, 5120, "2026-10-30", "Document File", 0x001E88E5);
            break;

        case LOC_QUICK_DOCUMENTS:
            fm_strcpy(g_fm_state.breadcrumb_str, "Quick Access > Documents", sizeof(g_fm_state.breadcrumb_str));
            fm_strcpy(g_fm_state.tab_titles[g_fm_state.active_tab], "Documents", 32);
            fm_add_item("readme.txt", "DOC", FILE_TYPE_DOC, 3480, "2026-10-30", "Text Document", 0x001E88E5);
            fm_add_item("license.txt", "DOC", FILE_TYPE_DOC, 1228, "2026-10-30", "Software License", 0x001E88E5);
            fm_add_item("services.txt", "DOC", FILE_TYPE_DOC, 1843, "2026-10-30", "Text Document", 0x001E88E5);
            fm_add_item("notes.doc", "DOC", FILE_TYPE_DOC, 5120, "2026-10-30", "Document File", 0x001E88E5);
            break;

        case LOC_QUICK_PICTURES:
            fm_strcpy(g_fm_state.breadcrumb_str, "Quick Access > Pictures", sizeof(g_fm_state.breadcrumb_str));
            fm_strcpy(g_fm_state.tab_titles[g_fm_state.active_tab], "Pictures", 32);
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
    g_fm_state.active_tab = 0;
    fm_strcpy(g_fm_state.tab_titles[0], "Local Disk (C:)", 32);
    fm_strcpy(g_fm_state.tab_titles[1], "This PC", 32);
    g_fm_state.inspector_open = true;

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
// DRAWING ROUTINES (Windows 11 Fluent Acrylic Design)
// ============================================================================

void app_filemgr_draw(window_t* win) {
    if (!win) return;
    g_fm_state.click_ticks++;

    // 1. Sleek Mica / Acrylic Window Frame
    gui_draw_gradient_rounded_rect(win->x, win->y, win->width, win->height, 12, 0x00161A24, 0x000E1118, 245);
    gui_draw_line(win->x + 12, win->y, win->x + win->width - 12, win->y, 0x003A4762);

    // ========================================================================
    // TIER 1: WINDOWS 11 TOP TAB BAR (y = win->y, h = 32)
    // ========================================================================
    int tab_y = win->y;
    int tab_h = 30;
    gui_draw_rect(win->x, tab_y, win->width, tab_h, 0x0010131C);
    gui_draw_line(win->x, tab_y + tab_h - 1, win->x + win->width, tab_y + tab_h - 1, 0x00273042);

    // Active Tab Capsule
    int tab_w = 170;
    int tab_x = win->x + 12;
    gui_draw_gradient_rounded_rect(tab_x, tab_y + 4, tab_w, 26, 6, 0x00222B3D, 0x00171D28, 235);
    gui_draw_line(tab_x + 6, tab_y + 4, tab_x + tab_w - 6, tab_y + 4, 0x003F4E6E);
    // Tab active neon bottom line
    gui_draw_rect(tab_x + 8, tab_y + 28, tab_w - 16, 2, 0x0000E5FF);

    // Tab Icon & Title
    gui_draw_icon_scaled(icon_folder, ICON_SIZE, ICON_SIZE, tab_x + 8, tab_y + 8, 16, 16);
    char tab_display[18];
    fm_strcpy(tab_display, g_fm_state.tab_titles[g_fm_state.active_tab], 14);
    if (strlen(g_fm_state.tab_titles[g_fm_state.active_tab]) > 13) {
        tab_display[11] = '.'; tab_display[12] = '.'; tab_display[13] = '\0';
    }
    gui_draw_text16(tab_display, tab_x + 28, tab_y + 8, 0x00FFFFFF);
    // Tab Close Cross [x]
    gui_draw_text16("x", tab_x + tab_w - 18, tab_y + 8, 0x008899AA);

    // [+] New Tab Button
    int new_tab_x = tab_x + tab_w + 6;
    gui_draw_gradient_rounded_rect(new_tab_x, tab_y + 6, 22, 22, 5, 0x001E2535, 0x00141924, 200);
    gui_draw_text16("+", new_tab_x + 6, tab_y + 8, 0x009FB0C0);

    // ========================================================================
    // TIER 2: MODERN ADDRESS & NAVIGATION BAR (y = win->y + 30, h = 38)
    // ========================================================================
    int nav_bar_y = win->y + 30;
    gui_draw_rect(win->x, nav_bar_y, win->width, 38, 0x00131722);
    gui_draw_line(win->x, nav_bar_y + 37, win->x + win->width, nav_bar_y + 37, 0x00222A3A);

    int btn_y = nav_bar_y + 6;

    // Back [<]
    bool can_back = (g_fm_state.history_idx > 0);
    gui_draw_gradient_rounded_rect(win->x + 10, btn_y, 26, 26, 6, 0x00222A3C, 0x00161C28, 220);
    gui_draw_text16("<", win->x + 18, btn_y + 4, can_back ? 0x00FFFFFF : 0x00506075);

    // Forward [>]
    bool can_fwd = (g_fm_state.history_idx < g_fm_state.history_count - 1);
    gui_draw_gradient_rounded_rect(win->x + 40, btn_y, 26, 26, 6, 0x00222A3C, 0x00161C28, 220);
    gui_draw_text16(">", win->x + 48, btn_y + 4, can_fwd ? 0x00FFFFFF : 0x00506075);

    // Up [^]
    gui_draw_gradient_rounded_rect(win->x + 70, btn_y, 26, 26, 6, 0x00222A3C, 0x00161C28, 220);
    gui_draw_text16("^", win->x + 79, btn_y + 4, 0x0000E5FF);

    // Refresh [o]
    gui_draw_gradient_rounded_rect(win->x + 100, btn_y, 26, 26, 6, 0x00222A3C, 0x00161C28, 220);
    gui_draw_text16("o", win->x + 108, btn_y + 4, 0x00FFAA00);

    // Breadcrumb Address Capsule Bar (x = 132, w = win->width - 350)
    int addr_x = win->x + 132;
    int addr_w = win->width - 350;
    if (addr_w < 160) addr_w = 160;

    gui_draw_rounded_rect(addr_x, btn_y, addr_w, 26, 6, 0x000A0D15, 230);
    gui_draw_line(addr_x + 4, btn_y, addr_x + addr_w - 4, btn_y, 0x002D374D);

    // Render interactive breadcrumb chips: [ This PC ] > [ Drive ] > [ folder ]
    int bc_x = addr_x + 8;
    gui_draw_icon_scaled(icon_app_generic, ICON_SIZE, ICON_SIZE, bc_x, btn_y + 5, 16, 16);
    bc_x += 20;

    if (g_fm_state.current_loc == LOC_THIS_PC || g_fm_state.current_loc == LOC_QUICK_HOME) {
        gui_draw_text16("This PC", bc_x, btn_y + 5, 0x0000E5FF);
    } else {
        gui_draw_text16("This PC", bc_x, btn_y + 5, 0x009FB0C0);
        bc_x += 64;
        gui_draw_text16(">", bc_x, btn_y + 5, 0x00556677);
        bc_x += 14;

        if (g_fm_state.current_loc == LOC_DRIVE_C ||
            g_fm_state.current_loc == LOC_DRIVE_C_BOOT ||
            g_fm_state.current_loc == LOC_DRIVE_C_SYSTEM ||
            g_fm_state.current_loc == LOC_DRIVE_C_APPS) {
            
            bool is_leaf = (g_fm_state.current_loc == LOC_DRIVE_C);
            gui_draw_text16("Local Disk (C:)", bc_x, btn_y + 5, is_leaf ? 0x0000E5FF : 0x009FB0C0);
            bc_x += 114;

            if (!is_leaf) {
                gui_draw_text16(">", bc_x, btn_y + 5, 0x00556677);
                bc_x += 14;
                const char* sub = "boot";
                if (g_fm_state.current_loc == LOC_DRIVE_C_SYSTEM) sub = "system";
                else if (g_fm_state.current_loc == LOC_DRIVE_C_APPS) sub = "apps";
                gui_draw_text16(sub, bc_x, btn_y + 5, 0x0000E5FF);
            }
        } else if (g_fm_state.current_loc == LOC_DRIVE_D) {
            gui_draw_text16("Media Drive (D:)", bc_x, btn_y + 5, 0x0000E5FF);
        } else {
            // Quick access paths
            const char* qname = "Desktop";
            if (g_fm_state.current_loc == LOC_QUICK_DOWNLOADS) qname = "Downloads";
            else if (g_fm_state.current_loc == LOC_QUICK_DOCUMENTS) qname = "Documents";
            else if (g_fm_state.current_loc == LOC_QUICK_PICTURES) qname = "Pictures";
            gui_draw_text16(qname, bc_x, btn_y + 5, 0x0000E5FF);
        }
    }

    // Modern Search Input Box (Right side)
    int search_x = win->x + win->width - 208;
    int search_w = 198;
    uint32_t srch_border = g_fm_state.search_active ? 0x0000E5FF : 0x002E394E;
    gui_draw_rounded_rect(search_x, btn_y, search_w, 26, 6, 0x000A0D15, 230);
    gui_draw_line(search_x + 4, btn_y, search_x + search_w - 4, btn_y, srch_border);

    gui_draw_text16("?", search_x + 8, btn_y + 5, 0x0000E5FF);
    if (g_fm_state.search_len > 0) {
        gui_draw_text16(g_fm_state.search_buf, search_x + 24, btn_y + 5, 0x00FFFFFF);
    } else {
        gui_draw_text16("Search files...", search_x + 24, btn_y + 5, 0x00556677);
    }

    // ========================================================================
    // TIER 3: FLUENT COMMAND BAR / RIBBON (y = win->y + 68, h = 34)
    // ========================================================================
    int rib_y = win->y + 68;
    gui_draw_rect(win->x, rib_y, win->width, 34, 0x0011151F);
    gui_draw_line(win->x, rib_y + 33, win->x + win->width, rib_y + 33, 0x00242D3E);

    int rx = win->x + 12;
    int ry = rib_y + 5;

    // [+ New]
    gui_draw_gradient_rounded_rect(rx, ry, 68, 24, 5, 0x00242D3E, 0x00171D28, 220);
    gui_draw_text16("+ New", rx + 10, ry + 4, 0x0000E676);
    rx += 76;

    // Divider
    gui_draw_line(rx, ry + 2, rx, ry + 22, 0x002B3549);
    rx += 8;

    // [Cut]
    gui_draw_gradient_rounded_rect(rx, ry, 48, 24, 5, 0x00242D3E, 0x00171D28, 220);
    gui_draw_text16("Cut", rx + 12, ry + 4, 0x00C0D0E0);
    rx += 54;

    // [Copy]
    gui_draw_gradient_rounded_rect(rx, ry, 54, 24, 5, 0x00242D3E, 0x00171D28, 220);
    gui_draw_text16("Copy", rx + 10, ry + 4, 0x00C0D0E0);
    rx += 60;

    // [Delete]
    gui_draw_gradient_rounded_rect(rx, ry, 62, 24, 5, 0x00242D3E, 0x00171D28, 220);
    gui_draw_text16("Delete", rx + 8, ry + 4, 0x00FF5252);
    rx += 70;

    // Divider
    gui_draw_line(rx, ry + 2, rx, ry + 22, 0x002B3549);
    rx += 8;

    // [Sort]
    gui_draw_gradient_rounded_rect(rx, ry, 56, 24, 5, 0x00242D3E, 0x00171D28, 220);
    gui_draw_text16("Sort", rx + 12, ry + 4, 0x00C0D0E0);
    rx += 64;

    // [View Mode Toggle: Grid / Tiles / List]
    gui_draw_gradient_rounded_rect(rx, ry, 108, 24, 5, 0x00242D3E, 0x00171D28, 220);
    const char* view_lbl = "View: Grid";
    if (g_fm_state.view_mode == VIEW_MODE_TILES) view_lbl = "View: Tiles";
    else if (g_fm_state.view_mode == VIEW_MODE_LIST) view_lbl = "View: List";
    gui_draw_text16(view_lbl, rx + 10, ry + 4, 0x0000E5FF);
    rx += 116;

    // [Details Toggle] (Right flank of ribbon)
    int det_btn_x = win->x + win->width - 86;
    uint32_t det_bg = g_fm_state.inspector_open ? 0x000078D4 : 0x00242D3E;
    gui_draw_gradient_rounded_rect(det_btn_x, ry, 76, 24, 5, det_bg, 0x00171D28, 220);
    gui_draw_text16("Details", det_btn_x + 10, ry + 4, g_fm_state.inspector_open ? 0x00FFFFFF : 0x009FB0C0);

    // ========================================================================
    // TIER 4: WORKSPACE (Sidebar + Viewport + Inspector)
    // ========================================================================
    int body_y = win->y + 102;
    int body_h = win->height - 102 - 24;

    // --- Left Sidebar (w = 168) ---
    int side_w = 168;
    gui_draw_rect(win->x, body_y, side_w, body_h, 0x0010131D);
    gui_draw_line(win->x + side_w, body_y, win->x + side_w, body_y + body_h, 0x00232B3B);

    // Section 1: FAVORITES
    gui_draw_text16("FAVORITES", win->x + 14, body_y + 10, 0x006C7D93);

    const char* fav_names[5] = { "Home", "Desktop", "Downloads", "Documents", "Pictures" };
    file_loc_t fav_locs[5] = { LOC_QUICK_HOME, LOC_QUICK_DESKTOP, LOC_QUICK_DOWNLOADS, LOC_QUICK_DOCUMENTS, LOC_QUICK_PICTURES };
    const uint32_t* fav_icons[5] = { icon_app_generic, icon_terminal, icon_folder, icon_document, icon_image };

    for (int i = 0; i < 5; i++) {
        int item_y = body_y + 28 + (i * 26);
        bool is_sel = (g_fm_state.current_loc == fav_locs[i]);
        if (is_sel) {
            gui_draw_rounded_rect(win->x + 8, item_y - 2, side_w - 16, 24, 6, 0x001B3456, 180);
            gui_draw_rect(win->x + 8, item_y + 2, 3, 16, 0x0000E5FF);
        }
        gui_draw_icon_scaled(fav_icons[i], ICON_SIZE, ICON_SIZE, win->x + 16, item_y + 2, 16, 16);
        gui_draw_text16(fav_names[i], win->x + 38, item_y + 2, is_sel ? 0x00FFFFFF : 0x00A0B0C4);
    }

    // Section 2: THIS PC / DRIVES
    int pc_y = body_y + 166;
    gui_draw_text16("THIS PC", win->x + 14, pc_y, 0x006C7D93);

    const char* pc_names[3] = { "This PC", "Local Disk (C:)", "Media Drive (D:)" };
    file_loc_t pc_locs[3] = { LOC_THIS_PC, LOC_DRIVE_C, LOC_DRIVE_D };
    const uint32_t* pc_icons[3] = { icon_app_generic, icon_binary, icon_music };

    for (int i = 0; i < 3; i++) {
        int item_y = pc_y + 20 + (i * 26);
        bool is_sel = (g_fm_state.current_loc == pc_locs[i] ||
                      (pc_locs[i] == LOC_DRIVE_C && (g_fm_state.current_loc == LOC_DRIVE_C_BOOT ||
                                                     g_fm_state.current_loc == LOC_DRIVE_C_SYSTEM ||
                                                     g_fm_state.current_loc == LOC_DRIVE_C_APPS)));
        if (is_sel) {
            gui_draw_rounded_rect(win->x + 8, item_y - 2, side_w - 16, 24, 6, 0x001B3456, 180);
            gui_draw_rect(win->x + 8, item_y + 2, 3, 16, 0x0000E5FF);
        }
        gui_draw_icon_scaled(pc_icons[i], ICON_SIZE, ICON_SIZE, win->x + 16, item_y + 2, 16, 16);
        gui_draw_text16(pc_names[i], win->x + 38, item_y + 2, is_sel ? 0x00FFFFFF : 0x00A0B0C4);
    }

    // --- Right Inspector / Details Pane (w = 188) ---
    int insp_w = g_fm_state.inspector_open ? 188 : 0;
    int insp_x = win->x + win->width - insp_w;

    if (g_fm_state.inspector_open) {
        gui_draw_gradient_rounded_rect(insp_x, body_y, insp_w, body_h, 0, 0x00131722, 0x000E1118, 240);
        gui_draw_line(insp_x, body_y, insp_x, body_y + body_h, 0x00263042);

        gui_draw_text16("PROPERTIES", insp_x + 14, body_y + 10, 0x0000E5FF);

        if (g_fm_state.selected_idx >= 0 && g_fm_state.selected_idx < g_fm_state.item_count) {
            file_item_t* sel = &g_fm_state.items[g_fm_state.selected_idx];

            // Preview Tile (large icon centered)
            int prev_box_y = body_y + 32;
            gui_draw_gradient_rounded_rect(insp_x + 14, prev_box_y, insp_w - 28, 76, 8, 0x001D2436, 0x00121723, 220);
            gui_draw_line(insp_x + 20, prev_box_y, insp_x + insp_w - 20, prev_box_y, 0x0033405C);

            const uint32_t* picon = icon_document;
            if (sel->cat == FILE_TYPE_FOLDER) picon = icon_folder;
            else if (sel->cat == FILE_TYPE_IMAGE) picon = icon_image;
            else if (sel->cat == FILE_TYPE_EXEC) picon = (sel->name[0] == 'd') ? icon_doom : icon_binary;
            gui_draw_icon_scaled(picon, ICON_SIZE, ICON_SIZE, insp_x + (insp_w / 2) - 20, prev_box_y + 18, 40, 40);

            // File Name in Prominent Text
            char p_name[16];
            fm_strcpy(p_name, sel->name, 14);
            if (strlen(sel->name) > 13) {
                p_name[10] = '.'; p_name[11] = '.'; p_name[12] = '.'; p_name[13] = '\0';
            }
            gui_draw_text16(p_name, insp_x + 14, prev_box_y + 86, 0x00FFFFFF);

            // File Type Pill Badge
            gui_draw_rounded_rect(insp_x + 14, prev_box_y + 106, 70, 18, 4, sel->badge_color, 120);
            gui_draw_text16(sel->badge, insp_x + 22, prev_box_y + 107, 0x00FFFFFF);

            // Metadata Lines
            int meta_y = prev_box_y + 132;
            gui_draw_text16("Size:", insp_x + 14, meta_y, 0x006C7D93);
            gui_draw_text16(sel->size_str, insp_x + 14, meta_y + 16, 0x0000E676);

            meta_y += 38;
            gui_draw_text16("Modified:", insp_x + 14, meta_y, 0x006C7D93);
            gui_draw_text16(sel->date_str, insp_x + 14, meta_y + 16, 0x00C0D0E0);

            meta_y += 38;
            gui_draw_text16("Attributes:", insp_x + 14, meta_y, 0x006C7D93);
            gui_draw_text16("Read / Write", insp_x + 14, meta_y + 16, 0x00FFAA00);

            // Action Button [Open File]
            int act_y = body_y + body_h - 40;
            gui_draw_gradient_rounded_rect(insp_x + 14, act_y, insp_w - 28, 28, 6, 0x000078D4, 0x00005BA1, 240);
            gui_draw_text16("Open File", insp_x + (insp_w / 2) - 34, act_y + 6, 0x00FFFFFF);
        } else {
            // No selection - Folder Summary
            int sm_y = body_y + 40;
            gui_draw_text16("Folder Details", insp_x + 14, sm_y, 0x00FFFFFF);
            sm_y += 24;
            char itm_cnt_str[16];
            itoa(g_fm_state.item_count, itm_cnt_str, 10);
            strcat(itm_cnt_str, " items");
            gui_draw_text16(itm_cnt_str, insp_x + 14, sm_y, 0x0000E676);

            sm_y += 24;
            char sz_cnt_str[24];
            fm_format_size(g_fm_state.total_folder_bytes, sz_cnt_str);
            gui_draw_text16(sz_cnt_str, insp_x + 14, sm_y, 0x0000E5FF);
        }
    }

    // --- Main Center Viewport ---
    int view_x = win->x + side_w + 1;
    int view_w = win->width - side_w - insp_w - 1;
    int view_y = body_y;
    int view_h = body_h;

    // Viewport background
    gui_draw_rect(view_x, view_y, view_w, view_h, 0x000A0D14);

    int displayed_count = 0;

    // SPECIAL MODE: Windows 11 "This PC" Drive Cards
    if (g_fm_state.current_loc == LOC_THIS_PC || g_fm_state.current_loc == LOC_QUICK_HOME) {
        gui_draw_text16("Devices and drives (2)", view_x + 16, view_y + 14, 0x00FFFFFF);

        // Card 1: Local Disk (C:)
        int card1_y = view_y + 40;
        int dcard_w = view_w - 32;
        if (dcard_w > 340) dcard_w = 340;
        int dcard_h = 76;

        bool sel_c = (g_fm_state.selected_idx == 0);
        uint32_t c_bg = sel_c ? 0x001B3458 : 0x00151B28;
        gui_draw_gradient_rounded_rect(view_x + 16, card1_y, dcard_w, dcard_h, 8, c_bg, 0x000F131E, 230);
        gui_draw_line(view_x + 22, card1_y, view_x + 16 + dcard_w - 6, card1_y, sel_c ? 0x0000E5FF : 0x002B374D);

        gui_draw_icon_scaled(icon_binary, ICON_SIZE, ICON_SIZE, view_x + 28, card1_y + 14, 36, 36);
        gui_draw_text16("Local Disk (C:)", view_x + 74, card1_y + 12, 0x00FFFFFF);
        gui_draw_text16("1.42 GB free of 2.00 GB", view_x + 74, card1_y + 48, 0x008899AA);

        // Progress capacity meter
        gui_draw_rounded_rect(view_x + 74, card1_y + 32, dcard_w - 90, 8, 4, 0x00222A3C, 240);
        int fill_w = (dcard_w - 90) * 71 / 100;
        gui_draw_rounded_rect(view_x + 74, card1_y + 32, fill_w, 8, 4, 0x000078D4, 255);

        // Card 2: Media Drive (D:)
        int card2_y = card1_y + dcard_h + 14;
        bool sel_d = (g_fm_state.selected_idx == 1);
        uint32_t d_bg = sel_d ? 0x001B3458 : 0x00151B28;
        gui_draw_gradient_rounded_rect(view_x + 16, card2_y, dcard_w, dcard_h, 8, d_bg, 0x000F131E, 230);
        gui_draw_line(view_x + 22, card2_y, view_x + 16 + dcard_w - 6, card2_y, sel_d ? 0x0000E5FF : 0x002B374D);

        gui_draw_icon_scaled(icon_music, ICON_SIZE, ICON_SIZE, view_x + 28, card2_y + 14, 36, 36);
        gui_draw_text16("Media Drive (D:)", view_x + 74, card2_y + 12, 0x00FFFFFF);
        gui_draw_text16("780 MB free of 1.00 GB", view_x + 74, card2_y + 48, 0x008899AA);

        // Progress capacity meter
        gui_draw_rounded_rect(view_x + 74, card2_y + 32, dcard_w - 90, 8, 4, 0x00222A3C, 240);
        int fill_d = (dcard_w - 90) * 35 / 100;
        gui_draw_rounded_rect(view_x + 74, card2_y + 32, fill_d, 8, 4, 0x0000B294, 255);

        displayed_count = 2;
    } else if (g_fm_state.view_mode == VIEW_MODE_GRID) {
        // Fluent Elevated 116x92 Glass Cards Grid
        int card_w = 116;
        int card_h = 92;
        int pad_x = 12;
        int pad_y = 12;
        int cols = (view_w - 20) / (card_w + pad_x);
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

            // Card frosted background & 3D bevel
            if (is_selected) {
                gui_draw_gradient_rounded_rect(cx, cy, card_w, card_h, 8, 0x001F3B66, 0x0013243F, 240);
                gui_draw_rounded_rect(cx - 1, cy - 1, card_w + 2, card_h + 2, 8, 0x0000E5FF, 200);
            } else {
                gui_draw_gradient_rounded_rect(cx, cy, card_w, card_h, 8, 0x001B2232, 0x00111622, 210);
                gui_draw_line(cx + 6, cy, cx + card_w - 6, cy, 0x002F3A52);
            }

            // Real visual icons from icons.h (scaled to 34x34)
            const uint32_t* icon_to_use = icon_document;
            if (it->cat == FILE_TYPE_FOLDER) icon_to_use = icon_folder;
            else if (it->cat == FILE_TYPE_IMAGE) icon_to_use = icon_image;
            else if (it->cat == FILE_TYPE_DOC) icon_to_use = icon_document;
            else if (it->cat == FILE_TYPE_EXEC) {
                if (it->name[0] == 'd' && it->name[1] == 'o') icon_to_use = icon_doom;
                else icon_to_use = icon_binary;
            }

            int icon_x = cx + (card_w / 2) - 17;
            int icon_y = cy + 12;
            gui_draw_icon_scaled(icon_to_use, ICON_SIZE, ICON_SIZE, icon_x, icon_y, 34, 34);

            // Badge Pill in top-right
            gui_draw_rounded_rect(cx + card_w - 38, cy + 6, 32, 14, 3, it->badge_color, 140);
            gui_draw_text16(it->badge, cx + card_w - 34, cy + 6, 0x00FFFFFF);

            // File Name Text
            char display_name[14];
            int n_len = (int)strlen(it->name);
            if (n_len > 11) {
                for (int k = 0; k < 8; k++) display_name[k] = it->name[k];
                display_name[8] = '.'; display_name[9] = '.'; display_name[10] = '.'; display_name[11] = '\0';
            } else {
                fm_strcpy(display_name, it->name, sizeof(display_name));
            }

            int name_tw = gui_text16_width(display_name);
            int name_x = cx + (card_w / 2) - (name_tw / 2);
            gui_draw_text16(display_name, name_x, cy + 54, is_selected ? 0x00FFFFFF : 0x00D0DBE5);

            // Size caption
            int sz_tw = gui_text16_width(it->size_str);
            gui_draw_text16(it->size_str, cx + (card_w / 2) - (sz_tw / 2), cy + 72, 0x007889A0);

            displayed_count++;
        }
    } else if (g_fm_state.view_mode == VIEW_MODE_TILES) {
        // Detailed 2-Column Tiles
        int tile_w = (view_w - 32) / 2;
        if (tile_w < 180) tile_w = 180;
        int tile_h = 60;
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
                gui_draw_gradient_rounded_rect(cx, cy, tile_w, tile_h, 8, 0x001F3B66, 0x0013243F, 240);
                gui_draw_rounded_rect(cx - 1, cy - 1, tile_w + 2, tile_h + 2, 8, 0x0000E5FF, 200);
            } else {
                gui_draw_gradient_rounded_rect(cx, cy, tile_w, tile_h, 8, 0x001B2232, 0x00111622, 210);
                gui_draw_line(cx + 6, cy, cx + tile_w - 6, cy, 0x002F3A52);
            }

            const uint32_t* icon_to_use = icon_document;
            if (it->cat == FILE_TYPE_FOLDER) icon_to_use = icon_folder;
            else if (it->cat == FILE_TYPE_IMAGE) icon_to_use = icon_image;
            else if (it->cat == FILE_TYPE_DOC) icon_to_use = icon_document;
            else if (it->cat == FILE_TYPE_EXEC) {
                if (it->name[0] == 'd' && it->name[1] == 'o') icon_to_use = icon_doom;
                else icon_to_use = icon_binary;
            }
            gui_draw_icon_scaled(icon_to_use, ICON_SIZE, ICON_SIZE, cx + 10, cy + 13, 34, 34);

            // Row 1: File Name
            gui_draw_text16(it->name, cx + 52, cy + 6, is_selected ? 0x00FFFFFF : 0x00E0E8F0);

            // Row 2: File Type Description
            gui_draw_text16(it->type_desc, cx + 52, cy + 24, 0x008899AA);

            // Row 3: Human-Readable Size & Date
            char det_buf[48];
            fm_strcpy(det_buf, it->size_str, sizeof(det_buf));
            strcat(det_buf, " | ");
            strcat(det_buf, it->date_str);
            gui_draw_text16(det_buf, cx + 52, cy + 40, 0x0000E676);

            displayed_count++;
        }
    } else {
        // Detailed Table List View
        int th_y = view_y + 8;
        gui_draw_gradient_rounded_rect(view_x + 8, th_y, view_w - 16, 24, 4, 0x001A2131, 0x00121723, 230);
        gui_draw_text16("Name", view_x + 18, th_y + 4, 0x0000E5FF);
        gui_draw_text16("Date Modified", view_x + 180, th_y + 4, 0x007889A0);
        gui_draw_text16("Type", view_x + 280, th_y + 4, 0x007889A0);
        gui_draw_text16("Size", view_x + 360, th_y + 4, 0x007889A0);

        for (int i = 0; i < g_fm_state.item_count; i++) {
            file_item_t* it = &g_fm_state.items[i];
            if (g_fm_state.search_len > 0 && !fm_str_contains_ci(it->name, g_fm_state.search_buf)) {
                continue;
            }

            int row_y = view_y + 38 + (displayed_count * 24);
            bool is_selected = (g_fm_state.selected_idx == i);

            if (is_selected) {
                gui_draw_rounded_rect(view_x + 8, row_y - 2, view_w - 16, 22, 4, 0x000078D4, 90);
                gui_draw_rect(view_x + 8, row_y + 2, 3, 14, 0x0000E5FF);
            } else if (displayed_count % 2 == 1) {
                gui_draw_rect(view_x + 8, row_y - 2, view_w - 16, 22, 0x000E1119);
            }

            const uint32_t* row_icon = icon_document;
            if (it->cat == FILE_TYPE_FOLDER) row_icon = icon_folder;
            else if (it->cat == FILE_TYPE_IMAGE) row_icon = icon_image;
            else if (it->cat == FILE_TYPE_DOC) row_icon = icon_document;
            else if (it->cat == FILE_TYPE_EXEC) row_icon = (it->name[0] == 'd') ? icon_doom : icon_binary;

            gui_draw_icon_scaled(row_icon, ICON_SIZE, ICON_SIZE, view_x + 16, row_y + 2, 16, 16);

            gui_draw_text16(it->name, view_x + 40, row_y + 2, is_selected ? 0x00FFFFFF : 0x00D0DBE5);
            gui_draw_text16(it->date_str, view_x + 180, row_y + 2, 0x007889A0);
            gui_draw_text16(it->type_desc, view_x + 280, row_y + 2, 0x009FB0C0);
            gui_draw_text16(it->size_str, view_x + 360, row_y + 2, 0x009FB0C0);

            displayed_count++;
        }
    }

    // ========================================================================
    // TIER 5: BOTTOM STATUS BAR (y = win->y + win->height - 24, h = 24)
    // ========================================================================
    int sb_y = win->y + win->height - 24;
    gui_draw_rect(win->x, sb_y, win->width, 24, 0x000C0F16);
    gui_draw_line(win->x, sb_y, win->x + win->width, sb_y, 0x00222A3B);

    if (g_fm_state.selected_idx < 0) {
        char c_str[12], tot_sz_str[24];
        itoa(displayed_count, c_str, 10);
        fm_format_size(g_fm_state.total_folder_bytes, tot_sz_str);

        char items_msg[64];
        fm_strcpy(items_msg, c_str, sizeof(items_msg));
        strcat(items_msg, " items | Total size: ");
        strcat(items_msg, tot_sz_str);
        gui_draw_text16(items_msg, win->x + 14, sb_y + 4, 0x008899AA);
    } else if (g_fm_state.selected_idx >= 0 && g_fm_state.selected_idx < g_fm_state.item_count) {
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

    // Right-side view mode pills in status bar
    int qv_x = win->x + win->width - 70;
    gui_draw_text16("[#]", qv_x, sb_y + 4, (g_fm_state.view_mode == VIEW_MODE_GRID) ? 0x0000E5FF : 0x00667788);
    gui_draw_text16("[=]", qv_x + 22, sb_y + 4, (g_fm_state.view_mode == VIEW_MODE_TILES) ? 0x0000E5FF : 0x00667788);
    gui_draw_text16("[-]", qv_x + 44, sb_y + 4, (g_fm_state.view_mode == VIEW_MODE_LIST) ? 0x0000E5FF : 0x00667788);
}

// ============================================================================
// FILE ACTIVATION / DOUBLE CLICK HANDLER
// ============================================================================

static void fm_activate_item(file_item_t* it) {
    if (!it) return;

    if (it->cat == FILE_TYPE_FOLDER) {
        if (strcmp(it->name, "Local Disk (C:)") == 0) fm_navigate_to(LOC_DRIVE_C);
        else if (strcmp(it->name, "Media Drive (D:)") == 0) fm_navigate_to(LOC_DRIVE_D);
        else if (strcmp(it->name, "boot") == 0) fm_navigate_to(LOC_DRIVE_C_BOOT);
        else if (strcmp(it->name, "system") == 0) fm_navigate_to(LOC_DRIVE_C_SYSTEM);
        else if (strcmp(it->name, "apps") == 0) fm_navigate_to(LOC_DRIVE_C_APPS);
        return;
    }

    if (it->cat == FILE_TYPE_IMAGE) {
        app_viewer_open_image(it->name);
        return;
    }

    if (it->cat == FILE_TYPE_DOC) {
        app_viewer_open_doc(it->name);
        return;
    }

    if (it->cat == FILE_TYPE_EXEC) {
        if (strcmp(it->name, "doom.elf") == 0 || strcmp(it->name, "doom") == 0) {
            app_doom_open();
        } else if (strcmp(it->name, "test_app.elf") == 0) {
            app_viewer_open_doc("readme.txt");
        }
    }
}

// ============================================================================
// MOUSE CLICK HANDLER
// ============================================================================

void app_filemgr_click(window_t* win, int local_x, int local_y) {
    if (!win) return;

    // 1. Windows 11 Tabs (y in [0, 30])
    if (local_y >= 0 && local_y <= 30) {
        if (local_x >= 12 && local_x <= 182) {
            // Click active tab
            return;
        }
        if (local_x >= 188 && local_x <= 212) {
            // [+] New Tab button: navigate to This PC
            fm_navigate_to(LOC_THIS_PC);
            return;
        }
    }

    // 2. Navigation Pill Bar (y in [30, 68])
    if (local_y >= 30 && local_y <= 68) {
        // Back [<]
        if (local_x >= 10 && local_x <= 36) {
            if (g_fm_state.history_idx > 0) {
                g_fm_state.history_idx--;
                fm_load_location(g_fm_state.history_stack[g_fm_state.history_idx]);
            }
            return;
        }
        // Forward [>]
        if (local_x >= 40 && local_x <= 66) {
            if (g_fm_state.history_idx < g_fm_state.history_count - 1) {
                g_fm_state.history_idx++;
                fm_load_location(g_fm_state.history_stack[g_fm_state.history_idx]);
            }
            return;
        }
        // Up [^]
        if (local_x >= 70 && local_x <= 96) {
            fm_navigate_up();
            return;
        }
        // Refresh [o]
        if (local_x >= 100 && local_x <= 126) {
            fm_load_location(g_fm_state.current_loc);
            return;
        }

        // Breadcrumb clicks
        if (local_x >= 132 && local_x <= win->width - 215) {
            if (local_x <= 220) {
                fm_navigate_to(LOC_THIS_PC);
            } else if (local_x <= 340) {
                fm_navigate_to(LOC_DRIVE_C);
            }
            return;
        }

        // Search Focus
        if (local_x >= win->width - 208 && local_x <= win->width - 10) {
            g_fm_state.search_active = true;
            return;
        }
    }

    // 3. Command Ribbon (y in [68, 102])
    if (local_y >= 68 && local_y <= 102) {
        int rx = 12;
        // [+ New]
        if (local_x >= rx && local_x <= rx + 68) {
            fm_add_item("new_file.txt", "DOC", FILE_TYPE_DOC, 0, "2026-10-30", "Text Document", 0x001E88E5);
            return;
        }
        rx += 76 + 8; // skip divider
        // Cut
        if (local_x >= rx && local_x <= rx + 48) return;
        rx += 54;
        // Copy
        if (local_x >= rx && local_x <= rx + 54) return;
        rx += 60;
        // Delete
        if (local_x >= rx && local_x <= rx + 62) {
            if (g_fm_state.selected_idx >= 0 && g_fm_state.selected_idx < g_fm_state.item_count) {
                for (int d = g_fm_state.selected_idx; d < g_fm_state.item_count - 1; d++) {
                    g_fm_state.items[d] = g_fm_state.items[d + 1];
                }
                g_fm_state.item_count--;
                g_fm_state.selected_idx = -1;
            }
            return;
        }
        rx += 70 + 8; // skip divider
        // Sort
        if (local_x >= rx && local_x <= rx + 56) return;
        rx += 64;
        // View Mode Toggle
        if (local_x >= rx && local_x <= rx + 108) {
            g_fm_state.view_mode = (view_mode_t)((g_fm_state.view_mode + 1) % 3);
            return;
        }

        // Details toggle button
        int det_btn_x = win->width - 86;
        if (local_x >= det_btn_x && local_x <= det_btn_x + 76) {
            g_fm_state.inspector_open = !g_fm_state.inspector_open;
            return;
        }
    }

    // 4. Sidebar (x <= 168, y in [102, win->height - 24])
    int body_y = 102;
    int side_w = 168;
    if (local_x <= side_w && local_y >= body_y && local_y <= win->height - 24) {
        g_fm_state.search_active = false;

        // Favorites items (y in [body_y + 26, body_y + 156])
        if (local_y >= body_y + 26 && local_y <= body_y + 156) {
            int q_idx = (local_y - (body_y + 26)) / 26;
            if (q_idx == 0) fm_navigate_to(LOC_QUICK_HOME);
            else if (q_idx == 1) fm_navigate_to(LOC_QUICK_DESKTOP);
            else if (q_idx == 2) fm_navigate_to(LOC_QUICK_DOWNLOADS);
            else if (q_idx == 3) fm_navigate_to(LOC_QUICK_DOCUMENTS);
            else if (q_idx == 4) fm_navigate_to(LOC_QUICK_PICTURES);
            return;
        }

        // This PC / Drives (y in [body_y + 184, body_y + 264])
        int pc_y = body_y + 166;
        if (local_y >= pc_y + 18 && local_y <= pc_y + 96) {
            int p_idx = (local_y - (pc_y + 18)) / 26;
            if (p_idx == 0) fm_navigate_to(LOC_THIS_PC);
            else if (p_idx == 1) fm_navigate_to(LOC_DRIVE_C);
            else if (p_idx == 2) fm_navigate_to(LOC_DRIVE_D);
            return;
        }
        return;
    }

    // 5. Right Inspector Pane Clicks
    int insp_w = g_fm_state.inspector_open ? 188 : 0;
    int insp_x = win->width - insp_w;
    if (g_fm_state.inspector_open && local_x >= insp_x) {
        // Check Open File action button
        int act_y = win->height - 24 - 40;
        if (local_y >= act_y && local_y <= act_y + 28) {
            if (g_fm_state.selected_idx >= 0 && g_fm_state.selected_idx < g_fm_state.item_count) {
                fm_activate_item(&g_fm_state.items[g_fm_state.selected_idx]);
            }
        }
        return;
    }

    // 6. Main Viewport Item Selection and Double-Clicks
    int view_x = side_w + 1;
    int view_w = win->width - side_w - insp_w - 1;
    if (local_x >= view_x && local_x < insp_x && local_y >= body_y && local_y <= win->height - 24) {
        g_fm_state.search_active = false;
        int clicked_item = -1;

        if (g_fm_state.current_loc == LOC_THIS_PC || g_fm_state.current_loc == LOC_QUICK_HOME) {
            int card1_y = body_y + 40;
            int dcard_w = view_w - 32;
            if (dcard_w > 340) dcard_w = 340;
            int dcard_h = 76;
            int card2_y = card1_y + dcard_h + 14;

            if (local_x >= view_x + 16 && local_x <= view_x + 16 + dcard_w) {
                if (local_y >= card1_y && local_y <= card1_y + dcard_h) {
                    clicked_item = 0;
                } else if (local_y >= card2_y && local_y <= card2_y + dcard_h) {
                    clicked_item = 1;
                }
            }
        } else if (g_fm_state.view_mode == VIEW_MODE_GRID) {
            int card_w = 116;
            int card_h = 92;
            int pad_x = 12;
            int pad_y = 12;
            int cols = (view_w - 20) / (card_w + pad_x);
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
                int cy = body_y + 12 + r * (card_h + pad_y);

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
            int tile_h = 60;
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
                int cy = body_y + 10 + r * (tile_h + pad_y);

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
                int row_y = body_y + 38 + (displayed * 24);
                if (local_y >= row_y - 2 && local_y <= row_y + 22) {
                    clicked_item = i;
                    break;
                }
                displayed++;
            }
        }

        if (clicked_item >= 0) {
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
        return;
    }

    // 7. Status bar view switcher pills (y in [win->height - 24, win->height])
    if (local_y >= win->height - 24) {
        int qv_x = win->width - 70;
        if (local_x >= qv_x && local_x <= qv_x + 20) g_fm_state.view_mode = VIEW_MODE_GRID;
        else if (local_x >= qv_x + 22 && local_x <= qv_x + 42) g_fm_state.view_mode = VIEW_MODE_TILES;
        else if (local_x >= qv_x + 44 && local_x <= qv_x + 64) g_fm_state.view_mode = VIEW_MODE_LIST;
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
    } else if (c == 'i' || c == 'I') {
        g_fm_state.inspector_open = !g_fm_state.inspector_open;
    } else if (c == '\b') {
        fm_navigate_up();
    } else if (c == 'r' || c == 'R') {
        fm_load_location(g_fm_state.current_loc);
    }
}

window_t* app_filemgr_open(void) {
    // Modern spacious window geometry (780 x 500)
    window_t* win = wm_create_window(780, 500, "File Explorer");
    if (win) {
        win->x = 70;
        win->y = 40;
        app_filemgr_init(win);
    }
    return win;
}
