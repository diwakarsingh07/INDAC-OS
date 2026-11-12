/*
 * icons.c — Embedded 24x24 ARGB pixel-art icons for IndacOS
 *
 * Format: 0xAARRGGBB, row-major, 24 pixels per row.
 * 0x00000000 = fully transparent
 * 0xFF...... = fully opaque
 * 0x80...... = 50% alpha (anti-alias edges)
 *
 * All data is const → .rodata section.
 */
#include "icons.h"

/* Shorthand macros for readability */
#define __  0x00000000  /* transparent */
#define BK  0xFF1A1A1A  /* black/near-black outline */
#define WH  0xFFFFFFFF  /* white */

/* =========================================================================
 * ICON 1: icon_folder — Classic yellow folder with tab, 3D shading
 * ========================================================================= */
#define F1  0xFFFFCC33  /* folder bright gold */
#define F2  0xFFE6B800  /* folder medium amber */
#define F3  0xFFC89E00  /* folder dark amber shadow */
#define F4  0xFFFFDD66  /* folder highlight */
#define F5  0xFF8B6914  /* folder outline dark brown */

const uint32_t icon_folder[576] = {
/*  0 */ __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __,
/*  1 */ __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __,
/*  2 */ __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __,
/*  3 */ __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __,
/*  4 */ __, __, __, F5, F5, F5, F5, F5, F5, F5, F5, __, __, __, __, __, __, __, __, __, __, __, __, __,
/*  5 */ __, __, F5, F4, F4, F1, F1, F1, F1, F1, F1, F5, __, __, __, __, __, __, __, __, __, __, __, __,
/*  6 */ __, __, F5, F1, F1, F1, F1, F1, F1, F1, F1, F5, F5, F5, F5, F5, F5, F5, F5, F5, F5, F5, __, __,
/*  7 */ __, __, F5, F4, F4, F4, F4, F4, F4, F4, F4, F4, F4, F4, F4, F4, F4, F4, F4, F4, F4, F5, __, __,
/*  8 */ __, __, F5, F4, F1, F1, F1, F1, F1, F1, F1, F1, F1, F1, F1, F1, F1, F1, F1, F1, F1, F5, __, __,
/*  9 */ __, __, F5, F1, F1, F1, F1, F1, F1, F1, F1, F1, F1, F1, F1, F1, F1, F1, F1, F1, F1, F5, __, __,
/* 10 */ __, __, F5, F1, F1, F1, F1, F1, F1, F1, F1, F1, F1, F1, F1, F1, F1, F1, F1, F1, F2, F5, __, __,
/* 11 */ __, __, F5, F1, F1, F1, F1, F1, F1, F1, F1, F1, F1, F1, F1, F1, F1, F1, F1, F1, F2, F5, __, __,
/* 12 */ __, __, F5, F1, F1, F1, F1, F1, F1, F1, F1, F1, F1, F1, F1, F1, F1, F1, F1, F2, F2, F5, __, __,
/* 13 */ __, __, F5, F1, F1, F1, F1, F1, F1, F1, F1, F1, F1, F1, F1, F1, F1, F1, F1, F2, F2, F5, __, __,
/* 14 */ __, __, F5, F2, F1, F1, F1, F1, F1, F1, F1, F1, F1, F1, F1, F1, F1, F1, F2, F2, F3, F5, __, __,
/* 15 */ __, __, F5, F2, F2, F1, F1, F1, F1, F1, F1, F1, F1, F1, F1, F1, F1, F2, F2, F2, F3, F5, __, __,
/* 16 */ __, __, F5, F2, F2, F2, F1, F1, F1, F1, F1, F1, F1, F1, F1, F1, F2, F2, F2, F3, F3, F5, __, __,
/* 17 */ __, __, F5, F2, F2, F2, F2, F2, F2, F2, F2, F2, F2, F2, F2, F2, F2, F2, F3, F3, F3, F5, __, __,
/* 18 */ __, __, F5, F3, F3, F3, F3, F3, F3, F3, F3, F3, F3, F3, F3, F3, F3, F3, F3, F3, F3, F5, __, __,
/* 19 */ __, __, __, F5, F5, F5, F5, F5, F5, F5, F5, F5, F5, F5, F5, F5, F5, F5, F5, F5, F5, __, __, __,
/* 20 */ __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __,
/* 21 */ __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __,
/* 22 */ __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __,
/* 23 */ __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __,
};

#undef F1
#undef F2
#undef F3
#undef F4
#undef F5

/* =========================================================================
 * ICON 2: icon_folder_open — Opened folder showing papers inside
 * ========================================================================= */
#define F1  0xFFFFCC33  /* folder bright gold */
#define F2  0xFFE6B800  /* folder medium amber */
#define F3  0xFFC89E00  /* folder dark amber shadow */
#define F4  0xFFFFDD66  /* folder highlight */
#define F5  0xFF8B6914  /* folder outline dark brown */
#define PP  0xFFEEEEEE  /* paper white */
#define PL  0xFFCCCCCC  /* paper line */

