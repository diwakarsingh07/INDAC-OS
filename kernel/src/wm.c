#include "wm.h"
#include "gui.h"
#include "fat32.h"
#include "bmp.h"
#include "apps.h"
#include "app_filemgr.h"
#include "app_viewer.h"
#include "app_doom.h"
#include "rtc.h"
#include "string.h"
#include "io.h"
#include "font16.h"
#include "icons.h"
#include "gpu.h"
#include <stdbool.h>

extern void itoa(int value, char* str, int base);
extern void itoa_pad(int value, char* str, int base, int padding);

// Generated Icons (legacy dock icons, kept for backward compat)
#include "icon_hub.h"
#include "icon_settings.h"
#include "icon_terminal.h"
#include "icon_calc.h"

static void* desktop_wallpaper = NULL;
static window_t* window_head = NULL;

// Window dragging state
static window_t* dragging_window = NULL;
static int drag_offset_x = 0;
static int drag_offset_y = 0;

// Windows 11 App Drawer / Start Menu State
static int app_drawer_open = 0;

// Title bar height constant for the new design
#define TITLEBAR_H 36
#define WIN_CORNER_R 12

void wm_toggle_app_drawer(void) {
    app_drawer_open = !app_drawer_open;
}

int wm_is_app_drawer_open(void) {
    return app_drawer_open;
}

void wm_init(void) {
    extern void* get_limine_module(const char* name, uint32_t* size_out);
    uint32_t size = 0;
    desktop_wallpaper = get_limine_module("wall.bmp", &size);
    int w = gui_get_width();
    int h = gui_get_height();
    if (desktop_wallpaper) {
        bmp_draw_scaled(desktop_wallpaper, 0, 0, w, h);
    } else {
        gui_draw_gradient_rect(0, 0, w, h, 0x000F2027, 0x00203A43, 255);
    }
    gui_save_background();
}

window_t* wm_create_window(int width, int height, const char* title) {
    extern void* kmalloc(size_t size);
    window_t* win = (window_t*)kmalloc(sizeof(window_t));
    if (!win) return NULL;
    
    win->x = 100;
    win->y = 100;
    win->width = width;
    win->height = height;
    
    // Copy title
    for (int i = 0; i < 63 && title[i]; i++) {
        win->title[i] = title[i];
        win->title[i+1] = 0;
    }
    
    win->is_dragging = 0;
    win->is_closed = 0;
    win->is_active = 1; // Newly spawned windows are active by default
    win->is_minimized = 0;
    win->is_maximized = 0;
    win->saved_x = 100;
    win->saved_y = 100;
    win->saved_w = width;
    win->saved_h = height;
    
    // Windows pop in with a smooth spring expansion animation!
    win->anim_scale = 180;      // Start at ~70% size
    win->target_scale = 256;    // Expand to 100% full size
    win->anim_y_offset = 20;    // Slide up slightly
    
    win->draw = NULL;
    win->click = NULL;
    win->keyboard = NULL;
    
    // Allocate framebuffer for this window
    win->framebuffer = (uint32_t*)kmalloc(width * height * 4);
    if (win->framebuffer) {
        for (int i = 0; i < width * height; i++) {
            win->framebuffer[i] = 0x000E0E14; // Premium dark slate background
        }
    }
    
    // Deactivate all other windows
    window_t* curr = window_head;
    while (curr) {
        curr->is_active = 0;
        curr = curr->next;
    }
    
    // Prepend to linked list (so it draws on top)
    win->next = window_head;
    window_head = win;
    
    return win;
}

void wm_destroy_window(window_t* win) {
    if (!win) return;
    extern void kfree(void* ptr);
    
    // Remove from linked list
    if (window_head == win) {
        window_head = win->next;
    } else {
        window_t* curr = window_head;
        while (curr && curr->next != win) {
            curr = curr->next;
        }
        if (curr) {
            curr->next = win->next;
        }
    }
    
    // Free framebuffer and control structure
    if (win->framebuffer) {
        kfree(win->framebuffer);
        win->framebuffer = NULL;
    }
    kfree(win);
}

void wm_handle_keyboard(char c) {
    // Send keystroke to the active window
    window_t* curr = window_head;
    while (curr) {
        if (!curr->is_closed && curr->is_active) {
            if (curr->keyboard) {
                curr->keyboard(curr, c);
            }
            return;
        }
        curr = curr->next;
    }
}

