/* SPDX-License-Identifier: GPL-3.0-only */
/* The fighting game's graphics (game.c), also the boot splash's (splash.c): the dojo drawn by code, the fighters'
 * RLE sprites (fighters_data.h) drawn scaled and mirrored into one 240 x 124 arena band. */
#ifndef GAME_GFX_C
#define GAME_GFX_C
#include "fighters_data.h"


#define G_FRAME_MS 50u
#define G_BAND_Y 92u                         /* the arena band: rows 92 .. 215, the floor line at 206 */
#define G_BAND_H 124u
#define G_FLOOR 206
#define G_HP 100
enum { K_LEFT = 0, K_RIGHT = 2, K_BLOCK = 4, K_JUMP = 24, K_SPECIAL = 25, K_ATTACK = 26, K_FXTOG = 6 };
/* note keys: F3, G3, A3, F5, F#5, G5 */

typedef struct {
    int32_t x;                               /* the anchor (between the feet), screen pixels */
    int8_t dir;                              /* +1 faces right */
    uint8_t ch, anim, hit_done;
    int16_t hp;
    uint32_t t0;                             /* the anim's start (ms) */
    uint32_t flash;                          /* a blocked hit's spark, until (ms) */
    int32_t y, vy;                           /* height above the floor (a jump), its speed (px / frame) */
    int16_t meter;                           /* the special: 0 .. 100, full = ready */
    int16_t trail[3];                        /* the flash step's afterimages (x), newest first */
} gfighter_t;
#define G_SPECIAL_COST 100

/* a clean hit's spark (a starburst) and the arena's shake */
static struct { int32_t x, y; uint32_t t0, until; uint8_t big; } g_spark;
static uint32_t g_shake_until;
static uint8_t g_shake_amp;

static gfighter_t gf[2];
static uint32_t g_rng = 0x2545F491u;
static uint32_t g_rand(void) { g_rng ^= g_rng << 13; g_rng ^= g_rng >> 17; g_rng ^= g_rng << 5; return g_rng; }

/* ---- the dojo, drawn by code: a dark wood wall, a beam, lit paper screens, pillars, a plank floor */
static uint16_t dojo_px(uint32_t x, uint32_t y)
{
    uint32_t px;
    if (y >= 212u) {                                         /* floor: planks, lighter near the wall */
        uint32_t row = (y - 212u) / 7u;
        if ((y - 212u) % 7u == 0u)
            return RGB(70, 38, 22);
        if (((x + row * 53u) % 61u) == 0u)
            return RGB(78, 44, 26);
        return y < 222u ? RGB(150, 92, 52) : RGB(128, 76, 42);
    }
    if (y >= 204u)                                           /* baseboard */
        return y == 204u ? RGB(120, 70, 40) : RGB(48, 26, 16);
    if (y < 34u)                                             /* top wall, under the health bars */
        return RGB(30, 18, 14);
    if (y < 44u)                                             /* the beam */
        return y == 34u ? RGB(120, 72, 42) : y >= 42u ? RGB(40, 22, 14) : RGB(84, 50, 30);
    px = x % 80u;
    if (px < 8u)                                             /* pillars between the screens */
        return px == 7u ? RGB(70, 42, 26) : RGB(46, 28, 18);
    if (y < 48u || y > 198u || px < 11u || px > 76u)         /* the screens' wooden frames */
        return RGB(66, 40, 24);
    if ((y - 48u) % 15u == 0u || (px - 11u) % 13u == 0u)     /* shoji lattice */
        return RGB(92, 60, 36);
    return y < 120u ? RGB(196, 154, 96) : RGB(176, 134, 80); /* lantern-lit paper */
}

/* ---- sunset beach: a striped low sun, the sea with glints, a rock arch, sand */
static uint16_t beach_px(uint32_t x, uint32_t y)
{
    int32_t dx = (int32_t)x - 168, dy = (int32_t)y - 112;
    if (y >= 204u)                                           /* wet sand where they fight */
        return y == 204u ? RGB(250, 214, 150) : ((x * 7u + y * 3u) % 23u == 0u) ? RGB(176, 128, 82) : RGB(212, 164, 110);
    if (y >= 168u)                                           /* dry sand */
        return ((x * 5u + y * 11u) % 19u == 0u) ? RGB(214, 176, 120) : RGB(236, 200, 140);
    if (x >= 24u && x < 76u && y >= 92u && !(x >= 36u && x < 62u && y >= 120u)) {   /* the rock arch */
        int32_t ax = (int32_t)x - 50, ay = (int32_t)y - 92;
        if (ax * ax / 2 + ay * ay < 800 || y >= 104u)
            return x < 34u || (x >= 62u && x < 66u) ? RGB(60, 34, 40) : RGB(98, 56, 58);
    }
    if (y >= 124u)                                           /* the sea, glints under the sun */
        return ((y - 124u) % 6u == 0u && dx > -30 - (int32_t)(y - 124u) && dx < 30 + (int32_t)(y - 124u) &&
                ((x + y) % 9u) < 5u) ? RGB(255, 214, 120) : y < 140u ? RGB(54, 70, 128) : RGB(34, 48, 96);
    if (dx * dx + dy * dy < 30 * 30 && !(y > 104u && (y % 5u) < 2u))   /* the retro sun, striped */
        return y < 100u ? RGB(255, 232, 110) : RGB(255, 170, 70);
    return y < 50u ? RGB(70, 40, 110) : y < 80u ? RGB(150, 60, 120) : y < 104u ? RGB(236, 98, 90) : RGB(252, 150, 80);
}