const uint32_t icon_folder_open[576] = {
/*  0 */ __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __,
/*  1 */ __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __,
/*  2 */ __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __,
/*  3 */ __, __, __, F5, F5, F5, F5, F5, F5, F5, F5, __, __, __, __, __, __, __, __, __, __, __, __, __,
/*  4 */ __, __, F5, F4, F4, F1, F1, F1, F1, F1, F1, F5, __, __, __, __, __, __, __, __, __, __, __, __,
/*  5 */ __, __, F5, F1, F1, F1, F1, F1, F1, F1, F1, F5, F5, F5, F5, F5, F5, F5, F5, F5, F5, F5, __, __,
/*  6 */ __, __, F5, F1, F1, BK, BK, BK, BK, BK, BK, BK, BK, BK, BK, BK, BK, BK, BK, F1, F1, F5, __, __,
/*  7 */ __, __, F5, F1, F1, BK, PP, PP, PP, PP, PP, PP, PP, PP, PP, PP, PP, PP, BK, F1, F1, F5, __, __,
/*  8 */ __, __, F5, F1, F1, BK, PP, PL, PL, PL, PL, PL, PL, PL, PP, PP, PP, PP, BK, F2, F1, F5, __, __,
/*  9 */ __, __, F5, F1, F1, BK, PP, PP, PP, PP, PP, PP, PP, PP, PP, PP, PP, PP, BK, F2, F2, F5, __, __,
/* 10 */ __, __, F5, F1, F1, BK, PP, PL, PL, PL, PL, PL, PL, PP, PP, PP, PP, PP, BK, F2, F2, F5, __, __,
/* 11 */ __, F5, F5, F5, F5, F5, F5, F5, F5, F5, F5, F5, F5, F5, F5, F5, __, __, BK, F2, F2, F5, __, __,
/* 12 */ F5, F4, F4, F4, F1, F1, F1, F1, F1, F1, F1, F1, F1, F1, F1, F1, F5, __, BK, F2, F2, F5, __, __,
/* 13 */ F5, F4, F1, F1, F1, F1, F1, F1, F1, F1, F1, F1, F1, F1, F1, F1, F1, F5, BK, F3, F3, F5, __, __,
/* 14 */ __, F5, F1, F1, F1, F1, F1, F1, F1, F1, F1, F1, F1, F1, F1, F1, F1, F2, F5, F3, F3, F5, __, __,
/* 15 */ __, F5, F1, F1, F1, F1, F1, F1, F1, F1, F1, F1, F1, F1, F1, F2, F2, F2, F2, F5, F3, F5, __, __,
/* 16 */ __, __, F5, F2, F1, F1, F1, F1, F1, F1, F1, F1, F1, F1, F2, F2, F2, F2, F3, F3, F5, __, __, __,
/* 17 */ __, __, F5, F2, F2, F2, F2, F2, F2, F2, F2, F2, F2, F2, F2, F2, F3, F3, F3, F5, __, __, __, __,
/* 18 */ __, __, __, F5, F3, F3, F3, F3, F3, F3, F3, F3, F3, F3, F3, F3, F3, F3, F5, __, __, __, __, __,
/* 19 */ __, __, __, __, F5, F5, F5, F5, F5, F5, F5, F5, F5, F5, F5, F5, F5, F5, __, __, __, __, __, __,
/* 20 */ __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __,
/* 21 */ __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __,
/* 22 */ __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __,
/* 23 */ __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __,
};

#undef F1
#undef F2
#undef F3
#undef F4
#undef F5
#undef PP
#undef PL

/* =========================================================================
 * ICON 3: icon_document — White page with folded corner and text lines
 * ========================================================================= */
#define D1  0xFFF5F5F5  /* page white */
#define D2  0xFFE0E0E0  /* page edge/fold shadow */
#define D3  0xFFCCCCCC  /* fold crease */
#define D4  0xFF6699CC  /* text line blue */
#define D5  0xFF99AACC  /* lighter text line */
#define OL  0xFF555555  /* outline gray */

const uint32_t icon_document[576] = {
/*  0 */ __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __,
/*  1 */ __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __,
/*  2 */ __, __, __, __, OL, OL, OL, OL, OL, OL, OL, OL, OL, OL, OL, OL, OL, OL, __, __, __, __, __, __,
/*  3 */ __, __, __, __, OL, D1, D1, D1, D1, D1, D1, D1, D1, D1, D1, D1, OL, OL, __, __, __, __, __, __,
/*  4 */ __, __, __, __, OL, D1, D1, D1, D1, D1, D1, D1, D1, D1, D1, OL, D3, OL, __, __, __, __, __, __,
/*  5 */ __, __, __, __, OL, D1, D1, D1, D1, D1, D1, D1, D1, D1, OL, D3, D2, OL, __, __, __, __, __, __,
/*  6 */ __, __, __, __, OL, D1, D1, D1, D1, D1, D1, D1, D1, OL, OL, OL, OL, OL, __, __, __, __, __, __,
/*  7 */ __, __, __, __, OL, D1, D1, D1, D1, D1, D1, D1, D1, D1, D1, D1, D1, OL, __, __, __, __, __, __,
/*  8 */ __, __, __, __, OL, D1, D1, D1, D1, D1, D1, D1, D1, D1, D1, D1, D1, OL, __, __, __, __, __, __,
/*  9 */ __, __, __, __, OL, D1, D1, D4, D4, D4, D4, D4, D4, D4, D4, D1, D1, OL, __, __, __, __, __, __,
/* 10 */ __, __, __, __, OL, D1, D1, D1, D1, D1, D1, D1, D1, D1, D1, D1, D1, OL, __, __, __, __, __, __,
/* 11 */ __, __, __, __, OL, D1, D1, D4, D4, D4, D4, D4, D4, D4, D1, D1, D1, OL, __, __, __, __, __, __,
/* 12 */ __, __, __, __, OL, D1, D1, D1, D1, D1, D1, D1, D1, D1, D1, D1, D1, OL, __, __, __, __, __, __,
/* 13 */ __, __, __, __, OL, D1, D1, D5, D5, D5, D5, D5, D5, D5, D5, D5, D1, OL, __, __, __, __, __, __,
/* 14 */ __, __, __, __, OL, D1, D1, D1, D1, D1, D1, D1, D1, D1, D1, D1, D1, OL, __, __, __, __, __, __,
/* 15 */ __, __, __, __, OL, D1, D1, D4, D4, D4, D4, D4, D4, D1, D1, D1, D1, OL, __, __, __, __, __, __,
/* 16 */ __, __, __, __, OL, D1, D1, D1, D1, D1, D1, D1, D1, D1, D1, D1, D1, OL, __, __, __, __, __, __,
/* 17 */ __, __, __, __, OL, D1, D1, D1, D1, D1, D1, D1, D1, D1, D1, D1, D1, OL, __, __, __, __, __, __,
/* 18 */ __, __, __, __, OL, D1, D1, D1, D1, D1, D1, D1, D1, D1, D1, D1, D1, OL, __, __, __, __, __, __,
/* 19 */ __, __, __, __, OL, D2, D2, D2, D2, D2, D2, D2, D2, D2, D2, D2, D2, OL, __, __, __, __, __, __,
/* 20 */ __, __, __, __, OL, OL, OL, OL, OL, OL, OL, OL, OL, OL, OL, OL, OL, OL, __, __, __, __, __, __,
/* 21 */ __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __,
/* 22 */ __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __,
/* 23 */ __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __,
};

#undef D1
#undef D2
#undef D3
#undef D4
#undef D5
#undef OL

/* =========================================================================
 * ICON 4: icon_image — Landscape: blue sky, green hill, yellow sun, border
 * ========================================================================= */
