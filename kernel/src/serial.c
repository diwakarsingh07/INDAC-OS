#include "serial.h"
#include "io.h"

#define PORT 0x3F8          // COM1

void serial_init(void) {
    outb(PORT + 1, 0x00);    // Disable all interrupts
    outb(PORT + 3, 0x80);    // Enable DLAB (set baud rate divisor)
    outb(PORT + 0, 0x03);    // Set divisor to 3 (lo byte) 38400 baud
    outb(PORT + 1, 0x00);    //                  (hi byte)
    outb(PORT + 3, 0x03);    // 8 bits, no parity, one stop bit
    outb(PORT + 2, 0xC7);    // Enable FIFO, clear them, with 14-byte threshold
    outb(PORT + 4, 0x0B);    // Auxiliary output 2, RTS/DTR set
}

static int is_transmit_empty(void) {
    return inb(PORT + 5) & 0x20;
}

static void write_serial(char a) {
    uint32_t timeout = 100000;
    while (!is_transmit_empty() && timeout > 0) {
        timeout--;
    }
    if (timeout > 0) {
        outb(PORT, a);
    }
}

void qemu_log(const char* str) {
    while (*str) {
        if (*str == '\n') {
            write_serial('\r');
        }
        write_serial(*str++);
    }
}

void qemu_log_hex(unsigned long long value) {
    char buffer[20];
    buffer[0] = '0';
    buffer[1] = 'x';
    int idx = 2;
    for (int i = 15; i >= 0; i--) {
        unsigned char nibble = (value >> (i * 4)) & 0xF;
        if (nibble < 10) buffer[idx++] = '0' + nibble;
        else buffer[idx++] = 'A' + (nibble - 10);
    }
    buffer[idx] = '\n';
    buffer[idx + 1] = '\0';
    qemu_log(buffer);
}