/* ---- night rooftop: stars, a big moon, a skyline with lit windows, a concrete roof */
static uint16_t roof_px(uint32_t x, uint32_t y)
{
    int32_t dx = (int32_t)x - 56, dy = (int32_t)y - 70;
    uint32_t b = x / 20u, top = 104u + ((b * 37u + 11u) % 7u) * 9u;    /* each building's height */
    if (y >= 204u)                                           /* the roof */
        return y < 208u ? RGB(120, 120, 136) : ((x + y * 3u) % 17u == 0u) ? RGB(64, 64, 76) : RGB(84, 84, 98);
    if (y >= 192u)                                           /* the ledge */
        return y == 192u ? RGB(150, 150, 166) : RGB(58, 58, 70);
    if (y >= top) {                                          /* the skyline */
        uint32_t wx = x % 20u, wy = (y - top) % 10u;
        if (wx >= 4u && wx < 16u && (wx % 4u) < 2u && wy >= 3u && wy < 7u)
            return ((b * 13u + (y - top) / 10u * 7u + wx) % 5u) < 2u ? RGB(250, 210, 110) : RGB(40, 40, 66);
        return x % 20u == 0u ? RGB(20, 20, 34) : RGB(30, 30, 50);
    }
    if (dx * dx + dy * dy < 22 * 22)                         /* the moon, a crater or two */
        return ((dx - 6) * (dx - 6) + (dy + 4) * (dy + 4) < 25 || (dx + 7) * (dx + 7) + (dy - 6) * (dy - 6) < 16)
                   ? RGB(206, 206, 196) : RGB(238, 236, 220);
    if (((x * 73u + y * 151u) % 389u) == 0u)                 /* stars */
        return RGB(230, 230, 255);
    return y < 80u ? RGB(12, 14, 36) : RGB(24, 22, 56);
}

/* a triangle wave 0 .. p/2 (for dunes and canopies, no trig) */
static uint32_t g_tri(uint32_t x, uint32_t p) { uint32_t m = x % p; return m < p / 2u ? m : p - m; }

/* ---- jungle: a layered canopy, trunks, hanging vines, light shafts, a mossy floor */
static uint16_t jungle_px(uint32_t x, uint32_t y)
{
    uint32_t t = (x + 30u) % 70u;
    if (y >= 204u)                                           /* mossy dirt, grass on top */
        return y < 208u ? ((x % 5u) < 3u ? RGB(70, 140, 50) : RGB(50, 110, 40))
                        : ((x * 7u + y * 13u) % 17u == 0u) ? RGB(60, 40, 24) : RGB(92, 64, 36);
    if (t < 12u && y > 30u)                                  /* tree trunks */
        return t == 0u || t == 11u ? RGB(34, 22, 16) : (t < 4u) ? RGB(58, 40, 26) : RGB(80, 56, 34);
    if (y < 34u + g_tri(x * 3u, 46u) / 2u)                   /* the near canopy */
        return ((x + y) % 7u) < 2u ? RGB(30, 90, 40) : RGB(22, 66, 30);
    if ((x * 11u) % 37u == 0u && y < 120u + (x % 50u))      /* hanging vines */
        return (y % 9u) < 2u ? RGB(90, 170, 70) : RGB(46, 110, 40);
    if (((x + 240u - y / 2u) % 60u) < 8u && y < 180u)        /* light shafts */
        return RGB(116, 160, 92);
    if (y > 150u - g_tri(x * 2u, 64u) / 3u)                  /* undergrowth, then the deep green behind */
        return ((x * 3u + y) % 11u) < 3u ? RGB(48, 120, 52) : RGB(34, 96, 42);
    return y < 90u ? RGB(46, 92, 58) : RGB(58, 108, 64);
}

