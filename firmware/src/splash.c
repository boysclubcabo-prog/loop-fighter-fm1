/* SPDX-License-Identifier: GPL-3.0-only */
/* Boot splash: the two fighters of the hidden game (game.c, fighters_data.h) face off in the dojo, breathing in
 * their stance, with VS between them. Uses the game's own sprites and dojo: no extra image. */
#ifndef UI_SMALL                 /* (2.7) compiled for size: not the audio path (gfx.c UI_SMALL); the host tests: nothing */
#define UI_SMALL
#endif
#include "game_gfx.c"
#define SPLASH_FRAME_MS 60u

UI_SMALL static void splash_frame(uint32_t now)
{
    g_band(now, 0);
}

/* the boot screen: the dojo, the fighters, VS, and where it comes from ("based on SLOOP 2.8.5") */
UI_SMALL static void sloop_splash(void)
{
    static const char BASED[] = "based on ";
    int32_t w = text_w(&FONT_S, BASED) + text_w(&FONT_S, FELUCCA_VERSION), x;
    gf[0] = (gfighter_t){62, 1, 0, GA_IDLE, 0, G_HP, 0, 0};
    gf[1] = (gfighter_t){178, -1, 1, GA_IDLE, 0, G_HP, 0, 0};
    g_dojo(0, 240);
    g_say("VS", 0);
    splash_frame(0);
    cv_begin(240, 18, RGB(70, 38, 22));
    x = cv_text(120 - w / 2, 0, &FONT_S, BASED, RGB(236, 200, 150));
    cv_text(x, 0, &FONT_S, FELUCCA_VERSION, RGB(255, 232, 190));
    cv_blit(0, 220);
}

/* the logo's moment at power-on (main.c): the fighters breathe instead of a plain wait */
__attribute__((unused)) UI_SMALL static void sloop_splash_play(uint32_t ms)
{
    uint32_t t;
    for (t = 0; t < ms; t += SPLASH_FRAME_MS) {
        splash_frame(t);
        fm1_delay_ms(SPLASH_FRAME_MS);
    }
}