#define S1  0xFF55AAEE  /* sky light blue */
#define S2  0xFF4488CC  /* sky mid blue */
#define S3  0xFF3366AA  /* sky deep blue */
#define SN  0xFFFFDD44  /* sun yellow */
#define G1  0xFF44BB44  /* grass bright green */
#define G2  0xFF339933  /* grass dark green */
#define G3  0xFF2D7D2D  /* grass darkest */
#define OL  0xFF333333  /* border */

const uint32_t icon_image[576] = {
/*  0 */ __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __,
/*  1 */ __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __,
/*  2 */ __, __, OL, OL, OL, OL, OL, OL, OL, OL, OL, OL, OL, OL, OL, OL, OL, OL, OL, OL, OL, OL, __, __,
/*  3 */ __, __, OL, S1, S1, S1, S1, S1, S1, S1, S1, S1, S1, S1, S1, S1, S1, S1, SN, SN, SN, OL, __, __,
/*  4 */ __, __, OL, S1, S1, S1, S1, S1, S1, S1, S1, S1, S1, S1, S1, S1, S1, SN, SN, SN, SN, OL, __, __,
/*  5 */ __, __, OL, S1, S1, S1, S1, S1, S1, S1, S1, S1, S1, S1, S1, S1, S1, SN, SN, SN, SN, OL, __, __,
/*  6 */ __, __, OL, S1, S1, S1, S1, S1, S1, S1, S1, S1, S1, S1, S1, S1, S1, S1, SN, SN, SN, OL, __, __,
/*  7 */ __, __, OL, S2, S1, S1, S1, S1, S1, S1, S1, S1, S1, S1, S1, S1, S1, S1, S1, S1, S2, OL, __, __,
/*  8 */ __, __, OL, S2, S2, S1, S1, S1, S1, S1, S1, S1, S1, S1, S1, S1, S1, S1, S1, S2, S2, OL, __, __,
/*  9 */ __, __, OL, S2, S2, S2, S2, S1, S1, S1, S1, S1, S1, S1, S1, S1, S1, S2, S2, S2, S2, OL, __, __,
/* 10 */ __, __, OL, S3, S2, S2, S2, S2, S2, S1, S1, S1, S1, S1, S2, S2, S2, S2, S2, S2, S3, OL, __, __,
/* 11 */ __, __, OL, S3, S3, S2, S2, S2, S2, S2, S2, S2, S2, S2, S2, S2, S2, S2, S2, S3, S3, OL, __, __,
/* 12 */ __, __, OL, S3, S3, S3, S3, S2, S2, S2, S2, S2, S2, S2, S2, S2, S3, S3, S3, S3, S3, OL, __, __,
/* 13 */ __, __, OL, G1, G1, G1, G1, G1, G1, S3, S3, S3, S3, S3, G1, G1, G1, G1, G1, G1, G1, OL, __, __,
/* 14 */ __, __, OL, G1, G1, G1, G1, G1, G1, G1, G1, G1, G1, G1, G1, G1, G1, G1, G1, G1, G1, OL, __, __,
/* 15 */ __, __, OL, G1, G1, G1, G1, G1, G1, G1, G1, G1, G1, G1, G1, G1, G1, G1, G1, G1, G1, OL, __, __,
/* 16 */ __, __, OL, G2, G1, G1, G1, G1, G1, G1, G1, G1, G1, G1, G1, G1, G1, G1, G1, G1, G2, OL, __, __,
/* 17 */ __, __, OL, G2, G2, G2, G1, G1, G1, G1, G1, G1, G1, G1, G1, G1, G1, G1, G2, G2, G2, OL, __, __,
/* 18 */ __, __, OL, G3, G2, G2, G2, G2, G2, G2, G1, G1, G1, G1, G2, G2, G2, G2, G2, G2, G3, OL, __, __,
/* 19 */ __, __, OL, G3, G3, G3, G3, G3, G2, G2, G2, G2, G2, G2, G2, G3, G3, G3, G3, G3, G3, OL, __, __,
/* 20 */ __, __, OL, OL, OL, OL, OL, OL, OL, OL, OL, OL, OL, OL, OL, OL, OL, OL, OL, OL, OL, OL, __, __,
/* 21 */ __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __,
/* 22 */ __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __,
/* 23 */ __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __,
};

#undef S1
#undef S2
#undef S3
#undef SN
#undef G1
#undef G2
#undef G3
#undef OL

/* =========================================================================
 * ICON 5: icon_code — Dark code window with colored syntax lines
 * ========================================================================= */
#define BG  0xFF1E1E2E  /* dark editor background */
#define TB  0xFF33334D  /* title bar */
#define CY  0xFF66CCCC  /* cyan bracket */
#define GN  0xFF88CC66  /* green text */
#define OR  0xFFFF9944  /* orange bracket */
#define GY  0xFF666688  /* gray comment/line number */
#define OL  0xFF2A2A40  /* outline */