static void wm_open_or_focus(const char* title, int type, int w, int h) {
    int center_x = w / 2;
    window_t* existing = window_head;
    while (existing) {
        if (!existing->is_closed && (strcmp(existing->title, title) == 0 ||
            (type == 2 && strcmp(existing->title, "Terminal") == 0) ||
            (type == 2 && strcmp(existing->title, "Quantum Terminal") == 0) ||
            (type == 4 && strcmp(existing->title, "File Explorer") == 0) ||
            (type == 5 && strncmp(existing->title, "Photos", 6) == 0) ||
            (type == 6 && strncmp(existing->title, "DOOM", 4) == 0))) {
            window_t* temp = window_head;
            while (temp) { temp->is_active = 0; temp = temp->next; }
            existing->is_active = 1;
            existing->target_scale = 256;
            existing->is_minimized = 0;
            return;
        }
        existing = existing->next;
    }
    if (type == 0) {
        window_t* new_win = wm_create_window(480, 350, "Indac Hub");
        if (new_win) { new_win->x = center_x - 240; new_win->y = (h / 2) - 175; app_hub_init(new_win); }
    } else if (type == 1) {
        window_t* new_win = wm_create_window(500, 320, "System Settings");
        if (new_win) { new_win->x = center_x - 250; new_win->y = (h / 2) - 160; app_settings_init(new_win); }
    } else if (type == 2) {
        window_t* new_win = wm_create_window(520, 320, "Quantum Terminal");
        if (new_win) { new_win->x = 80; new_win->y = 60; app_term_init(new_win); }
    } else if (type == 3) {
        window_t* new_win = wm_create_window(340, 400, "Calculator");
        if (new_win) { new_win->x = 560; new_win->y = 60; app_calc_init(new_win); }
    } else if (type == 4) {
        window_t* new_win = app_filemgr_open();
        if (new_win) { new_win->x = center_x - 390; new_win->y = 50; }
    } else if (type == 5) {
        window_t* new_win = app_viewer_open_image("wall.bmp");
        if (new_win) { new_win->x = center_x - 290; new_win->y = 70; }
    } else if (type == 6) {
        window_t* new_win = app_doom_open();
        if (new_win) { new_win->x = center_x - 320; new_win->y = 50; }
    }
}

