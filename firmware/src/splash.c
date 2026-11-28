/* SPDX-License-Identifier: GPL-3.0-only */
/* Monkey Jedi boot splash (replaces the SLOOP logo): a four-frame fighter idle animation and an
 * arcade title (tools/gen_monkey_logo.py -> monkey_logo.h: 16 colours, RLE runs of
 * (run - 1) << 4 | colour), drawn scaled into the canvas in bands of at most 120 rows. */
#ifndef UI_SMALL                 /* (2.7) compiled for size: not the audio path (gfx.c UI_SMALL); the host tests: nothing */
#define UI_SMALL
#endif
#ifndef FELUCCA_LOGO_TEXT       /* (2.7) 1: the boot logo as text (less flash: tools/build.py builds so by itself
                                 * when the flash is full) */
#define FELUCCA_LOGO_TEXT 0
#endif
#define SPLASH_FRAME_MS 150u

#if FELUCCA_LOGO_TEXT
UI_SMALL static void splash_art(void)
{
    cv_begin(240, 32, C_BLACK);
    cv_text(120 - text_w(&FONT_L, "MONKEY JEDI") / 2, 0, &FONT_L, "MONKEY JEDI", C_WHITE);
    cv_blit(0, 90);
}
UI_SMALL static void splash_frame(uint32_t f) { (void)f; }
#define SPLASH_CREDIT_Y 202u
#else
#include "monkey_logo.h"
/* an RLE image (w x h, colour 0 = the black background) drawn k times as big at (x, y) */
UI_SMALL static void splash_rle(const uint8_t *rle, uint32_t n, uint32_t w, uint32_t h, uint32_t k, uint32_t x,
                                uint32_t y)
{
    uint32_t sw = w * k, band = 120u / k * k, r0;
    for (r0 = 0; r0 < h * k; r0 += band) {
        uint32_t rows = h * k - r0 > band ? band : h * k - r0;
        uint32_t lo = r0 / k * w, hi = (r0 + rows) / k * w, pos = 0, i;
        cv_begin(sw, rows, C_BLACK);
        for (i = 0; i < n && pos < hi; i++) {
            uint32_t run = (rle[i] >> 4) + 1u, c = rle[i] & 15u, p, a, b;
            if (c && pos + run > lo) {
                uint16_t v = swap16(MJ_PAL[c]);
                for (p = pos < lo ? lo : pos; p < pos + run && p < hi; p++) {
                    uint16_t *d = &cv_px[((p - lo) / w * k) * sw + (p % w) * k];
                    for (b = 0; b < k; b++)
                        for (a = 0; a < k; a++)
                            d[b * sw + a] = v;
                }
            }
            pos += run;
        }
        cv_blit(x, y + r0);
    }
}
UI_SMALL static void splash_frame(uint32_t f)
{
    f %= MJ_FRAMES;
    splash_rle(MJ_RLE + MJ_OFF[f], MJ_OFF[f + 1] - MJ_OFF[f], MJ_W, MJ_H, MJ_K, (240u - MJ_W * MJ_K) / 2u, MJ_Y);
}
UI_SMALL static void splash_art(void)
{
    splash_frame(0);
    splash_rle(MJ_T_RLE, sizeof MJ_T_RLE, MJ_T_W, MJ_T_H, MJ_T_K, (240u - MJ_T_W * MJ_T_K) / 2u, MJ_T_Y);
}
#define SPLASH_CREDIT_Y MJ_CREDIT_Y
#endif

/* the boot screen: the art, then where it comes from ("based on SLOOP 2.8.5") */
UI_SMALL static void sloop_splash(void)
{
    static const char BASED[] = "based on ";
    int32_t w = text_w(&FONT_S, BASED) + text_w(&FONT_S, FELUCCA_VERSION), x;
    lcd_fill(0, 0, 240, 240, C_BLACK);
    splash_art();
    cv_begin(240, 18, C_BLACK);
    x = cv_text(120 - w / 2, 0, &FONT_S, BASED, RGB(96, 96, 104));
    cv_text(x, 0, &FONT_S, FELUCCA_VERSION, RGB(140, 140, 150));
    cv_blit(0, SPLASH_CREDIT_Y);
}

/* the logo's moment at power-on (main.c): the idle animation plays instead of a plain wait */
__attribute__((unused)) UI_SMALL static void sloop_splash_play(uint32_t ms)
{
    uint32_t t, f = 0;
    for (t = 0; t < ms; t += SPLASH_FRAME_MS) {
        splash_frame(++f);
        fm1_delay_ms(SPLASH_FRAME_MS);
    }
}