const uint32_t icon_code[576] = {
/*  0 */ __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __,
/*  1 */ __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __,
/*  2 */ __, __, OL, OL, OL, OL, OL, OL, OL, OL, OL, OL, OL, OL, OL, OL, OL, OL, OL, OL, OL, OL, __, __,
/*  3 */ __, __, OL, TB, TB, TB, TB, TB, TB, TB, TB, TB, TB, TB, TB, TB, TB, TB, TB, TB, TB, OL, __, __,
/*  4 */ __, __, OL, 0xFFFF5555, __, 0xFFFFCC33, __, 0xFF55CC55, __, TB, TB, TB, TB, TB, TB, TB, TB, TB, TB, TB, TB, OL, __, __,
/*  5 */ __, __, OL, TB, TB, TB, TB, TB, TB, TB, TB, TB, TB, TB, TB, TB, TB, TB, TB, TB, TB, OL, __, __,
/*  6 */ __, __, OL, OL, OL, OL, OL, OL, OL, OL, OL, OL, OL, OL, OL, OL, OL, OL, OL, OL, OL, OL, __, __,
/*  7 */ __, __, OL, BG, BG, BG, BG, BG, BG, BG, BG, BG, BG, BG, BG, BG, BG, BG, BG, BG, BG, OL, __, __,
/*  8 */ __, __, OL, BG, GY, GY, BG, CY, CY, GN, GN, GN, GN, GN, GN, CY, BG, BG, BG, BG, BG, OL, __, __,
/*  9 */ __, __, OL, BG, BG, BG, BG, BG, BG, BG, BG, BG, BG, BG, BG, BG, BG, BG, BG, BG, BG, OL, __, __,
/* 10 */ __, __, OL, BG, GY, GY, BG, BG, CY, CY, GN, GN, GN, GN, OR, OR, BG, BG, BG, BG, BG, OL, __, __,
/* 11 */ __, __, OL, BG, BG, BG, BG, BG, BG, BG, BG, BG, BG, BG, BG, BG, BG, BG, BG, BG, BG, OL, __, __,
/* 12 */ __, __, OL, BG, GY, GY, BG, BG, BG, GN, GN, GN, GN, GN, GN, GN, GN, BG, BG, BG, BG, OL, __, __,
/* 13 */ __, __, OL, BG, BG, BG, BG, BG, BG, BG, BG, BG, BG, BG, BG, BG, BG, BG, BG, BG, BG, OL, __, __,
/* 14 */ __, __, OL, BG, GY, GY, BG, BG, OR, OR, CY, CY, CY, CY, CY, BG, BG, BG, BG, BG, BG, OL, __, __,
/* 15 */ __, __, OL, BG, BG, BG, BG, BG, BG, BG, BG, BG, BG, BG, BG, BG, BG, BG, BG, BG, BG, OL, __, __,
/* 16 */ __, __, OL, BG, GY, GY, BG, CY, GN, GN, GN, GN, OR, OR, BG, BG, BG, BG, BG, BG, BG, OL, __, __,
/* 17 */ __, __, OL, BG, BG, BG, BG, BG, BG, BG, BG, BG, BG, BG, BG, BG, BG, BG, BG, BG, BG, OL, __, __,
/* 18 */ __, __, OL, BG, GY, GY, BG, OR, OR, GN, GN, GN, GN, CY, CY, CY, BG, BG, BG, BG, BG, OL, __, __,
/* 19 */ __, __, OL, BG, BG, BG, BG, BG, BG, BG, BG, BG, BG, BG, BG, BG, BG, BG, BG, BG, BG, OL, __, __,
/* 20 */ __, __, OL, OL, OL, OL, OL, OL, OL, OL, OL, OL, OL, OL, OL, OL, OL, OL, OL, OL, OL, OL, __, __,
/* 21 */ __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __,
/* 22 */ __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __,
/* 23 */ __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __,
};

#undef BG
#undef TB
#undef CY
#undef GN
#undef OR
#undef GY
#undef OL

/* =========================================================================
 * ICON 6: icon_binary — Purple chip with circuit traces
 * ========================================================================= */
#define P1  0xFF7755CC  /* chip purple bright */
#define P2  0xFF6644AA  /* chip purple mid */
#define P3  0xFF553399  /* chip purple dark */
#define P4  0xFF9977EE  /* chip highlight */
#define TR  0xFF44DDAA  /* circuit trace teal */
#define OL  0xFF2D2255  /* outline dark purple */

const uint32_t icon_binary[576] = {
/*  0 */ __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __,
/*  1 */ __, __, __, __, __, __, TR, __, __, TR, __, __, __, __, TR, __, __, TR, __, __, __, __, __, __,
/*  2 */ __, __, __, __, __, __, TR, __, __, TR, __, __, __, __, TR, __, __, TR, __, __, __, __, __, __,
/*  3 */ __, __, __, __, OL, OL, OL, OL, OL, OL, OL, OL, OL, OL, OL, OL, OL, OL, OL, OL, __, __, __, __,
/*  4 */ __, __, __, __, OL, P4, P4, P1, P1, P1, P1, P1, P1, P1, P1, P1, P1, P1, P4, OL, __, __, __, __,
/*  5 */ __, __, __, __, OL, P4, P1, P1, P1, P1, P1, P1, P1, P1, P1, P1, P1, P1, P1, OL, __, __, __, __,
/*  6 */ __, __, TR, TR, OL, P1, P1, OL, OL, OL, OL, OL, OL, OL, OL, OL, OL, P1, P1, OL, TR, TR, __, __,
/*  7 */ __, __, __, __, OL, P1, P1, OL, P3, P3, P3, P3, P3, P3, P3, P3, OL, P1, P1, OL, __, __, __, __,
/*  8 */ __, __, TR, TR, OL, P1, P1, OL, P3, TR, TR, P3, P3, TR, TR, P3, OL, P1, P1, OL, TR, TR, __, __,
/*  9 */ __, __, __, __, OL, P1, P1, OL, P3, TR, TR, P3, P3, TR, TR, P3, OL, P1, P1, OL, __, __, __, __,
/* 10 */ __, __, TR, TR, OL, P1, P1, OL, P3, P3, P3, P3, P3, P3, P3, P3, OL, P1, P1, OL, TR, TR, __, __,
/* 11 */ __, __, __, __, OL, P1, P1, OL, P3, P3, P3, P3, P3, P3, P3, P3, OL, P1, P1, OL, __, __, __, __,
/* 12 */ __, __, TR, TR, OL, P1, P1, OL, P3, TR, TR, P3, P3, TR, TR, P3, OL, P1, P1, OL, TR, TR, __, __,
/* 13 */ __, __, __, __, OL, P1, P1, OL, P3, TR, TR, P3, P3, TR, TR, P3, OL, P1, P1, OL, __, __, __, __,
/* 14 */ __, __, TR, TR, OL, P1, P1, OL, P3, P3, P3, P3, P3, P3, P3, P3, OL, P1, P1, OL, TR, TR, __, __,
/* 15 */ __, __, __, __, OL, P1, P1, OL, P3, P3, P3, P3, P3, P3, P3, P3, OL, P1, P1, OL, __, __, __, __,
/* 16 */ __, __, TR, TR, OL, P1, P1, OL, OL, OL, OL, OL, OL, OL, OL, OL, OL, P1, P1, OL, TR, TR, __, __,
/* 17 */ __, __, __, __, OL, P2, P1, P1, P1, P1, P1, P1, P1, P1, P1, P1, P1, P1, P2, OL, __, __, __, __,
/* 18 */ __, __, __, __, OL, P2, P2, P2, P2, P2, P2, P2, P2, P2, P2, P2, P2, P2, P2, OL, __, __, __, __,
/* 19 */ __, __, __, __, OL, OL, OL, OL, OL, OL, OL, OL, OL, OL, OL, OL, OL, OL, OL, OL, __, __, __, __,
/* 20 */ __, __, __, __, __, __, TR, __, __, TR, __, __, __, __, TR, __, __, TR, __, __, __, __, __, __,
/* 21 */ __, __, __, __, __, __, TR, __, __, TR, __, __, __, __, TR, __, __, TR, __, __, __, __, __, __,
/* 22 */ __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __,
/* 23 */ __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __,
};