void wm_handle_click(int mouse_x, int mouse_y) {
    int w = gui_get_width();
    int h = gui_get_height();
    
    int taskbar_h = 64;
    int taskbar_margin = 12;
    int taskbar_y = h - taskbar_h - taskbar_margin;
    int drawer_w = 360;
    int drawer_h = 440;
    int drawer_x = (w / 2) - (drawer_w / 2);
    int drawer_y = taskbar_y - drawer_h - 12;

    // 1. Top Status Bar: Click on [IndacOS] toggles App Drawer!
    if (mouse_y <= 32 && mouse_x >= 8 && mouse_x <= 110) {
        wm_toggle_app_drawer();
        return;
    }

    // 2. Check App Drawer Clicks (if currently open)
    if (app_drawer_open) {
        if (mouse_x >= drawer_x && mouse_x <= drawer_x + drawer_w &&
            mouse_y >= drawer_y && mouse_y <= drawer_y + drawer_h) {
            
            // Row 1 Pinned Tiles: Terminal (left) & Calculator (right)
            int r1_y = drawer_y + 80;
            if (mouse_y >= r1_y && mouse_y <= r1_y + 54) {
                if (mouse_x >= drawer_x + 16 && mouse_x <= drawer_x + 168) {
                    wm_open_or_focus("Quantum Terminal", 2, w, h);
                    app_drawer_open = 0;
                    return;
                } else if (mouse_x >= drawer_x + 192 && mouse_x <= drawer_x + 344) {
                    wm_open_or_focus("Calculator", 3, w, h);
                    app_drawer_open = 0;
                    return;
                }
            }

            // Row 2 Pinned Tiles: Settings (left) & Hub (right)
            int r2_y = drawer_y + 140;
            if (mouse_y >= r2_y && mouse_y <= r2_y + 54) {
                if (mouse_x >= drawer_x + 16 && mouse_x <= drawer_x + 168) {
                    wm_open_or_focus("System Settings", 1, w, h);
                    app_drawer_open = 0;
                    return;
                } else if (mouse_x >= drawer_x + 192 && mouse_x <= drawer_x + 344) {
                    wm_open_or_focus("Indac Hub", 0, w, h);
                    app_drawer_open = 0;
                    return;
                }
            }

            // Row 3 Pinned Tiles: File Manager (left) & DOOM Retro (right)
            int r3_y = drawer_y + 200;
            if (mouse_y >= r3_y && mouse_y <= r3_y + 54) {
                if (mouse_x >= drawer_x + 16 && mouse_x <= drawer_x + 168) {
                    wm_open_or_focus("File Explorer", 4, w, h);
                    app_drawer_open = 0;
                    return;
                } else if (mouse_x >= drawer_x + 192 && mouse_x <= drawer_x + 344) {
                    wm_open_or_focus("DOOM - Classic E1M1 [IndacOS]", 6, w, h);
                    app_drawer_open = 0;
                    return;
                }
            }

            // Footer Actions: Lock [Lock] & Power [Off]
            if (mouse_y >= drawer_y + 390 && mouse_y <= drawer_y + 425) {
                if (mouse_x >= drawer_x + 230 && mouse_x <= drawer_x + 286) {
                    // Lock Screen action
                    app_drawer_open = 0;
                    extern void lockscreen_init(void);
                    lockscreen_init();
                    return;
                } else if (mouse_x >= drawer_x + 294 && mouse_x <= drawer_x + 350) {
                    // Power / Cold Reboot action
                    extern void outb(uint16_t port, uint8_t val);
                    outb(0x64, 0xFE);
                    return;
                }
            }
            return; // Handled inside drawer
        } else if (mouse_y < taskbar_y) {
            // Clicked outside drawer: dismiss it!
            app_drawer_open = 0;
        }
    }
    
    // 3. Check Floating Dock Clicks (bottom - 8 buttons: Start + 7 Apps)
    if (mouse_y >= taskbar_y && mouse_y <= taskbar_y + taskbar_h) {
        int center_x = w / 2;
        int icon_spacing = 56;
        int start_x = center_x - ((icon_spacing * 7) / 2);
        
        // Button 0: Start Menu / App Drawer Button!
        if (mouse_x >= start_x - 24 && mouse_x <= start_x + 24) {
            wm_toggle_app_drawer();
            return;
        }

        // Buttons 1..7: Hub, Settings, Terminal, Calculator, Files, Photos, DOOM
        for (int i = 1; i <= 7; i++) {
            int ix = start_x + (i * icon_spacing) - 24;
            int iy = taskbar_y + 8;
            
            if (mouse_x >= ix && mouse_x <= ix + 48 && mouse_y >= iy && mouse_y <= iy + 48) {
                if (i == 1) wm_open_or_focus("Indac Hub", 0, w, h);
                else if (i == 2) wm_open_or_focus("System Settings", 1, w, h);
                else if (i == 3) wm_open_or_focus("Quantum Terminal", 2, w, h);
                else if (i == 4) wm_open_or_focus("Calculator", 3, w, h);
                else if (i == 5) wm_open_or_focus("File Explorer", 4, w, h);
                else if (i == 6) wm_open_or_focus("Photos", 5, w, h);
                else if (i == 7) wm_open_or_focus("DOOM - Classic E1M1 [IndacOS]", 6, w, h);
                return;
            }
        }
    }
    
    // 4. Check Window Clicks (front to back)
    window_t* curr = window_head;
    window_t* prev = NULL;
    
    while (curr) {
        if (curr->is_closed) { prev = curr; curr = curr->next; continue; }
        
        // Did we click inside this window frame (including titlebar)?
        if (mouse_x >= curr->x && mouse_x <= curr->x + curr->width &&
            mouse_y >= curr->y - TITLEBAR_H && mouse_y <= curr->y + curr->height) {
            
            // Activate clicked window
            window_t* temp = window_head;
            while (temp) { temp->is_active = 0; temp = temp->next; }
            curr->is_active = 1;
            
            // Bring to front
            if (prev != NULL) {
                prev->next = curr->next;
                curr->next = window_head;
                window_head = curr;
            }
            
            // Check Titlebar (Traffic lights vs Dragging)
            if (mouse_y <= curr->y) {
                // Traffic light buttons positioned at left of titlebar
                // Red (Close): circle centered at (curr->x + 20, curr->y - TITLEBAR_H/2)
                int btn_cy = curr->y - TITLEBAR_H / 2;
                int red_cx = curr->x + 20;
                int yel_cx = curr->x + 40;
                int grn_cx = curr->x + 60;
                
                // Check red close button (within 8px radius)
                int dx_r = mouse_x - red_cx;
                int dy_r = mouse_y - btn_cy;
                if (dx_r * dx_r + dy_r * dy_r <= 64) {
                    wm_destroy_window(curr);
                    return;
                }
                // Check yellow minimize button
                int dx_y = mouse_x - yel_cx;
                int dy_y = mouse_y - btn_cy;
                if (dx_y * dx_y + dy_y * dy_y <= 64) {
                    curr->target_scale = 0; // Collapses down towards dock
                    curr->is_active = 0;
                    return;
                }
                // Check green maximize button (Mac/Windows Maximize & Restore toggle)
                int dx_g = mouse_x - grn_cx;
                int dy_g = mouse_y - btn_cy;
                if (dx_g * dx_g + dy_g * dy_g <= 64) {
                    if (!curr->is_maximized) {
                        curr->saved_x = curr->x;
                        curr->saved_y = curr->y;
                        curr->saved_w = curr->width;
                        curr->saved_h = curr->height;
                        curr->x = 10;
                        curr->y = 36 + TITLEBAR_H;
                        curr->width = w - 20;
                        curr->height = h - 36 - TITLEBAR_H - 80;
                        curr->is_maximized = 1;
                    } else {
                        curr->x = curr->saved_x;
                        curr->y = curr->saved_y;
                        curr->width = curr->saved_w;
                        curr->height = curr->saved_h;
                        curr->is_maximized = 0;
                    }
                    curr->target_scale = 256;
                    curr->anim_scale = 230;
                    curr->is_active = 1;
                    return;
                }
                // Start dragging
                dragging_window = curr;
                drag_offset_x = mouse_x - curr->x;
                drag_offset_y = mouse_y - curr->y;
            } else {
                // Window content click
                if (curr->click) {
                    curr->click(curr, mouse_x - curr->x, mouse_y - curr->y);
                }
            }
            return;
        }
        
        prev = curr;
        curr = curr->next;
    }
}