/* ---- desert: a hot sky, a high sun, mesas and cacti on the horizon, dunes, sand */
static uint16_t desert_px(uint32_t x, uint32_t y)
{
    int32_t dx = (int32_t)x - 186, dy = (int32_t)y - 64;
    uint32_t dune = 150u + g_tri(x + 40u, 160u) / 5u, far = 128u + g_tri(x * 2u + 17u, 150u) / 8u;
    if (y >= 204u)                                           /* the sand they stand on, wind ripples */
        return y == 204u ? RGB(250, 214, 140) : (((x + (y - 204u) * 6u) % 18u) < 2u) ? RGB(206, 150, 84)
                                                                                     : RGB(232, 180, 108);
    if (y >= dune)                                           /* the near dune, lit from the right */
        return ((x + 40u) % 160u) > 80u ? RGB(236, 186, 112) : RGB(214, 158, 92);
    if ((x >= 132u && x < 136u && y >= 118u) || (x >= 128u && x < 132u && y >= 124u && y < 130u) ||
        (x >= 136u && x < 140u && y >= 120u && y < 127u) || (x >= 128u && x < 130u && y >= 118u && y < 130u) ||
        (x >= 138u && x < 140u && y >= 114u && y < 127u))   /* a cactus */
        return RGB(56, 110, 60);
    if (y >= far)                                            /* the far dunes */
        return RGB(196, 136, 84);
    if ((x < 70u && y >= 104u && y >= 104u + (x < 14u ? 14u - x : 0u)) ||
        (x >= 200u && y >= 112u && y >= 112u + (x > 226u ? x - 226u : 0u)))   /* mesas */
        return (y % 6u) == 0u ? RGB(120, 60, 44) : RGB(150, 78, 54);
    if (dx * dx + dy * dy < 18 * 18)                         /* the sun, and its glow */
        return RGB(255, 246, 200);
    if (dx * dx + dy * dy < 26 * 26)
        return RGB(255, 214, 140);
    return y < 50u ? RGB(80, 150, 220) : y < 90u ? RGB(130, 186, 230) : RGB(232, 206, 170);
}

#define G_STAGES 5
static const char *const G_STAGE_NAME[G_STAGES] = {"DOJO", "SUNSET BEACH", "NIGHT ROOFTOP", "JUNGLE", "DESERT"};
static uint8_t g_stage;
static uint16_t stage_px(uint32_t x, uint32_t y)
{
    switch (g_stage) {
    case 1: return beach_px(x, y);
    case 2: return roof_px(x, y);
    case 3: return jungle_px(x, y);
    case 4: return desert_px(x, y);
    default: return dojo_px(x, y);
    }
}

/* the static parts: the stage once, then the bars and names */
static void g_dojo(uint32_t y0, uint32_t h)
{
    uint32_t y, x, n;
    for (; h; y0 += n, h -= n) {                             /* (the canvas holds 124 rows: in strips) */
        n = h > 120u ? 120u : h;
        cv_begin(240, n, 0);
        for (y = 0; y < n; y++)
            for (x = 0; x < 240u; x++)
                cv_px[y * 240u + x] = swap16(stage_px(x, y0 + y));
        cv_blit(0, y0);
    }
}

/* v pixels at the scale k4 (quarters), rounded down (also for negative v) */
static int32_t g_sc(int32_t v, int32_t k4) { return v >= 0 ? v * k4 / 4 : -((-v * k4 + 3) / 4); }

/* a sprite frame into the band, k4 / 4 times as big (nearest pixel), mirrored when facing left; tint 1: white (hit),
 * 2: a dim blue afterimage; at x (not the fighter's own x, for the afterimages) */
static void g_sprite_at(const gfighter_t *f, int32_t fx, uint32_t frame, int white)
{
    const gchar_t *c = &GCHAR[f->ch];
    const gfrm_t *fr = &GFRM[frame];
    const uint8_t *r = GDATA + fr->off;
    int32_t k4 = c->k4, w = fr->w, ws = g_sc(w, k4), pos = 0, i, x0, y0;
    y0 = G_FLOOR - f->y + g_sc(fr->oy, k4) - (int32_t)G_BAND_Y;
    x0 = f->dir > 0 ? fx + g_sc(fr->ox, k4) : fx - g_sc(fr->ox, k4) - ws;
    for (i = 0; i < fr->len; i++) {
        int32_t run = (r[i] >> 4) + 1, col = r[i] & 15, p;
        if (col) {
            uint16_t v = swap16(white == 1 ? 0xFFFFu : white == 2 ? (uint16_t)(((c->pal[col] >> 1) & 0x7BEFu) | 0x0010u)
                                                                    : c->pal[col]);
            for (p = pos; p < pos + run; p++) {
                int32_t sx = p % w, sy = p / w, xx, yy;
                int32_t a0 = sx * k4 / 4, a1 = (sx + 1) * k4 / 4, b0 = y0 + sy * k4 / 4, b1 = y0 + (sy + 1) * k4 / 4;
                if (f->dir < 0) {
                    int32_t t = ws - a1;
                    a1 = ws - a0;
                    a0 = t;
                }
                for (yy = b0 < 0 ? 0 : b0; yy < b1 && yy < (int32_t)G_BAND_H; yy++)
                    for (xx = x0 + a0; xx < x0 + a1; xx++)
                        if (xx >= 0 && xx < 240)
                            cv_px[yy * 240 + xx] = v;
            }
        }
        pos += run;
    }
}