#undef P1
#undef P2
#undef P3
#undef P4
#undef TR
#undef OL

/* =========================================================================
 * ICON 7: icon_settings — Gear/cog in slate gray
 * ========================================================================= */
#define G1  0xFF8899AA  /* gear light slate */
#define G2  0xFF667788  /* gear mid slate */
#define G3  0xFF556677  /* gear dark slate */
#define OL  0xFF334455  /* outline */
#define HO  0xFF1E2A36  /* hollow center */

const uint32_t icon_settings[576] = {
/*  0 */ __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __,
/*  1 */ __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __,
/*  2 */ __, __, __, __, __, __, __, __, OL, OL, OL, OL, OL, OL, OL, OL, __, __, __, __, __, __, __, __,
/*  3 */ __, __, __, __, __, __, __, __, OL, G1, G1, G1, G1, G1, G1, OL, __, __, __, __, __, __, __, __,
/*  4 */ __, __, __, __, __, __, OL, OL, OL, G1, G1, G2, G2, G1, G1, OL, OL, OL, __, __, __, __, __, __,
/*  5 */ __, __, __, __, __, OL, G1, G1, G1, G1, G2, G2, G2, G2, G1, G1, G1, G1, OL, __, __, __, __, __,
/*  6 */ __, __, __, __, OL, OL, G1, G1, G2, G2, G2, G3, G3, G2, G2, G2, G1, G1, OL, OL, __, __, __, __,
/*  7 */ __, __, __, __, __, OL, G1, G2, G2, G3, OL, OL, OL, OL, G3, G2, G2, G1, OL, __, __, __, __, __,
/*  8 */ __, __, __, __, OL, OL, G2, G2, G3, OL, HO, HO, HO, HO, OL, G3, G2, G2, OL, OL, __, __, __, __,
/*  9 */ __, __, OL, OL, G1, G1, G2, G3, OL, HO, HO, HO, HO, HO, HO, OL, G3, G2, G1, G1, OL, OL, __, __,
/* 10 */ __, __, OL, G1, G1, G2, G2, G3, OL, HO, HO, HO, HO, HO, HO, OL, G3, G2, G2, G1, G1, OL, __, __,
/* 11 */ __, __, OL, G1, G2, G2, G3, G3, OL, HO, HO, HO, HO, HO, HO, OL, G3, G3, G2, G2, G1, OL, __, __,
/* 12 */ __, __, OL, G1, G2, G2, G3, G3, OL, HO, HO, HO, HO, HO, HO, OL, G3, G3, G2, G2, G1, OL, __, __,
/* 13 */ __, __, OL, G1, G1, G2, G2, G3, OL, HO, HO, HO, HO, HO, HO, OL, G3, G2, G2, G1, G1, OL, __, __,
/* 14 */ __, __, OL, OL, G1, G1, G2, G3, OL, HO, HO, HO, HO, HO, HO, OL, G3, G2, G1, G1, OL, OL, __, __,
/* 15 */ __, __, __, __, OL, OL, G2, G2, G3, OL, HO, HO, HO, HO, OL, G3, G2, G2, OL, OL, __, __, __, __,
/* 16 */ __, __, __, __, __, OL, G1, G2, G2, G3, OL, OL, OL, OL, G3, G2, G2, G1, OL, __, __, __, __, __,
/* 17 */ __, __, __, __, OL, OL, G1, G1, G2, G2, G2, G3, G3, G2, G2, G2, G1, G1, OL, OL, __, __, __, __,
/* 18 */ __, __, __, __, __, OL, G1, G1, G1, G1, G2, G2, G2, G2, G1, G1, G1, G1, OL, __, __, __, __, __,
/* 19 */ __, __, __, __, __, __, OL, OL, OL, G1, G1, G2, G2, G1, G1, OL, OL, OL, __, __, __, __, __, __,
/* 20 */ __, __, __, __, __, __, __, __, OL, G2, G2, G3, G3, G2, G2, OL, __, __, __, __, __, __, __, __,
/* 21 */ __, __, __, __, __, __, __, __, OL, OL, OL, OL, OL, OL, OL, OL, __, __, __, __, __, __, __, __,
/* 22 */ __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __,
/* 23 */ __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __,
};

#undef G1
#undef G2
#undef G3
#undef OL
#undef HO

/* =========================================================================
 * ICON 8: icon_terminal — Dark rounded rect with green >_ prompt
 * ========================================================================= */
#define BG  0xFF1A1A2E  /* terminal dark bg */
#define BD  0xFF2A2A40  /* border */
#define GR  0xFF33FF66  /* green prompt */
#define G2  0xFF22CC44  /* green darker */

