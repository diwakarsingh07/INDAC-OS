#ifndef SERIAL_H
#define SERIAL_H

void serial_init(void);
void qemu_log(const char* str);
void qemu_log_hex(unsigned long long value);

#endif