static void g_sprite(const gfighter_t *f, uint32_t frame, int white) { g_sprite_at(f, f->x, frame, white); }

static uint32_t g_frame(const gfighter_t *f, uint32_t now)
{
    const ganim_t *a = &GCHAR[f->ch].anim[f->anim];
    uint32_t i = (now - f->t0) / a->ms;
    if (f->anim == GA_IDLE || f->anim == GA_WALK)
        i %= a->n;
    else if (i >= a->n)
        i = a->n - 1u;
    return a->first + i;
}

/* the arena band: the stage behind, both fighters, sparks; shaken left and right after a hit */
static void g_band(uint32_t now, int ko_blink)
{
    uint32_t y, x, i;
    int32_t o = now < g_shake_until ? (((now / 30u) & 1u) ? g_shake_amp : -(int32_t)g_shake_amp) : 0;
    cv_begin(240, G_BAND_H, 0);
    for (y = 0; y < G_BAND_H; y++)
        for (x = 0; x < 240u; x++) {
            int32_t sx = (int32_t)x + o;
            cv_px[y * 240u + x] = swap16(stage_px(sx < 0 ? 0u : sx > 239 ? 239u : (uint32_t)sx, G_BAND_Y + y));
        }
    for (i = 0; i < 2u; i++) {
        const gfighter_t *f = &gf[gf[1].anim == GA_SPECIAL ? 1u - i : i];   /* (a special on top) */
        uint32_t fr = g_frame(f, now);
        int white = f->anim == GA_HIT && now - f->t0 < 60u;
        if (f->anim == GA_KO && GCHAR[f->ch].anim[GA_KO].n == 1u && ko_blink && ((now - f->t0) / 120u) & 1u)
            continue;                                        /* (a KO without a fall: it blinks) */
        if (f->anim == GA_SPECIAL && f->ch == 1u) {          /* the flash step leaves afterimages */
            uint32_t g;
            for (g = 3; g-- > 0;)
                if (f->trail[g] != f->x)
                    g_sprite_at(f, f->trail[g] - o, fr, 2);
        }
        g_sprite_at(f, f->x - o, fr, white);
        if (now < f->flash) {                                /* a blocked hit: a small cross in front of the guard */
            int32_t sx = f->x - o + f->dir * 16, sy = G_FLOOR - f->y - 38 - (int32_t)G_BAND_Y, d;
            for (d = -6; d <= 6; d++) {
                if (sx + d >= 0 && sx + d < 240 && sy >= 0 && sy < (int32_t)G_BAND_H) cv_px[sy * 240 + sx + d] = 0xFFFFu;
                if (sy + d >= 0 && sy + d < (int32_t)G_BAND_H && sx >= 0 && sx < 240) cv_px[(sy + d) * 240 + sx] = 0xFFFFu;
            }
        }
    }
    if (now < g_spark.until) {                               /* a clean hit: an eight-point starburst that grows */
        static const int8_t DX[8] = {1, 1, 0, -1, -1, -1, 0, 1}, DY[8] = {0, 1, 1, 1, 0, -1, -1, -1};
        int32_t r = 4 + (int32_t)(now - g_spark.t0) / (g_spark.big ? 14 : 22), d, k;
        int32_t cx = g_spark.x - o, cy = g_spark.y - (int32_t)G_BAND_Y;
        for (k = 0; k < 8; k++)
            for (d = r / 3; d <= r - (k & 1) * r / 3; d++) {
                int32_t px = cx + DX[k] * d, py = cy + DY[k] * d;
                if (px >= 0 && px < 240 && py >= 0 && py < (int32_t)G_BAND_H)
                    cv_px[py * 240 + px] = swap16(d < r * 2 / 3 ? 0xFFFFu : RGB(255, 210, 60));
            }
    }
    cv_blit(0, G_BAND_Y);
}

/* a message over the wall, above the arena band (rows 44 .. 91) */
static void g_say(const char *a, const char *b)
{
    cv_begin(240, 48, RGB(30, 18, 14));
    cv_text(120 - text_w(&FONT_L, a) / 2, 0, &FONT_L, a, RGB(250, 200, 40));
    if (b)
        cv_text(120 - text_w(&FONT_S, b) / 2, 32, &FONT_S, b, RGB(240, 232, 210));
    cv_blit(0, 44);
}
static int32_t g_reach(const gfighter_t *f) { return GCHAR[f->ch].reach > 60 ? 60 : GCHAR[f->ch].reach; }

#endif
