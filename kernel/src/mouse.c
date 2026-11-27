#include "mouse.h"
#include "gui.h"
#include "io.h"

int mouse_x = 0;
int mouse_y = 0;
int mouse_left_pressed = 0;
int mouse_left_clicked = 0;

static uint8_t mouse_cycle = 0;
static uint8_t mouse_byte[3];

static int cursor_w = 16;
static int cursor_h = 20;
static const char* cursor_bitmap[20] = {
    "*               ",
    "**              ",
    "*.*#            ",
    "*..*#           ",
    "*...+*#         ",
    "*....+*#        ",
    "*.....+*#       ",
    "*......+*#      ",
    "*.......+*#     ",
    "*........+*#    ",
    "*.........+*#   ",
    "*......*****##  ",
    "*...*..*  *##   ",
    "*..* *..*  *##  ",
    "*.*  *..*   ##  ",
    "**    *..*      ",
    "*     *..*      ",
    "       *..*     ",
    "       *..*     ",
    "        **      "
};

void mouse_draw_cursor(void) {
    if (!gui_get_width()) return;
    
    // Draw modern macOS/Windows 11 aerodynamic cursor with soft drop shadow
    for (int y = 0; y < cursor_h; y++) {
        for (int x = 0; x < cursor_w; x++) {
            char c = cursor_bitmap[y][x];
            if (c == '#') {
                gui_draw_pixel_alpha(mouse_x + x, mouse_y + y, 0x00000000, 75);
            } else if (c == '*') {
                gui_draw_pixel(mouse_x + x, mouse_y + y, 0x00111827); // Dark crisp outline
            } else if (c == '.') {
                gui_draw_pixel(mouse_x + x, mouse_y + y, 0x00FFFFFF); // Pure white fill
            } else if (c == '+') {
                gui_draw_pixel(mouse_x + x, mouse_y + y, 0x00E2E8F0); // Subtle inner highlight
            }
        }
    }
}

static inline void mouse_wait(uint8_t type) {
    uint32_t timeout = 100000;
    if (type == 0) {
        while (timeout--) {
            if ((inb(0x64) & 2) == 0) return;
            io_wait();
        }
    } else {
        while (timeout--) {
            if ((inb(0x64) & 1) == 1) return;
            io_wait();
        }
    }
}

static inline void mouse_write(uint8_t write) {
    mouse_wait(0);
    outb(0x64, 0xD4); // Tell controller we are sending to mouse
    mouse_wait(0);
    outb(0x60, write);
}

static inline uint8_t mouse_read(void) {
    mouse_wait(1);
    return inb(0x60);
}

void mouse_init(void) {
    int w = gui_get_width();
    int h = gui_get_height();
    mouse_x = (w > 0) ? w / 2 : 512;
    mouse_y = (h > 0) ? h / 2 : 384;
    mouse_cycle = 0;
    mouse_left_pressed = 0;
    mouse_left_clicked = 0;
}

void mouse_handle_packet(uint8_t packet) {
    // Byte 0 Validation & Synchronization Recovery
    if (mouse_cycle == 0) {
        // Bit 3 MUST be 1. Bits 6 & 7 (overflow) should be 0.
        // If not, we are out of sync -> discard this byte and keep searching for Byte 0.
        if ((packet & 0x08) == 0 || (packet & 0xC0) != 0) {
            return;
        }
    }
    
    mouse_byte[mouse_cycle++] = packet;
    
    // Once 3 bytes are collected, process the complete packet
    if (mouse_cycle == 3) {
        mouse_cycle = 0;
        
        // Re-verify Byte 0 sync bit
        if ((mouse_byte[0] & 0x08) == 0) {
            return;
        }
        
        // Proper signed 8-bit displacement
        int rel_x = (int8_t)mouse_byte[1];
        int rel_y = (int8_t)mouse_byte[2];
        
        // Apply deltas (PS/2 Y is positive-up, display Y is positive-down)
        mouse_x += rel_x;
        mouse_y -= rel_y;
        
        int max_w = gui_get_width() > 0 ? gui_get_width() : 1024;
        int max_h = gui_get_height() > 0 ? gui_get_height() : 768;
        
        // Clamp to screen bounds
        if (mouse_x < 0) mouse_x = 0;
        if (mouse_y < 0) mouse_y = 0;
        if (mouse_x >= max_w) mouse_x = max_w - 1;
        if (mouse_y >= max_h) mouse_y = max_h - 1;
        
        // Check button states (Bit 0 = Left button)
        int left_pressed = mouse_byte[0] & 0x01;
        static int prev_left_pressed = 0;
        if (left_pressed && !prev_left_pressed) {
            mouse_left_clicked = 1;
        }
        mouse_left_pressed = left_pressed;
        prev_left_pressed = left_pressed;
    }
}