void wm_handle_drag(int mouse_x, int mouse_y, int left_pressed) {
    if (!left_pressed) {
        if (dragging_window) {
            int w = gui_get_width();
            int h = gui_get_height();
            // Windows 11 Snap to Top: Maximize
            if (mouse_y <= 38) {
                if (!dragging_window->is_maximized) {
                    dragging_window->saved_x = dragging_window->x;
                    dragging_window->saved_y = dragging_window->y;
                    dragging_window->saved_w = dragging_window->width;
                    dragging_window->saved_h = dragging_window->height;
                }
                dragging_window->x = 10;
                dragging_window->y = 36 + TITLEBAR_H;
                dragging_window->width = w - 20;
                dragging_window->height = h - 36 - TITLEBAR_H - 80;
                dragging_window->is_maximized = 1;
                dragging_window->anim_scale = 230;
                dragging_window->target_scale = 256;
            }
            // Windows 11 Snap to Left: Left Half
            else if (mouse_x <= 6) {
                dragging_window->x = 8;
                dragging_window->y = 36 + TITLEBAR_H;
                dragging_window->width = (w / 2) - 12;
                dragging_window->height = h - 36 - TITLEBAR_H - 80;
                dragging_window->anim_scale = 230;
                dragging_window->target_scale = 256;
            }
            // Windows 11 Snap to Right: Right Half
            else if (mouse_x >= w - 6) {
                dragging_window->x = (w / 2) + 4;
                dragging_window->y = 36 + TITLEBAR_H;
                dragging_window->width = (w / 2) - 12;
                dragging_window->height = h - 36 - TITLEBAR_H - 80;
                dragging_window->anim_scale = 230;
                dragging_window->target_scale = 256;
            }
        }
        dragging_window = NULL;
        return;
    }
    
    if (dragging_window) {
        dragging_window->x = mouse_x - drag_offset_x;
        dragging_window->y = mouse_y - drag_offset_y;
    }
}

// ============================================================================
// MODERN COMPOSITOR — macOS / Windows 11 Hybrid Desktop
// ============================================================================

