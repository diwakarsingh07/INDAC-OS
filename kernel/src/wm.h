#ifndef WM_H
#define WM_H

#include <stdint.h>

typedef struct window {
    int id;
    int x, y, width, height;
    char title[64];
    uint32_t* framebuffer; // Off-screen buffer for window contents
    int is_dragging;
    int is_closed;
    int is_active;
    int is_minimized;
    int is_maximized;
    int saved_x, saved_y, saved_w, saved_h;
    
    // Smooth Spring Animation State (Fixed-point 0..256 scale)
    int anim_scale;   // 256 = 100% full size, 0 = fully collapsed
    int target_scale; // Target scale to smoothly animate toward
    int anim_y_offset;// Vertical slide offset for opening/closing
    
    // Callbacks
    void (*draw)(struct window* win);
    void (*click)(struct window* win, int local_x, int local_y);
    void (*keyboard)(struct window* win, char c);
    
    struct window* next;
} window_t;

// Initialize the Window Manager (Desktop Environment)
void wm_init(void);

// Create a new window
window_t* wm_create_window(int width, int height, const char* title);

// Destroy and free a window and its framebuffer
void wm_destroy_window(window_t* win);

// Handle global keyboard events routed to active window
void wm_handle_keyboard(char c);

// Toggle the Windows 11-style App Drawer / Start Menu
void wm_toggle_app_drawer(void);
int wm_is_app_drawer_open(void);

// Compositor: Redraw the entire desktop (wallpaper, windows, taskbar)
void wm_compose(void);

#endif
