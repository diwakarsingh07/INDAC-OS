#include "isr.h"
#include "io.h"
#include "pic.h"
#include "terminal.h"
#include "keyboard.h"
#include "shell.h"
#include "apic.h"
#include "mouse.h"
#include "ps2.h"

// We declare these externally so we can access the framebuffer from the ISR
extern volatile uint32_t *global_fb_ptr;
extern int global_fb_width;
extern int global_fb_height;
extern int global_fb_pitch;
extern int color_toggle;

#pragma GCC target("general-regs-only")
__attribute__((interrupt)) void keyboard_isr(struct interrupt_frame *frame) {
    (void)frame;
    ps2_irq1_fired = 1; // Signal watchdog that interrupts are working
    
    // Drain the controller of all available data
    uint32_t drain_timeout = 1000;
    while ((inb(0x64) & 1) && drain_timeout > 0) {
        uint8_t status = inb(0x64);
        uint8_t data = inb(0x60);
        int is_mouse = (status & 0x20) != 0;
        ps2_dispatch_byte(data, is_mouse);
        drain_timeout--;
    }
    
    apic_send_eoi();
}

#pragma GCC target("general-regs-only")
__attribute__((interrupt)) void mouse_isr(struct interrupt_frame *frame) {
    (void)frame;
    ps2_irq12_fired = 1; // Signal watchdog that interrupts are working
    
    // Drain the controller of all available data
    uint32_t drain_timeout = 1000;
    while ((inb(0x64) & 1) && drain_timeout > 0) {
        uint8_t status = inb(0x64);
        uint8_t data = inb(0x60);
        int is_mouse = (status & 0x20) != 0;
        ps2_dispatch_byte(data, is_mouse);
        drain_timeout--;
    }
    
    apic_send_eoi();
}

__attribute__((interrupt)) void exception_isr(struct interrupt_frame *frame) {
    (void)frame;
    asm volatile("cli");
    // Change the background to red and print Guru Meditation!
    if (global_fb_ptr) {
        for (int i = 0; i < global_fb_width * global_fb_height; i++) {
            global_fb_ptr[i] = 0x00FF0000;
        }
    }
    terminal_print("\n\n*** SYSTEM CRASHED,AUTO-REPAIR COMING SOON! ***\n");
    terminal_print("The kernel has halted to prevent damage.\n");
    
    // We must swap the GUI buffers if double buffering is enabled, otherwise the text won't show!
    extern void gui_swap_buffers(void);
    gui_swap_buffers();
    
    while (1) { asm volatile("hlt"); }
}

int timer_ticks = 0;
int timer_color_toggle = 0;

volatile int vsync_tick = 0;

#pragma GCC target("general-regs-only")
__attribute__((interrupt)) void timer_isr(struct interrupt_frame *frame) {
    (void)frame;
    timer_ticks++;
    
    // Set VSync flag for the main loop compositor!
    vsync_tick = 1;
    
    // Acknowledge the timer interrupt to the Local APIC
    apic_send_eoi();
    
    // Pre-emptive Multitasking: Context switch on EVERY timer tick (62.5 Hz)
    // This allows the background wave thread to animate at 60 FPS!
    extern void schedule(void);
    schedule();
}