const uint32_t icon_terminal[576] = {
/*  0 */ __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __,
/*  1 */ __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __,
/*  2 */ __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __,
/*  3 */ __, __, __, __, BD, BD, BD, BD, BD, BD, BD, BD, BD, BD, BD, BD, BD, BD, BD, BD, __, __, __, __,
/*  4 */ __, __, __, BD, BD, BD, BD, BD, BD, BD, BD, BD, BD, BD, BD, BD, BD, BD, BD, BD, BD, __, __, __,
/*  5 */ __, __, BD, BD, BG, BG, BG, BG, BG, BG, BG, BG, BG, BG, BG, BG, BG, BG, BG, BG, BD, BD, __, __,
/*  6 */ __, __, BD, BG, BG, BG, BG, BG, BG, BG, BG, BG, BG, BG, BG, BG, BG, BG, BG, BG, BG, BD, __, __,
/*  7 */ __, __, BD, BG, BG, BG, BG, BG, BG, BG, BG, BG, BG, BG, BG, BG, BG, BG, BG, BG, BG, BD, __, __,
/*  8 */ __, __, BD, BG, BG, BG, BG, BG, BG, BG, BG, BG, BG, BG, BG, BG, BG, BG, BG, BG, BG, BD, __, __,
/*  9 */ __, __, BD, BG, BG, BG, GR, BG, BG, BG, BG, BG, BG, BG, BG, BG, BG, BG, BG, BG, BG, BD, __, __,
/* 10 */ __, __, BD, BG, BG, BG, BG, GR, BG, BG, BG, BG, BG, BG, BG, BG, BG, BG, BG, BG, BG, BD, __, __,
/* 11 */ __, __, BD, BG, BG, BG, BG, BG, GR, BG, BG, BG, BG, BG, BG, BG, BG, BG, BG, BG, BG, BD, __, __,
/* 12 */ __, __, BD, BG, BG, BG, BG, BG, BG, GR, BG, BG, BG, BG, BG, BG, BG, BG, BG, BG, BG, BD, __, __,
/* 13 */ __, __, BD, BG, BG, BG, BG, BG, GR, BG, BG, BG, BG, BG, BG, BG, BG, BG, BG, BG, BG, BD, __, __,
/* 14 */ __, __, BD, BG, BG, BG, BG, GR, BG, BG, BG, BG, BG, BG, BG, BG, BG, BG, BG, BG, BG, BD, __, __,
/* 15 */ __, __, BD, BG, BG, BG, GR, BG, BG, BG, BG, GR, GR, GR, GR, GR, BG, BG, BG, BG, BG, BD, __, __,
/* 16 */ __, __, BD, BG, BG, BG, BG, BG, BG, BG, BG, BG, BG, BG, BG, BG, BG, BG, BG, BG, BG, BD, __, __,
/* 17 */ __, __, BD, BG, BG, BG, BG, BG, BG, BG, BG, BG, BG, BG, BG, BG, BG, BG, BG, BG, BG, BD, __, __,
/* 18 */ __, __, BD, BG, BG, BG, BG, BG, BG, BG, BG, BG, BG, BG, BG, BG, BG, BG, BG, BG, BG, BD, __, __,
/* 19 */ __, __, BD, BD, BG, BG, BG, BG, BG, BG, BG, BG, BG, BG, BG, BG, BG, BG, BG, BG, BD, BD, __, __,
/* 20 */ __, __, __, BD, BD, BD, BD, BD, BD, BD, BD, BD, BD, BD, BD, BD, BD, BD, BD, BD, BD, __, __, __,
/* 21 */ __, __, __, __, BD, BD, BD, BD, BD, BD, BD, BD, BD, BD, BD, BD, BD, BD, BD, BD, __, __, __, __,
/* 22 */ __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __,
/* 23 */ __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __,
};

#undef BG
#undef BD
#undef GR
#undef G2

/* =========================================================================
 * ICON 9: icon_calculator — Light teal body, dark display, button grid
 * ========================================================================= */
#define C1  0xFF55BBCC  /* body teal */
#define C2  0xFF44AABB  /* body darker teal */
#define C3  0xFF338899  /* body shadow */
#define OL  0xFF225566  /* outline */
#define DP  0xFF1A2233  /* display dark */
#define BN  0xFFEEEEEE  /* button light */
#define B2  0xFFCCCCCC  /* button shadow */

const uint32_t icon_calculator[576] = {
/*  0 */ __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __,
/*  1 */ __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __,
/*  2 */ __, __, __, __, __, OL, OL, OL, OL, OL, OL, OL, OL, OL, OL, OL, OL, OL, OL, __, __, __, __, __,
/*  3 */ __, __, __, __, __, OL, C1, C1, C1, C1, C1, C1, C1, C1, C1, C1, C1, C1, OL, __, __, __, __, __,
/*  4 */ __, __, __, __, __, OL, C1, OL, OL, OL, OL, OL, OL, OL, OL, OL, OL, C1, OL, __, __, __, __, __,
/*  5 */ __, __, __, __, __, OL, C1, OL, DP, DP, DP, DP, DP, DP, DP, DP, OL, C1, OL, __, __, __, __, __,
/*  6 */ __, __, __, __, __, OL, C1, OL, DP, DP, DP, DP, DP, DP, DP, DP, OL, C1, OL, __, __, __, __, __,
/*  7 */ __, __, __, __, __, OL, C1, OL, DP, DP, DP, DP, DP, DP, DP, DP, OL, C1, OL, __, __, __, __, __,
/*  8 */ __, __, __, __, __, OL, C1, OL, OL, OL, OL, OL, OL, OL, OL, OL, OL, C1, OL, __, __, __, __, __,
/*  9 */ __, __, __, __, __, OL, C1, C1, C1, C1, C1, C1, C1, C1, C1, C1, C1, C1, OL, __, __, __, __, __,
/* 10 */ __, __, __, __, __, OL, C1, C1, BN, BN, C1, BN, BN, C1, BN, BN, C1, C1, OL, __, __, __, __, __,
/* 11 */ __, __, __, __, __, OL, C1, C1, BN, BN, C1, BN, BN, C1, BN, BN, C1, C1, OL, __, __, __, __, __,
/* 12 */ __, __, __, __, __, OL, C2, C1, C1, C1, C1, C1, C1, C1, C1, C1, C1, C1, OL, __, __, __, __, __,
/* 13 */ __, __, __, __, __, OL, C2, C1, BN, BN, C1, BN, BN, C1, BN, BN, C1, C1, OL, __, __, __, __, __,
/* 14 */ __, __, __, __, __, OL, C2, C1, BN, BN, C1, BN, BN, C1, BN, BN, C1, C1, OL, __, __, __, __, __,
/* 15 */ __, __, __, __, __, OL, C2, C1, C1, C1, C1, C1, C1, C1, C1, C1, C1, C2, OL, __, __, __, __, __,
/* 16 */ __, __, __, __, __, OL, C2, C1, BN, BN, C1, BN, BN, C1, BN, BN, C1, C2, OL, __, __, __, __, __,
/* 17 */ __, __, __, __, __, OL, C2, C1, BN, BN, C1, BN, BN, C1, BN, BN, C1, C2, OL, __, __, __, __, __,
/* 18 */ __, __, __, __, __, OL, C3, C2, C1, C1, C1, C1, C1, C1, C1, C1, C2, C3, OL, __, __, __, __, __,
/* 19 */ __, __, __, __, __, OL, C3, C2, BN, BN, C2, BN, BN, C2, BN, BN, C2, C3, OL, __, __, __, __, __,
/* 20 */ __, __, __, __, __, OL, C3, C2, BN, BN, C2, BN, BN, C2, BN, BN, C2, C3, OL, __, __, __, __, __,
/* 21 */ __, __, __, __, __, OL, C3, C3, C3, C3, C3, C3, C3, C3, C3, C3, C3, C3, OL, __, __, __, __, __,
/* 22 */ __, __, __, __, __, OL, OL, OL, OL, OL, OL, OL, OL, OL, OL, OL, OL, OL, OL, __, __, __, __, __,
/* 23 */ __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __,
};

