#ifndef MOUSE_H
#define MOUSE_H

#include <stdint.h>

extern int mouse_x;
extern int mouse_y;
extern int mouse_left_pressed;
extern int mouse_left_clicked;

void mouse_init(void);
void mouse_handle_packet(uint8_t packet);

#endif
