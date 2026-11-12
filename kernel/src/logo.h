#pragma once
#include <stdint.h>

#define LOGO_WIDTH 16
#define LOGO_HEIGHT 16

#define Y 0x00FFFF00 // Yellow
#define B 0x00000000 // Black

const uint32_t logo_pixels[LOGO_WIDTH * LOGO_HEIGHT] = {
    B, B, B, B, Y, Y, Y, Y, Y, Y, Y, Y, B, B, B, B,
    B, B, Y, Y, Y, Y, Y, Y, Y, Y, Y, Y, Y, Y, B, B,
    B, Y, Y, B, B, Y, Y, Y, Y, B, B, Y, Y, Y, Y, B,
    B, Y, Y, B, B, Y, Y, Y, Y, B, B, Y, Y, Y, Y, B,
    Y, Y, Y, Y, Y, Y, Y, Y, Y, Y, Y, Y, Y, Y, Y, Y,
    Y, Y, Y, Y, Y, Y, Y, Y, Y, Y, Y, Y, Y, Y, Y, Y,
    Y, Y, Y, Y, Y, Y, Y, Y, Y, Y, Y, Y, Y, Y, Y, Y,
    Y, Y, B, Y, Y, Y, Y, Y, Y, Y, Y, Y, Y, B, Y, Y,
    Y, Y, B, B, Y, Y, Y, Y, Y, Y, Y, Y, B, B, Y, Y,
    B, Y, Y, B, B, B, B, B, B, B, B, B, B, Y, Y, B,
    B, Y, Y, Y, B, B, B, B, B, B, B, B, Y, Y, Y, B,
    B, B, Y, Y, Y, Y, Y, Y, Y, Y, Y, Y, Y, Y, B, B,
    B, B, B, B, Y, Y, Y, Y, Y, Y, Y, Y, B, B, B, B,
    B, B, B, B, B, B, B, B, B, B, B, B, B, B, B, B,
    B, B, B, B, B, B, B, B, B, B, B, B, B, B, B, B,
    B, B, B, B, B, B, B, B, B, B, B, B, B, B, B, B
};
