#pragma once

#include <stdint.h>

/*
 * Premium 16x16 Anti-Aliased Bitmap Font
 * 
 * 4-level grayscale anti-aliasing for smooth text rendering.
 * Covers printable ASCII 32-126 (95 glyphs).
 * Each glyph is 16 rows x 16 columns of uint8_t alpha values.
 *
 * Grayscale levels:
 *   0   = transparent
 *   85  = 33% opacity
 *   170 = 66% opacity
 *   255 = fully opaque
 *
 * Glyph design: clean modern sans-serif inspired by SF Pro / Segoe UI.
 *   - Consistent baseline at row 13, cap-height at row 2, x-height at row 5
 *   - Ascenders to row 1, descenders to row 15
 *   - 1px strokes for lowercase, 2px for uppercase stems
 *   - Rounded terminals on a, c, e, s
 *   - Open counters on numerals
 */
extern const uint8_t font16_glyphs[95][16][16];

/* Per-glyph advance widths for proportional spacing */
extern const uint8_t font16_advance[95];
