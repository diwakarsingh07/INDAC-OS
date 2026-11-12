/*
 * icons.h — Embedded 24x24 pixel-art icon library for IndacOS
 *
 * Each icon is 24×24 pixels in ARGB format (0xAARRGGBB).
 * 0xFF = fully opaque, 0x00 = fully transparent.
 * 576 uint32_t values per icon, row-major order.
 */
#pragma once
#include <stdint.h>

#define ICON_SIZE 24
#define ICON_PIXELS (ICON_SIZE * ICON_SIZE)

extern const uint32_t icon_folder[576];
extern const uint32_t icon_folder_open[576];
extern const uint32_t icon_document[576];
extern const uint32_t icon_image[576];
extern const uint32_t icon_code[576];
extern const uint32_t icon_binary[576];
extern const uint32_t icon_settings[576];
extern const uint32_t icon_terminal[576];
extern const uint32_t icon_calculator[576];
extern const uint32_t icon_music[576];
extern const uint32_t icon_doom[576];
extern const uint32_t icon_app_generic[576];
