#include "ps2.h"
#include "io.h"
#include "serial.h"
#include "keyboard.h"
#include "mouse.h"

int ps2_irq1_fired = 0;
int ps2_irq12_fired = 0;
int ps2_polling_mode = 0;

static inline int ps2_wait_read(void) {
    uint32_t timeout = 100000;
    while (timeout--) {
        if (inb(PS2_STATUS_PORT) & 1) return 1;
        io_wait();
    }
    return 0;
}

static inline int ps2_wait_write(void) {
    uint32_t timeout = 100000;
    while (timeout--) {
        if ((inb(PS2_STATUS_PORT) & 2) == 0) return 1;
        io_wait();
    }
    return 0;
}

static inline void ps2_write_cmd(uint8_t cmd) {
    ps2_wait_write();
    outb(PS2_CMD_PORT, cmd);
}

static inline void ps2_write_data(uint8_t data) {
    ps2_wait_write();
    outb(PS2_DATA_PORT, data);
}

int ps2_has_data(void) {
    return inb(PS2_STATUS_PORT) & 1;
}

uint8_t ps2_read_data(void) {
    if (ps2_wait_read()) {
        return inb(PS2_DATA_PORT);
    }
    return 0xFF;
}

void ps2_dispatch_byte(uint8_t scancode, int is_mouse) {
    if (is_mouse) {
        mouse_handle_packet(scancode);
    } else {
        qemu_log("[RAW KBD] 0x");
        qemu_log_hex(scancode);

        static int extended = 0;
        if (scancode == 0xE0) {
            extended = 1;
            return;
        }

        // Bit 7 is set on break codes (key release) in Scancode Set 1
        if ((scancode & 0x80) == 0) {
            char c = scancode_to_ascii[scancode & 0x7F];
            if (c != 0) {
                qemu_log("[KEY] Decoded: ");
                char buf[3] = {c, '\n', '\0'};
                qemu_log(buf);
                
                extern int lockscreen_active;
                extern void lockscreen_handle_key(char c);
                if (lockscreen_active) {
                    lockscreen_handle_key(c);
                } else {
                    extern void wm_handle_keyboard(char c);
                    wm_handle_keyboard(c);
                }
            }
        }
        extended = 0;
    }
}

void ps2_init_robust(void) {
    qemu_log("[PS2] Starting Canonical 8042 Initialization...\n");
    
    // Step 1: Disable both PS/2 ports during initialization
    ps2_write_cmd(0xAD); // Disable Keyboard (Port 1)
    ps2_write_cmd(0xA7); // Disable Mouse (Port 2)
    
    // Step 2: Flush any stale data out of the output buffer
    uint32_t flush_count = 1000;
    while ((inb(PS2_STATUS_PORT) & 1) && flush_count > 0) {
        inb(PS2_DATA_PORT);
        flush_count--;
        io_wait();
    }
    
    // Step 3: Read current controller configuration byte
    ps2_write_cmd(0x20);
    uint8_t config = ps2_read_data();
    
    // Step 4: Configure the controller byte:
    // - Clear Bit 0 (IRQ 1 disable during test)
    // - Clear Bit 1 (IRQ 12 disable during test)
    // - Set Bit 6 = 1 (CRITICAL: Enable Set 2 -> Set 1 Hardware Translation)
    // - Clear Bits 4 & 5 (Clocks enabled)
    config &= ~(1 | 2);      // Disable interrupts temporarily
    config |= (1 << 6);      // ENABLE TRANSLATION (Hardware converts Set 2 -> Set 1!)
    config &= ~0x30;         // Ensure clocks are enabled
    ps2_write_cmd(0x60);
    ps2_write_data(config);
    
    // Step 5: Controller self-test
    ps2_write_cmd(0xAA);
    uint8_t self_test = ps2_read_data();
    if (self_test == 0x55) {
        qemu_log("[PS2] Controller Self-Test: PASSED (0x55)\n");
    } else {
        qemu_log("[PS2] Controller Self-Test: Ignored code (0x");
        qemu_log_hex(self_test);
    }
    
    // Step 6: Test interface ports
    ps2_write_cmd(0xAB); // Test Port 1
    uint8_t port1_test = ps2_read_data();
    if (port1_test == 0x00) {
        qemu_log("[PS2] Port 1 (Keyboard) Interface Test: OK\n");
    }
    
    ps2_write_cmd(0xA9); // Test Port 2
    uint8_t port2_test = ps2_read_data();
    if (port2_test == 0x00) {
        qemu_log("[PS2] Port 2 (Mouse) Interface Test: OK\n");
    }
    
    // Step 7: Enable both ports on the controller
    ps2_write_cmd(0xAE); // Enable Port 1
    ps2_write_cmd(0xA8); // Enable Port 2
    
    // Step 8: Re-read config byte, turn ON IRQ 1 and IRQ 12, ensure Translation is ON
    ps2_write_cmd(0x20);
    config = ps2_read_data();
    config |= 1;        // Enable IRQ 1 (Keyboard)
    config |= 2;        // Enable IRQ 12 (Mouse)
    config |= (1 << 6); // Enable Translation
    config &= ~0x30;    // Clocks active
    ps2_write_cmd(0x60);
    ps2_write_data(config);
    
    // Step 9: Reset Keyboard device and ENABLE SCANNING
    ps2_write_data(0xFF); // Reset command to keyboard
    uint8_t kbd_ack = ps2_read_data();
    if (kbd_ack == 0xFA) {
        uint8_t kbd_bat = ps2_read_data(); // 0xAA BAT completion
        (void)kbd_bat;
        qemu_log("[PS2] Keyboard Device Reset: OK (ACK 0xFA)\n");
    }
    
    // CRITICAL: Explicitly enable keyboard scanning (command 0xF4)
    ps2_write_data(0xF4);
    uint8_t scan_ack = ps2_read_data();
    if (scan_ack == 0xFA) {
        qemu_log("[PS2] Keyboard Scanning: ENABLED (0xF4 -> 0xFA)\n");
    }
    
    // Step 10: Initialize Mouse device
    // Send 0xF6 (Set Defaults)
    ps2_write_cmd(0xD4);
    ps2_write_data(0xF6);
    ps2_read_data(); // ACK 0xFA
    
    // Send 0xF4 (Enable Data Reporting / Streaming Mode)
    ps2_write_cmd(0xD4);
    ps2_write_data(0xF4);
    ps2_read_data(); // ACK 0xFA
    
    // Step 11: Final flush of any pending ACKs
    flush_count = 100;
    while ((inb(PS2_STATUS_PORT) & 1) && flush_count > 0) {
        inb(PS2_DATA_PORT);
        flush_count--;
        io_wait();
    }
    
    qemu_log("[PS2] Canonical Initialization Complete. Input devices ready.\n");
}

void ps2_troubleshooter_poll(void) {
    // If data is waiting in the PS/2 controller, drain and dispatch it!
    // This guarantees input works even if hardware interrupts are delayed or suppressed.
    if (ps2_has_data()) {
        uint32_t drain_limit = 32;
        while (ps2_has_data() && drain_limit > 0) {
            uint8_t status = inb(PS2_STATUS_PORT);
            uint8_t data = inb(PS2_DATA_PORT);
            int is_mouse = (status & 0x20) != 0;
            ps2_dispatch_byte(data, is_mouse);
            drain_limit--;
        }
    }
}