#undef C1
#undef C2
#undef C3
#undef OL
#undef DP
#undef BN
#undef B2

/* =========================================================================
 * ICON 10: icon_music — Double eighth note (♫) in purple/pink
 * ========================================================================= */
#define M1  0xFFCC44DD  /* note magenta/purple */
#define M2  0xFFAA33BB  /* note darker */
#define M3  0xFF882299  /* note darkest */
#define OL  0xFF551177  /* outline */

const uint32_t icon_music[576] = {
/*  0 */ __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __,
/*  1 */ __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __,
/*  2 */ __, __, __, __, __, __, __, __, OL, OL, OL, OL, OL, OL, OL, OL, OL, OL, __, __, __, __, __, __,
/*  3 */ __, __, __, __, __, __, __, __, OL, M1, M1, M1, M1, M1, M1, M1, M1, OL, __, __, __, __, __, __,
/*  4 */ __, __, __, __, __, __, __, __, OL, M1, M1, M1, M1, M1, M1, M1, M1, OL, __, __, __, __, __, __,
/*  5 */ __, __, __, __, __, __, __, __, OL, OL, OL, OL, OL, OL, OL, OL, OL, OL, __, __, __, __, __, __,
/*  6 */ __, __, __, __, __, __, __, __, OL, M2, OL, __, __, __, __, OL, M2, OL, __, __, __, __, __, __,
/*  7 */ __, __, __, __, __, __, __, __, OL, M2, OL, __, __, __, __, OL, M2, OL, __, __, __, __, __, __,
/*  8 */ __, __, __, __, __, __, __, __, OL, M2, OL, __, __, __, __, OL, M2, OL, __, __, __, __, __, __,
/*  9 */ __, __, __, __, __, __, __, __, OL, M2, OL, __, __, __, __, OL, M2, OL, __, __, __, __, __, __,
/* 10 */ __, __, __, __, __, __, __, __, OL, M2, OL, __, __, __, __, OL, M2, OL, __, __, __, __, __, __,
/* 11 */ __, __, __, __, __, __, __, __, OL, M2, OL, __, __, __, __, OL, M2, OL, __, __, __, __, __, __,
/* 12 */ __, __, __, __, __, __, __, __, OL, M2, OL, __, __, __, __, OL, M2, OL, __, __, __, __, __, __,
/* 13 */ __, __, __, __, __, __, __, __, OL, M2, OL, __, __, __, __, OL, M2, OL, __, __, __, __, __, __,
/* 14 */ __, __, __, __, __, __, __, __, OL, M2, OL, __, __, __, __, OL, M2, OL, __, __, __, __, __, __,
/* 15 */ __, __, __, __, __, __, __, __, OL, M2, OL, __, __, __, __, OL, M2, OL, __, __, __, __, __, __,
/* 16 */ __, __, __, __, __, __, OL, OL, OL, M2, OL, __, __, OL, OL, OL, M2, OL, __, __, __, __, __, __,
/* 17 */ __, __, __, __, __, OL, M1, M1, M2, M2, OL, __, OL, M1, M1, M2, M2, OL, __, __, __, __, __, __,
/* 18 */ __, __, __, __, OL, M1, M1, M1, M2, M3, OL, __, OL, M1, M1, M1, M3, OL, __, __, __, __, __, __,
/* 19 */ __, __, __, __, OL, M1, M2, M2, M3, M3, OL, __, OL, M2, M2, M3, M3, OL, __, __, __, __, __, __,
/* 20 */ __, __, __, __, __, OL, OL, OL, OL, OL, __, __, __, OL, OL, OL, OL, __, __, __, __, __, __, __,
/* 21 */ __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __,
/* 22 */ __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __,
/* 23 */ __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __,
};

#undef M1
#undef M2
#undef M3
#undef OL

/* =========================================================================
 * ICON 11: icon_doom — Red/crimson pixel skull with glowing eyes
 * ========================================================================= */
#define R1  0xFFCC2222  /* skull red bright */
#define R2  0xFFAA1111  /* skull red mid */
#define R3  0xFF880000  /* skull red dark */
#define R4  0xFFEE4444  /* skull highlight */
#define EY  0xFFFFFF00  /* eye glow yellow */
#define E2  0xFFFF8800  /* eye glow orange */
#define OL  0xFF440000  /* outline dark crimson */
#define TH  0xFFDDDDDD  /* teeth white */

const uint32_t icon_doom[576] = {
/*  0 */ __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __,
/*  1 */ __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __,
/*  2 */ __, __, __, __, __, __, __, OL, OL, OL, OL, OL, OL, OL, OL, OL, OL, __, __, __, __, __, __, __,
/*  3 */ __, __, __, __, __, __, OL, R4, R4, R1, R1, R1, R1, R1, R1, R4, R4, OL, __, __, __, __, __, __,
/*  4 */ __, __, __, __, __, OL, R4, R1, R1, R1, R1, R1, R1, R1, R1, R1, R1, R4, OL, __, __, __, __, __,
/*  5 */ __, __, __, __, OL, R4, R1, R1, R1, R1, R1, R1, R1, R1, R1, R1, R1, R1, R4, OL, __, __, __, __,
/*  6 */ __, __, __, __, OL, R1, R1, R1, R1, R1, R1, R1, R1, R1, R1, R1, R1, R1, R1, OL, __, __, __, __,
/*  7 */ __, __, __, __, OL, R1, R1, R2, R2, R2, R1, R1, R1, R2, R2, R2, R1, R1, R1, OL, __, __, __, __,
/*  8 */ __, __, __, __, OL, R1, R1, R2, EY, EY, R2, R1, R2, EY, EY, R2, R1, R1, R1, OL, __, __, __, __,
/*  9 */ __, __, __, __, OL, R1, R1, R2, EY, EY, R2, R1, R2, EY, EY, R2, R1, R1, R1, OL, __, __, __, __,
/* 10 */ __, __, __, __, OL, R2, R1, R2, E2, E2, R2, R1, R2, E2, E2, R2, R1, R1, R2, OL, __, __, __, __,
/* 11 */ __, __, __, __, OL, R2, R1, R1, R2, R2, R1, R1, R1, R2, R2, R1, R1, R1, R2, OL, __, __, __, __,
/* 12 */ __, __, __, __, OL, R2, R2, R1, R1, R1, R1, R2, R1, R1, R1, R1, R1, R2, R2, OL, __, __, __, __,
/* 13 */ __, __, __, __, OL, R2, R2, R1, R1, R1, R1, R3, R1, R1, R1, R1, R1, R2, R2, OL, __, __, __, __,
/* 14 */ __, __, __, __, __, OL, R2, R2, R1, R1, R3, R3, R3, R1, R1, R2, R2, OL, __, __, __, __, __, __,
/* 15 */ __, __, __, __, __, OL, R3, R2, R2, R2, R3, R3, R3, R2, R2, R2, R3, OL, __, __, __, __, __, __,
/* 16 */ __, __, __, __, __, OL, OL, OL, OL, OL, OL, OL, OL, OL, OL, OL, OL, OL, __, __, __, __, __, __,
/* 17 */ __, __, __, __, __, OL, TH, OL, TH, OL, TH, OL, TH, OL, TH, OL, TH, OL, __, __, __, __, __, __,
/* 18 */ __, __, __, __, __, OL, TH, OL, TH, OL, TH, OL, TH, OL, TH, OL, TH, OL, __, __, __, __, __, __,
/* 19 */ __, __, __, __, __, __, OL, OL, OL, OL, OL, OL, OL, OL, OL, OL, OL, __, __, __, __, __, __, __,
/* 20 */ __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __,
/* 21 */ __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __,
/* 22 */ __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __,
/* 23 */ __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __,
};

