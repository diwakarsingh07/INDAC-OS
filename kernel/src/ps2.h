#pragma once
#include <stdint.h>

#define PS2_DATA_PORT   0x60
#define PS2_STATUS_PORT 0x64
#define PS2_CMD_PORT    0x64

// Watchdog & diagnostic telemetry
extern int ps2_irq1_fired;
extern int ps2_irq12_fired;
extern int ps2_polling_mode;

// Global-standard 8042 initialization
void ps2_init_robust(void);

// Polling and status helpers
int ps2_has_data(void);
uint8_t ps2_read_data(void);

// Central input router (demuxes keyboard scancodes vs mouse packets)
void ps2_dispatch_byte(uint8_t data, int is_mouse);

// 60Hz watchdog troubleshooter (auto-activates if hardware interrupts stall)
void ps2_troubleshooter_poll(void);