void wm_compose(void) {
    int w = gui_get_width();
    int h = gui_get_height();

    // 1. Instantly restore wallpaper from cache (0% CPU load)
    gui_restore_background();

    // 2. Draw Windows (Back to Front)
    window_t* windows[10];
    int win_count = 0;
    window_t* curr = window_head;
    while (curr && win_count < 10) {
        windows[win_count++] = curr;
        curr = curr->next;
    }
    
    for (int i = win_count - 1; i >= 0; i--) {
        curr = windows[i];
        if (!curr->is_closed) {
            
            // Spring Physics Easing (Pure Integer Math, Zero Floats!)
            // Interpolate anim_scale towards target_scale smoothly
            if (curr->anim_scale < curr->target_scale) {
                curr->anim_scale += (curr->target_scale - curr->anim_scale + 3) / 4;
            } else if (curr->anim_scale > curr->target_scale) {
                curr->anim_scale -= (curr->anim_scale - curr->target_scale + 3) / 4;
            }
            if (curr->anim_y_offset > 0) {
                curr->anim_y_offset = (curr->anim_y_offset * 3) / 4;
            }

            // Skip rendering if minimized/collapsed
            if (curr->anim_scale < 30 || curr->is_minimized) {
                continue;
            }

            // Compute animated coordinates and dimensions
            int cur_w = (curr->width * curr->anim_scale) / 256;
            int cur_h = (curr->height * curr->anim_scale) / 256;
            int cur_x = curr->x + ((curr->width - cur_w) / 2);
            int cur_y = curr->y + ((curr->height - cur_h) / 2) + curr->anim_y_offset;

            // ── Multi-Layer Soft Drop Shadow underneath active/focused window ──
            if (curr->is_active) {
                gui_draw_rounded_rect(cur_x - 8, cur_y - TITLEBAR_H - 4,
                                     cur_w + 16, cur_h + TITLEBAR_H + 16,
                                     WIN_CORNER_R + 6, 0x00000000, 30);
                gui_draw_rounded_rect(cur_x - 4, cur_y - TITLEBAR_H - 2,
                                     cur_w + 8, cur_h + TITLEBAR_H + 10,
                                     WIN_CORNER_R + 4, 0x00000000, 50);
            }

            // ── Acrylic Glass Title Bar (Direct fast alpha blend, zero-lag!) ──
            if (curr->is_active) {
                gui_draw_gradient_rounded_rect(cur_x, cur_y - TITLEBAR_H, cur_w, TITLEBAR_H,
                                              WIN_CORNER_R, 0x00242D3E, 0x00171D28, 245);
                // 1px inner top highlight reflection
                gui_draw_line(cur_x + WIN_CORNER_R, cur_y - TITLEBAR_H,
                              cur_x + cur_w - WIN_CORNER_R, cur_y - TITLEBAR_H, 0x00475569);
            } else {
                gui_draw_gradient_rounded_rect(cur_x, cur_y - TITLEBAR_H, cur_w, TITLEBAR_H,
                                              WIN_CORNER_R, 0x00171B26, 0x0010131C, 230);
            }
            
            // Connect titlebar flush to window body (fill the rounded gap)
            gui_draw_rect(cur_x, cur_y - WIN_CORNER_R, cur_w, WIN_CORNER_R,
                          curr->is_active ? 0x00171D28 : 0x0010131C);

            // ── macOS Traffic Light Buttons (14px diameter modern circles) ──
            int btn_cy = cur_y - TITLEBAR_H / 2;
            int red_cx = cur_x + 22;
            int yel_cx = cur_x + 44;
            int grn_cx = cur_x + 66;

            // Red (Close: vibrant coral with glossy highlight)
            gui_draw_aa_rounded_rect(red_cx - 7, btn_cy - 7, 14, 14, 7,
                                     curr->is_active ? 0x00FF5F56 : 0x005A3333, 255);
            gui_draw_aa_rounded_rect(red_cx - 4, btn_cy - 5, 8, 4, 2, 0x00FFA5A0, 180);

            // Yellow (Minimize: warm amber)
            gui_draw_aa_rounded_rect(yel_cx - 7, btn_cy - 7, 14, 14, 7,
                                     curr->is_active ? 0x00FFBD2E : 0x005A4E28, 255);
            gui_draw_aa_rounded_rect(yel_cx - 4, btn_cy - 5, 8, 4, 2, 0x00FFE28A, 180);

            // Green (Maximize: emerald green)
            gui_draw_aa_rounded_rect(grn_cx - 7, btn_cy - 7, 14, 14, 7,
                                     curr->is_active ? 0x0027C93F : 0x00285030, 255);
            gui_draw_aa_rounded_rect(grn_cx - 4, btn_cy - 5, 8, 4, 2, 0x0088F098, 180);

            // ── Centered Title Text (rendered with gui_draw_text16) ──
            int title_tw = gui_text16_width(curr->title);
            int title_x = cur_x + (cur_w / 2) - (title_tw / 2);
            int title_y = cur_y - TITLEBAR_H / 2 - 8;
            gui_draw_text16(curr->title, title_x + 1, title_y + 1, 0x00000000);
            gui_draw_text16(curr->title, title_x, title_y,
                            curr->is_active ? 0x00FFFFFF : 0x008892A0);

            // ── Window Content Area ──
            gui_draw_rect(cur_x, cur_y, cur_w, cur_h, 0x000D0F16);
            
            // ── Subtle 1px Outer Window Border ──
            uint32_t bdr_col = curr->is_active ? 0x00334155 : 0x001E293B;
            gui_draw_aa_rounded_rect(cur_x - 1, cur_y - TITLEBAR_H - 1,
                                     cur_w + 2, cur_h + TITLEBAR_H + 2,
                                     WIN_CORNER_R, bdr_col, 0x80);
            
            // Call App Draw
            if (curr->draw) {
                // Temporarily adjust window coordinates to animated cur_x, cur_y for child draw
                int orig_x = curr->x;
                int orig_y = curr->y;
                curr->x = cur_x;
                curr->y = cur_y;
                curr->draw(curr);
                curr->x = orig_x;
                curr->y = orig_y;
            } else if (curr->framebuffer) {
                extern void gui_draw_icon(const uint32_t* src, int x, int y, int w, int h);
                gui_draw_icon(curr->framebuffer, cur_x, cur_y, cur_w, cur_h);
            }
        }
    }

    // ============================================================
    // 3. macOS-style Frosted Glass Top Menu Bar
    // ============================================================
    gui_draw_rect(0, 0, w, 30, 0x0011141E);
    gui_draw_line(0, 29, w, 29, 0x00263045); // 1px bottom separator
    
    // Left: IndacOS logo text in white bold
    gui_draw_text16("IndacOS", 14, 7, 0x00FFFFFF);
    
    // Active Window Name & Standard Menus (macOS style)
    window_t* active_win = NULL;
    window_t* cw = window_head;
    while (cw) {
        if (!cw->is_closed && cw->is_active) { active_win = cw; break; }
        cw = cw->next;
    }
    
    int menu_x = 96;
    if (active_win && active_win->title[0]) {
        gui_draw_text16(active_win->title, menu_x, 7, 0x0000E5FF);
        menu_x += gui_text16_width(active_win->title) + 16;
        gui_draw_text16("File", menu_x, 7, 0x008E9EAF);
        menu_x += 44;
        gui_draw_text16("Edit", menu_x, 7, 0x008E9EAF);
        menu_x += 44;
        gui_draw_text16("View", menu_x, 7, 0x008E9EAF);
        menu_x += 48;
        gui_draw_text16("Help", menu_x, 7, 0x008E9EAF);
    } else {
        gui_draw_text16("Desktop", menu_x, 7, 0x0000E5FF);
        menu_x += 70;
        gui_draw_text16("File", menu_x, 7, 0x008E9EAF);
        menu_x += 44;
        gui_draw_text16("Edit", menu_x, 7, 0x008E9EAF);
        menu_x += 44;
        gui_draw_text16("View", menu_x, 7, 0x008E9EAF);
    }
    
    // Right: Status Tray (Clock, Battery, WiFi)
    static datetime_t dt;
    static int top_clock_ticks = 0;
    if (top_clock_ticks++ % 30 == 0) {
        rtc_read_datetime(&dt);
    }
    char clock_str[10];
    char h_str[3], m_str[3];
    itoa_pad(dt.hour, h_str, 10, 2);
    itoa_pad(dt.minute, m_str, 10, 2);
    clock_str[0] = h_str[0]; clock_str[1] = h_str[1];
    clock_str[2] = ':';
    clock_str[3] = m_str[0]; clock_str[4] = m_str[1];
    clock_str[5] = '\0';
    
    int clock_tw = gui_text16_width(clock_str);
    gui_draw_text16(clock_str, w - clock_tw - 16, 7, 0x00FFFFFF);

    // Battery Capsule Indicator
    int bat_x = w - clock_tw - 84;
    gui_draw_gradient_rounded_rect(bat_x, 6, 56, 18, 4, 0x001B2433, 0x00121824, 200);
    gui_draw_text16("100%", bat_x + 8, 7, 0x0000E676);
    
    // WiFi Pill
    int wifi_x = bat_x - 64;
    gui_draw_gradient_rounded_rect(wifi_x, 6, 54, 18, 4, 0x001B2433, 0x00121824, 200);
    gui_draw_text16("WiFi", wifi_x + 10, 7, 0x0000E5FF);

    // ============================================================
    // 4. Modern macOS-Style Floating Frosted Glass Dock
    // ============================================================
    int taskbar_h = 64;
    int taskbar_margin = 12;
    int taskbar_w = 500;
    int taskbar_x = (w / 2) - (taskbar_w / 2);
    int taskbar_y = h - taskbar_h - taskbar_margin;

    // Soft outer shadow underneath dock
    gui_draw_rounded_rect(taskbar_x - 3, taskbar_y - 2, taskbar_w + 6, taskbar_h + 8,
                         22, 0x00000000, 70);

    // Modern glass acrylic dock background (Direct gradient, fast 60FPS)
    gui_draw_gradient_rounded_rect(taskbar_x, taskbar_y, taskbar_w, taskbar_h,
                                  20, 0x001B2030, 0x000D0F18, 235);

    // 1px top highlight line for glass edge
    gui_draw_line(taskbar_x + 20, taskbar_y, taskbar_x + taskbar_w - 20, taskbar_y, 0x00778899);

    // Draw Dock Icons (8 items: Start, Hub, Settings, Terminal, Calculator, Files, Photos, DOOM)
    int center_x = w / 2;
    int icon_spacing = 56;
    int start_x = center_x - ((icon_spacing * 7) / 2);
    int icon_y = taskbar_y + 12;

    // Button 0: Start Button (Windows logo grid)
    if (app_drawer_open) {
        gui_draw_aa_rounded_rect(start_x - 22, taskbar_y + 8, 44, 48, 12, 0x0000E5FF, 90);
    } else {
        gui_draw_aa_rounded_rect(start_x - 22, taskbar_y + 8, 44, 48, 12, 0x00FFFFFF, 30);
    }
    // 2x2 grid squares for Windows logo
    gui_draw_aa_rounded_rect(start_x - 9, taskbar_y + 20, 8, 8, 2, 0x0000E5FF, 255);
    gui_draw_aa_rounded_rect(start_x + 1, taskbar_y + 20, 8, 8, 2, 0x0029B6F6, 255);
    gui_draw_aa_rounded_rect(start_x - 9, taskbar_y + 30, 8, 8, 2, 0x000288D1, 255);
    gui_draw_aa_rounded_rect(start_x + 1, taskbar_y + 30, 8, 8, 2, 0x0001579B, 255);

    // Buttons 1..4: Hub, Settings, Terminal, Calculator — scaled from 24x24 to 40x40
    gui_draw_icon_scaled(icon_app_generic, ICON_SIZE, ICON_SIZE,
                         start_x + icon_spacing - 20, icon_y, 40, 40);
    gui_draw_icon_scaled(icon_settings, ICON_SIZE, ICON_SIZE,
                         start_x + (icon_spacing * 2) - 20, icon_y, 40, 40);
    gui_draw_icon_scaled(icon_terminal, ICON_SIZE, ICON_SIZE,
                         start_x + (icon_spacing * 3) - 20, icon_y, 40, 40);
    gui_draw_icon_scaled(icon_calculator, ICON_SIZE, ICON_SIZE,
                         start_x + (icon_spacing * 4) - 20, icon_y, 40, 40);

    // Button 5: File Manager (Folder icon)
    gui_draw_icon_scaled(icon_folder, ICON_SIZE, ICON_SIZE,
                         start_x + (icon_spacing * 5) - 20, icon_y, 40, 40);

    // Button 6: Photos (Image icon)
    gui_draw_icon_scaled(icon_image, ICON_SIZE, ICON_SIZE,
                         start_x + (icon_spacing * 6) - 20, icon_y, 40, 40);

    // Button 7: DOOM (DOOM icon)
    gui_draw_icon_scaled(icon_doom, ICON_SIZE, ICON_SIZE,
                         start_x + (icon_spacing * 7) - 20, icon_y, 40, 40);

    // Running App Glowing Indicators (luminous 4px dot underneath active apps)
    int term_open = 0, calc_open = 0, settings_open = 0, hub_open = 0;
    int files_open = 0, photos_open = 0, doom_open = 0;
    curr = window_head;
    while (curr) {
        if (!curr->is_closed) {
            if (strcmp(curr->title, "Terminal") == 0 || strcmp(curr->title, "Quantum Terminal") == 0) term_open = 1;
            if (strcmp(curr->title, "Calculator") == 0) calc_open = 1;
            if (strcmp(curr->title, "System Settings") == 0) settings_open = 1;
            if (strcmp(curr->title, "Indac Hub") == 0) hub_open = 1;
            if (strcmp(curr->title, "File Explorer") == 0) files_open = 1;
            if (curr->title[0] == 'P' && curr->title[1] == 'h' && curr->title[2] == 'o') photos_open = 1;
            if (curr->title[0] == 'D' && curr->title[1] == 'O' && curr->title[2] == 'O') doom_open = 1;
        }
        curr = curr->next;
    }

    // 4px luminous dots
    if (hub_open)      gui_draw_aa_rounded_rect(start_x + icon_spacing - 2, taskbar_y + taskbar_h - 8, 4, 4, 2, 0x0000E5FF, 255);
    if (settings_open) gui_draw_aa_rounded_rect(start_x + (icon_spacing * 2) - 2, taskbar_y + taskbar_h - 8, 4, 4, 2, 0x0000E5FF, 255);
    if (term_open)     gui_draw_aa_rounded_rect(start_x + (icon_spacing * 3) - 2, taskbar_y + taskbar_h - 8, 4, 4, 2, 0x0000E5FF, 255);
    if (calc_open)     gui_draw_aa_rounded_rect(start_x + (icon_spacing * 4) - 2, taskbar_y + taskbar_h - 8, 4, 4, 2, 0x0000E5FF, 255);
    if (files_open)    gui_draw_aa_rounded_rect(start_x + (icon_spacing * 5) - 2, taskbar_y + taskbar_h - 8, 4, 4, 2, 0x0000E5FF, 255);
    if (photos_open)   gui_draw_aa_rounded_rect(start_x + (icon_spacing * 6) - 2, taskbar_y + taskbar_h - 8, 4, 4, 2, 0x0000E5FF, 255);
    if (doom_open)     gui_draw_aa_rounded_rect(start_x + (icon_spacing * 7) - 2, taskbar_y + taskbar_h - 8, 4, 4, 2, 0x0000E5FF, 255);

    // ============================================================
    // 5. Windows 11 Frosted Glass App Drawer (Start Menu)
    // ============================================================
    if (app_drawer_open) {
        int drawer_w = 360;
        int drawer_h = 440;
        int drawer_x = (w / 2) - (drawer_w / 2);
        int drawer_y = taskbar_y - drawer_h - 12;

        // Soft shadow behind drawer
        gui_draw_rounded_rect(drawer_x - 4, drawer_y - 2, drawer_w + 8, drawer_h + 10,
                             20, 0x00000000, 80);

        // Frosted acrylic glass card body (fast gradient glass, zero lag)
        gui_draw_gradient_rounded_rect(drawer_x, drawer_y, drawer_w, drawer_h,
                                      18, 0x001B2032, 0x000F121C, 245);

        // 1px Glass Top Highlight
        gui_draw_line(drawer_x + 18, drawer_y, drawer_x + drawer_w - 18, drawer_y, 0x006688AA);

        // Search Bar Capsule
        gui_draw_aa_rounded_rect(drawer_x + 16, drawer_y + 14, drawer_w - 32, 36, 18,
                                 0x00000000, 110);
        gui_draw_text16("Search apps & tools...", drawer_x + 40, drawer_y + 22, 0x00778899);

        // Section Title: PINNED APPS
        gui_draw_text16("PINNED APPLICATIONS", drawer_x + 18, drawer_y + 60, 0x0000E5FF);

        // Pinned App Tiles (3 Rows x 2 Cols Grid) with real icons
        int tile_w = 152;
        int tile_h = 54;

        // Row 1: Terminal & Calculator
        int r1_y = drawer_y + 80;
        gui_draw_aa_rounded_rect(drawer_x + 16, r1_y, tile_w, tile_h, 10, 0x00262B3D, 200);
        gui_draw_icon_scaled(icon_terminal, ICON_SIZE, ICON_SIZE,
                             drawer_x + 24, r1_y + 8, 36, 36);
        gui_draw_text16("Terminal", drawer_x + 68, r1_y + 18, 0x00FFFFFF);

        gui_draw_aa_rounded_rect(drawer_x + 192, r1_y, tile_w, tile_h, 10, 0x00262B3D, 200);
        gui_draw_icon_scaled(icon_calculator, ICON_SIZE, ICON_SIZE,
                             drawer_x + 200, r1_y + 8, 36, 36);
        gui_draw_text16("Calculator", drawer_x + 244, r1_y + 18, 0x00FFFFFF);

        // Row 2: Settings & Hub
        int r2_y = drawer_y + 140;
        gui_draw_aa_rounded_rect(drawer_x + 16, r2_y, tile_w, tile_h, 10, 0x00262B3D, 200);
        gui_draw_icon_scaled(icon_settings, ICON_SIZE, ICON_SIZE,
                             drawer_x + 24, r2_y + 8, 36, 36);
        gui_draw_text16("Settings", drawer_x + 68, r2_y + 18, 0x00FFFFFF);

        gui_draw_aa_rounded_rect(drawer_x + 192, r2_y, tile_w, tile_h, 10, 0x00262B3D, 200);
        gui_draw_icon_scaled(icon_app_generic, ICON_SIZE, ICON_SIZE,
                             drawer_x + 200, r2_y + 8, 36, 36);
        gui_draw_text16("Indac Hub", drawer_x + 244, r2_y + 18, 0x00FFFFFF);

        // Row 3: File Manager & DOOM
        int r3_y = drawer_y + 200;
        gui_draw_aa_rounded_rect(drawer_x + 16, r3_y, tile_w, tile_h, 10, 0x00262B3D, 200);
        gui_draw_icon_scaled(icon_folder, ICON_SIZE, ICON_SIZE,
                             drawer_x + 24, r3_y + 8, 36, 36);
        gui_draw_text16("Files", drawer_x + 68, r3_y + 18, 0x00FFFFFF);

        gui_draw_aa_rounded_rect(drawer_x + 192, r3_y, tile_w, tile_h, 10, 0x00262B3D, 200);
        gui_draw_icon_scaled(icon_doom, ICON_SIZE, ICON_SIZE,
                             drawer_x + 200, r3_y + 8, 36, 36);
        gui_draw_text16("DOOM", drawer_x + 244, r3_y + 18, 0x00FF3300);

        // System Telemetry Section
        gui_draw_line(drawer_x + 16, drawer_y + 264, drawer_x + drawer_w - 16, drawer_y + 264, 0x002A3044);
        gui_draw_text16("SYSTEM TELEMETRY", drawer_x + 18, drawer_y + 272, 0x00888899);

        extern uint64_t pmm_get_free_memory(void);
        uint64_t free_mb  = pmm_get_free_memory() / (1024 * 1024);
        char stats_buf[48];
        char f_str[10];
        itoa((int)free_mb, f_str, 10);
        int s_idx = 0;
        stats_buf[s_idx++] = 'R'; stats_buf[s_idx++] = 'A'; stats_buf[s_idx++] = 'M'; stats_buf[s_idx++] = ':'; stats_buf[s_idx++] = ' ';
        int sj = 0; while (f_str[sj]) stats_buf[s_idx++] = f_str[sj++];
        stats_buf[s_idx++] = ' '; stats_buf[s_idx++] = 'M'; stats_buf[s_idx++] = 'B'; stats_buf[s_idx++] = ' ';
        stats_buf[s_idx++] = 'F'; stats_buf[s_idx++] = 'r'; stats_buf[s_idx++] = 'e'; stats_buf[s_idx++] = 'e';
        stats_buf[s_idx++] = ' '; stats_buf[s_idx++] = '|'; stats_buf[s_idx++] = ' ';
        stats_buf[s_idx++] = 'R'; stats_buf[s_idx++] = 'i'; stats_buf[s_idx++] = 'n'; stats_buf[s_idx++] = 'g'; stats_buf[s_idx++] = '-'; stats_buf[s_idx++] = '0';
        stats_buf[s_idx] = '\0';
        gui_draw_text16(stats_buf, drawer_x + 18, drawer_y + 292, 0x0000E676);

        extern const gpu_device_info_t* gpu_get_info(void);
        const gpu_device_info_t* g_info = gpu_get_info();
        if (g_info && g_info->name[0]) {
            char g_line[64];
            strcpy(g_line, "GPU: ");
            strcat(g_line, g_info->name);
            gui_draw_text16(g_line, drawer_x + 18, drawer_y + 312, 0x0000E5FF);
        } else {
            gui_draw_text16("GPU: Limine Linear Framebuffer (GOP)", drawer_x + 18, drawer_y + 312, 0x00FFA726);
        }

        gui_draw_text16("Storage: FAT32 (C:) & Media (D:)", drawer_x + 18, drawer_y + 332, 0x00FFA726);

        // Footer Section: User Profile & Actions
        gui_draw_line(drawer_x + 16, drawer_y + 370, drawer_x + drawer_w - 16, drawer_y + 370, 0x002A3044);
        
        // User avatar circle
        gui_draw_aa_rounded_rect(drawer_x + 22, drawer_y + 382, 28, 28, 14, 0x0000E5FF, 200);
        gui_draw_text16("Diwakar", drawer_x + 58, drawer_y + 382, 0x00FFFFFF);
        gui_draw_text16("Administrator", drawer_x + 58, drawer_y + 400, 0x00778899);

        // Lock Button
        gui_draw_aa_rounded_rect(drawer_x + 230, drawer_y + 386, 56, 32, 8, 0x00333A4E, 220);
        gui_draw_text16("Lock", drawer_x + 242, drawer_y + 394, 0x0000E5FF);

        // Power Button
        gui_draw_aa_rounded_rect(drawer_x + 294, drawer_y + 386, 56, 32, 8, 0x00551122, 220);
        gui_draw_text16("Off", drawer_x + 310, drawer_y + 394, 0x00FF5252);
    }

    // 6. Draw Mouse Cursor last (always on top, zero flicker)
    extern void mouse_draw_cursor(void);
    mouse_draw_cursor();

    // 7. Flush the frame to screen
    gui_swap_buffers();
}