#undef R1
#undef R2
#undef R3
#undef R4
#undef EY
#undef E2
#undef OL
#undef TH

/* =========================================================================
 * ICON 12: icon_app_generic — Rounded square gradient blue with white star
 * ========================================================================= */
#define B1  0xFF4488EE  /* blue bright */
#define B2  0xFF3377DD  /* blue mid */
#define B3  0xFF2266CC  /* blue dark */
#define B4  0xFF1155BB  /* blue darkest */
#define B5  0xFF5599FF  /* blue highlight */
#define OL  0xFF103060  /* outline navy */
#define ST  0xFFFFFFFF  /* star white */
#define SA  0x80FFFFFF  /* star semi-transparent edge */

const uint32_t icon_app_generic[576] = {
/*  0 */ __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __,
/*  1 */ __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __,
/*  2 */ __, __, __, __, __, OL, OL, OL, OL, OL, OL, OL, OL, OL, OL, OL, OL, OL, OL, __, __, __, __, __,
/*  3 */ __, __, __, __, OL, OL, B5, B5, B5, B1, B1, B1, B1, B1, B1, B5, B5, B5, OL, OL, __, __, __, __,
/*  4 */ __, __, __, OL, OL, B5, B1, B1, B1, B1, B1, B1, B1, B1, B1, B1, B1, B1, B5, OL, OL, __, __, __,
/*  5 */ __, __, __, OL, B5, B1, B1, B1, B1, B1, B1, B1, B1, B1, B1, B1, B1, B1, B1, B5, OL, __, __, __,
/*  6 */ __, __, __, OL, B1, B1, B1, B1, B1, B1, B1, SA, B1, B1, B1, B1, B1, B1, B1, B1, OL, __, __, __,
/*  7 */ __, __, __, OL, B1, B1, B1, B1, B1, B1, SA, ST, SA, B1, B1, B1, B1, B1, B1, B1, OL, __, __, __,
/*  8 */ __, __, __, OL, B1, B1, B1, B1, B1, SA, ST, ST, ST, SA, B1, B1, B1, B1, B1, B2, OL, __, __, __,
/*  9 */ __, __, __, OL, B1, B1, B1, B1, SA, ST, ST, ST, ST, ST, SA, B1, B1, B1, B1, B2, OL, __, __, __,
/* 10 */ __, __, __, OL, B1, B1, SA, SA, ST, ST, ST, ST, ST, ST, ST, SA, SA, B1, B1, B2, OL, __, __, __,
/* 11 */ __, __, __, OL, B2, B1, B1, B1, SA, ST, ST, ST, ST, ST, SA, B1, B1, B1, B2, B3, OL, __, __, __,
/* 12 */ __, __, __, OL, B2, B1, B1, B1, B1, SA, ST, ST, ST, SA, B1, B1, B1, B1, B2, B3, OL, __, __, __,
/* 13 */ __, __, __, OL, B2, B1, B1, B1, SA, ST, ST, ST, ST, ST, SA, B1, B1, B1, B2, B3, OL, __, __, __,
/* 14 */ __, __, __, OL, B2, B2, B1, SA, ST, ST, SA, B2, SA, ST, ST, SA, B1, B2, B3, B3, OL, __, __, __,
/* 15 */ __, __, __, OL, B2, B2, SA, ST, ST, SA, B2, B2, B2, SA, ST, ST, SA, B2, B3, B3, OL, __, __, __,
/* 16 */ __, __, __, OL, B3, SA, ST, ST, SA, B2, B2, B2, B2, B2, SA, ST, ST, SA, B3, B3, OL, __, __, __,
/* 17 */ __, __, __, OL, B3, ST, ST, SA, B3, B3, B3, B3, B3, B3, B3, SA, ST, ST, B3, B4, OL, __, __, __,
/* 18 */ __, __, __, OL, B3, B3, B3, B3, B3, B3, B3, B3, B3, B3, B3, B3, B3, B3, B4, B4, OL, __, __, __,
/* 19 */ __, __, __, OL, B4, B3, B3, B3, B3, B3, B3, B3, B3, B3, B3, B3, B3, B3, B4, B4, OL, __, __, __,
/* 20 */ __, __, __, OL, OL, B4, B4, B4, B4, B4, B4, B4, B4, B4, B4, B4, B4, B4, B4, OL, OL, __, __, __,
/* 21 */ __, __, __, __, OL, OL, OL, OL, OL, OL, OL, OL, OL, OL, OL, OL, OL, OL, OL, OL, __, __, __, __,
/* 22 */ __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __,
/* 23 */ __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __, __,
};

#undef B1
#undef B2
#undef B3
#undef B4
#undef B5
#undef OL
#undef ST
#undef SA

/* Clean up global macros */
#undef __
#undef BK
#undef WH
