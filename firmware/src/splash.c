/* SPDX-License-Identifier: GPL-3.0-only */
/* Boot splash: the LOOP FIGHTER logo (title_data.h, tools/gen_title.py), its 48 x 44 pixels drawn as 5 x 5 blocks
 * over an 80s sunset (hard colour bands, drawn by code), and where the firmware comes from ("based on SLOOP 2.8.5") under it. */
#ifndef UI_SMALL                 /* (2.7) compiled for size: not the audio path (gfx.c UI_SMALL); the host tests: nothing */
#define UI_SMALL
#endif
#include "title_data.h"
#define TITLE_K 5u               /* screen pixels per logo pixel: 48 x 5 = 240 */
#define TITLE_STRIP 110u         /* rows per canvas strip (the canvas holds 124 rows of 240) */
#define TITLE_BG RGB(14, 10, 30)  /* under the logo, behind the credit line */
#define TITLE_SKY_H 200u         /* the sunset's height: its bands, top (purple) to bottom (orange) */
static const uint16_t TITLE_SKY[] = {RGB(46, 16, 72), RGB(70, 20, 86), RGB(104, 26, 92), RGB(142, 36, 88),
                                     RGB(184, 56, 74), RGB(222, 92, 60), RGB(246, 140, 58)};

/* screen rows y0 .. y0 + n - 1 of the logo (the logo fills rows 0 .. TITLE_H * TITLE_K - 1) */
UI_SMALL static void title_strip(uint32_t y0, uint32_t n)
{
    uint32_t i, pos = 0, y;
    cv_begin(240, n, TITLE_BG);
    for (y = 0; y < n; y++) {
        uint32_t b = (y0 + y) * NELEM(TITLE_SKY) / TITLE_SKY_H, x;
        uint16_t v = swap16(TITLE_SKY[b < NELEM(TITLE_SKY) ? b : NELEM(TITLE_SKY) - 1u]);
        for (x = 0; x < 240u; x++)
            cv_px[y * 240u + x] = v;
    }
    for (i = 0; i < sizeof TITLE_RLE; i++) {
        uint32_t run = (TITLE_RLE[i] >> 4) + 1u, col = TITLE_RLE[i] & 15u, p;
        if (col) {
            uint16_t v = swap16(TITLE_PAL[col]);
            for (p = pos; p < pos + run; p++) {
                uint32_t x0 = (p % TITLE_W) * TITLE_K, sy = (p / TITLE_W) * TITLE_K, x;
                for (y = sy; y < sy + TITLE_K; y++)
                    if (y >= y0 && y < y0 + n)
                        for (x = x0; x < x0 + TITLE_K; x++)
                            cv_px[(y - y0) * 240u + x] = v;
            }
        }
        pos += run;
    }
    cv_blit(0, y0);
}

/* the boot screen: the logo, and "based on SLOOP 2.8.5" */
UI_SMALL static void sloop_splash(void)
{
    static const char BASED[] = "based on ";
    const uint32_t h = TITLE_H * TITLE_K;
    int32_t w = text_w(&FONT_S, BASED) + text_w(&FONT_S, FELUCCA_VERSION), x;
    uint32_t y;
    for (y = 0; y < h; y += TITLE_STRIP)
        title_strip(y, h - y < TITLE_STRIP ? h - y : TITLE_STRIP);
    cv_begin(240, 240 - h, TITLE_BG);
    x = cv_text(120 - w / 2, 2, &FONT_S, BASED, RGB(150, 140, 190));
    cv_text(x, 2, &FONT_S, FELUCCA_VERSION, RGB(220, 210, 255));
    cv_blit(0, h);
}

/* the logo's moment at power-on (main.c) */
__attribute__((unused)) UI_SMALL static void sloop_splash_play(uint32_t ms)
{
    fm1_delay_ms(ms);
}
