/* SPDX-License-Identifier: GPL-3.0-only */
/* The hidden fighting game: hold GLO + SAVE for 1 s. Pick MARTIAL HERO or SAMURAI, fight the other one (the CPU)
 * on one of five stages (DOJO, SUNSET BEACH, NIGHT ROOFTOP, JUNGLE, DESERT), first to empty the other's health bar wins. HOME quits back to SLOOP. No sound effects.
 *
 * Keys (the lowest keys, and the highest):  F3 left   G3 right   A3 block   F5 jump   G5 attack   F#5 special
 * (when its meter is full: hits landed and taken fill it).  OCT- / OCT+ also move.
 * Best of 3 rounds; the CPU is EASY, NORMAL or HARD (A3 on the select screen); B3 there turns the music FX on / off. Clean hits spark and shake the arena.
 * Specials: MARTIAL HERO, CRESCENT CLEAVE (a long, slow, heavy crescent slash); SAMURAI, FLASH STEP (dashes through
 * the other fighter, leaving afterimages, and cuts on the way).
 *
 * Cheap on purpose: the dojo is drawn by code (no image), the sprites are RLE (fighters_data.h, ~12 KB), the screen
 * is redrawn only where the fighters are (one 240 x 124 band, 20 frames/s), the health bars only when they change.
 * The music keeps playing (the sequencer runs on); the keys play nothing while the game is open (seq.c
 * keyboard_block: game_on). */
#include "game_gfx.c"
static void g_set(gfighter_t *f, uint32_t anim, uint32_t now)
{
    if (f->anim != anim) {
        f->anim = (uint8_t)anim;
        f->t0 = now;
        f->hit_done = 0;
    }
}

static int g_busy(const gfighter_t *f, uint32_t now)
{
    const ganim_t *a = &GCHAR[f->ch].anim[f->anim];
    return (f->anim == GA_ATTACK || f->anim == GA_HIT || f->anim == GA_SPECIAL) && now - f->t0 < (uint32_t)a->n * a->ms;
}

static uint8_t g_wins[2];                   /* rounds won in this match */
static uint8_t g_diff = 1;                  /* the CPU: 0 EASY, 1 NORMAL, 2 HARD */
static const char *const G_DIFF_NAME[3] = {"CPU EASY", "CPU NORMAL", "CPU HARD"};
static uint8_t g_musfx = 1;                 /* 1: the fight plays SLOOP's punch-in effects on the music (B3 on the select screen) */

/* health bars: P1 left (drains to the left), CPU right; round wins as pips beside VS */
static void g_bars(void)
{
    uint32_t i, x, y;
    cv_begin(240, 32, 0);
    for (y = 0; y < 32u; y++)
        for (x = 0; x < 240u; x++)
            cv_px[y * 240u + x] = swap16(RGB(30, 18, 14));
    for (i = 0; i < 2u; i++) {
        int32_t hp = gf[i].hp < 0 ? 0 : gf[i].hp, w = hp * 100 / G_HP, bx = i ? 132 : 8;
        int32_t m = gf[i].meter;
        for (y = 2; y < 11u; y++)
            for (x = 0; x < 100u; x++) {
                int32_t filled = i ? (int32_t)x < w : (int32_t)x >= 100 - w;
                uint16_t c = (y == 2u || y == 10u || x == 0u || x == 99u) ? RGB(250, 230, 170)
                             : filled ? (hp > 30 ? RGB(250, 200, 40) : RGB(230, 60, 40)) : RGB(90, 20, 20);
                cv_px[y * 240u + bx + x] = swap16(c);
            }
        for (y = 12; y < 15u; y++)                           /* the special meter: blue, white when ready */
            for (x = 0; x < 100u; x++) {
                int32_t filled = i ? (int32_t)x < m : (int32_t)x >= 100 - m;
                cv_px[y * 240u + bx + x] = swap16(filled ? (m >= G_SPECIAL_COST ? RGB(240, 250, 255) : RGB(60, 150, 255))
                                                         : RGB(28, 32, 60));
            }
        cv_text(i ? 232 - text_w(&FONT_S, GCHAR[gf[i].ch].name) : 8, 16, &FONT_S, GCHAR[gf[i].ch].name,
                RGB(240, 232, 210));
    }
    cv_text(112, 0, &FONT_S, "VS", RGB(250, 200, 40));
    for (i = 0; i < 4u; i++) {                               /* pips: 2 per side, lit per round won */
        uint32_t side = i / 2u, n = i % 2u, px = side ? 123u + n * 7u : 112u - n * 7u;   /* under VS, between names */
        uint16_t c = g_wins[side] > n ? RGB(250, 200, 40) : RGB(70, 50, 40);
        for (y = 20; y < 25u; y++)
            for (x = 0; x < 5u; x++)
                cv_px[y * 240u + px + x] = swap16(c);
    }
    cv_blit(0, 0);
}

static void g_meter(gfighter_t *f, int32_t add)
{
    f->meter = (int16_t)(f->meter + add > G_SPECIAL_COST ? G_SPECIAL_COST : f->meter + add);
}

/* ---- the music answers the fight: SLOOP's punch-in effects on the mix (your song keeps playing underneath). One at a
 * time; a stronger event takes over a weaker one: KO 6, special landing 5, special 4, hit 3, block / round start 2,
 * swing / jump 1. Walking plays nothing (it would never stop). */
static struct { uint32_t until; uint8_t prio, on; } g_fxs;
static void g_fx(int32_t px, uint32_t ms, uint8_t prio, uint32_t now)
{
    if (!g_musfx || (g_fxs.on && now < g_fxs.until && prio < g_fxs.prio))
        return;
    punch.req = (int8_t)px;
    g_fxs.until = now + ms;
    g_fxs.prio = prio;
    g_fxs.on = 1;
}
static void g_fx_tick(uint32_t now)                         /* each frame: the effect lets go when its time is up */
{
    if (g_fxs.on && now >= g_fxs.until) {
        punch.req = -1;
        g_fxs.on = 0;
    }
}
static void g_fx_off(void)
{
    punch.req = -1;
    g_fxs.on = 0;
}

/* d takes a hit from a: blocked (from the front) only chips; a special hits harder */
static void g_hurt(gfighter_t *a, gfighter_t *d, int special, uint32_t now)
{
    if (d->anim == GA_BLOCK && d->dir == -a->dir) {          /* blocked: chip damage, a spark, a push */
        d->hp -= special ? 8 : 2;
        d->flash = now + 120u;
        d->x += a->dir * (special ? 14 : 6);
        g_fx(PX_CRUSH, 160u, 2, now);                        /* blocked: a crunch */
        g_meter(a, 4);
    } else {
        d->hp -= special ? 26 + (int16_t)(g_rand() % 6u) : 14 + (int16_t)(g_rand() % 5u);
        g_spark.x = d->x - a->dir * 6;                       /* the spark where it landed, the arena shakes */
        g_spark.y = G_FLOOR - d->y - 34;
        g_spark.t0 = now;
        g_spark.until = now + (special ? 260u : 160u);
        g_spark.big = (uint8_t)special;
        g_shake_until = now + (special ? 260u : 120u);
        g_shake_amp = special ? 4u : 2u;
        g_fx(PX_FREEZE, special ? 700u : 320u, special ? 5u : 3u, now);   /* a hit: the reverb blooms for a moment */
        d->x += a->dir * (special ? 24 : 12);
        g_set(d, GA_HIT, now);
        d->t0 = now;
        g_meter(a, special ? 0 : 20);
        g_meter(d, 14);
    }
    if (d->hp <= 0) {
        d->hp = 0;
        g_set(d, GA_KO, now);
        g_fx(PX_STOP, 1500u, 6, now);                        /* K.O.: the music grinds to a halt */
    }
}

/* one fighter's hit check: the attack on its hit frame; the crescent on its biggest frame; the flash step as it
 * passes through */
static void g_strike(gfighter_t *a, gfighter_t *d, uint32_t now)
{
    const gchar_t *c = &GCHAR[a->ch];
    int32_t dist = (d->x - a->x) * a->dir;
    int high = a->y - d->y > 36 || d->y - a->y > 36;
    if (a->hit_done || d->anim == GA_KO || high)
        return;
    if (a->anim == GA_ATTACK && (now - a->t0) / c->anim[GA_ATTACK].ms >= c->hitf) {
        a->hit_done = 1;
        if (dist > 0 && dist <= g_reach(a))
            g_hurt(a, d, 0, now);
    } else if (a->anim == GA_SPECIAL && a->ch == 0u && (now - a->t0) / c->anim[GA_SPECIAL].ms >= 4u) {
        a->hit_done = 1;                                     /* the crescent: its full reach */
        if (dist > 0 && dist <= c->sreach)
            g_hurt(a, d, 1, now);
    } else if (a->anim == GA_SPECIAL && a->ch == 1u && dist <= 0 && dist > -60) {
        a->hit_done = 1;                                     /* the flash step went through */
        g_hurt(a, d, 1, now);
    }
}

/* the CPU: walks in, attacks in range, sometimes blocks or steps back */
static void g_cpu(gfighter_t *me, const gfighter_t *you, uint32_t now, int *mv, int *blk, int *atk, int *jmp, int *sp)
{
    static const uint16_t WAIT[3] = {330, 180, 110}, JITTER[3] = {320, 220, 140};
    static const uint8_t BLOCK[3] = {20, 45, 70}, ATTACK[3] = {26, 40, 55}, SPECIAL[3] = {25, 50, 85};
    static uint32_t next, mode;
    int32_t dist = (you->x - me->x) * me->dir;
    if (now >= next) {
        uint32_t r = g_rand() % 100u;
        next = now + WAIT[g_diff] + g_rand() % JITTER[g_diff];
        if ((you->anim == GA_ATTACK || you->anim == GA_SPECIAL) && dist < 110 && r < BLOCK[g_diff])
            mode = 2;                                        /* block */
        else if (dist > g_reach(me) - 10)
            mode = r < 85u ? 1u : 0u;                        /* close in */
        else
            mode = r < ATTACK[g_diff] ? 3u : r < ATTACK[g_diff] + 15u ? 4u : r < ATTACK[g_diff] + 23u ? 5u : 0u;
                                                             /* attack, back off, jump, wait */
        if (you->y > 20 && r < 30u)
            mode = 5u;                                       /* jumps after you, now and then */
        if (me->meter >= G_SPECIAL_COST && dist > 0 && dist < (me->ch ? 150 : (int32_t)GCHAR[me->ch].sreach) && r < SPECIAL[g_diff])
            mode = 6u;                                       /* the special, when it would land */
    }
    *mv = mode == 1u ? me->dir : mode == 4u ? -me->dir : 0;
    *blk = mode == 2u;
    *atk = mode == 3u;
    *jmp = mode == 5u;
    *sp = mode == 6u;
    if (mode == 3u || mode == 5u || mode == 6u)
        mode = 0;
}

#define G_JUMP_V 14                          /* take-off speed (px / frame): ~56 px high, ~0.65 s in the air */
static void g_update(gfighter_t *f, int mv, int blk, int atk, int jmp, int sp, uint32_t now)
{
    if (f->anim == GA_SPECIAL && now - f->t0 < (uint32_t)GCHAR[f->ch].anim[GA_SPECIAL].n * GCHAR[f->ch].anim[GA_SPECIAL].ms) {
        if (f->ch == 1u && now - f->t0 < 350u) {             /* the flash step: a fast dash (~90 px), afterimages behind */
            f->trail[2] = f->trail[1];
            f->trail[1] = f->trail[0];
            f->trail[0] = (int16_t)f->x;
            f->x += f->dir * 13;
        } else if (f->ch == 0u && now - f->t0 < 300u) {      /* the cleave steps in */
            f->x += f->dir * 3;
        }
        return;
    }
    if (f->y > 0 || f->vy > 0) {                             /* in the air: gravity, a little steering */
        f->y += f->vy;
        f->vy -= f->vy > 0 ? 2 : 3;                          /* gravity: harder on the way down (no floating) */
        if (f->anim != GA_KO)
            f->x += mv * 4;
        if (f->y <= 0) {                                     /* landed */
            f->y = 0;
            f->vy = 0;
            if (f->anim == GA_JUMP || f->anim == GA_ATTACK)
                g_set(f, GA_IDLE, now);
        } else if (atk && f->anim == GA_JUMP) {              /* a jumping attack */
            g_set(f, GA_ATTACK, now);
            f->t0 = now;
            f->hit_done = 0;
            g_fx(PX_STUT, 120u, 1, now);                     /* a swing: a stutter */
        }
        return;
    }
    if (f->anim == GA_KO || g_busy(f, now))
        return;
    if (sp && f->meter >= G_SPECIAL_COST) {
        f->meter = 0;
        g_set(f, GA_SPECIAL, now);
        g_fx(PX_ECHO, 600u, 4, now);                         /* a special: echo, then a big reverb if it lands */
        f->t0 = now;
        f->hit_done = 0;
        f->trail[0] = f->trail[1] = f->trail[2] = (int16_t)f->x;
    } else if (jmp) {
        f->vy = G_JUMP_V;
        f->y = 1;
        g_set(f, GA_JUMP, now);
        g_fx(PX_HPF, 220u, 1, now);                          /* a jump: a whoosh up */
    } else if (atk) {
        g_set(f, GA_ATTACK, now);
        f->t0 = now;
        f->hit_done = 0;
        g_fx(PX_STUT, 120u, 1, now);                         /* a swing: a stutter */
    } else if (blk) {
        g_set(f, GA_BLOCK, now);
    } else if (mv) {
        f->x += mv * 6;
        g_set(f, GA_WALK, now);
    } else {
        g_set(f, GA_IDLE, now);
    }
}

/* the select screen: both fighters, OCT/F3/G3 to choose, G5 or PLAY to fight. Returns the player's fighter, -1 HOME */
/* the select screen's title: CHOOSE, the CPU's difficulty and whether the fight touches the music */
static void g_select_say(void)
{
    char line[24];
    const char *d = G_DIFF_NAME[g_diff], *f = g_musfx ? "   MUSIC FX ON" : "   MUSIC FX OFF";
    uint32_t n = 0;
    while (*d)
        line[n++] = *d++;
    while (*f)
        line[n++] = *f++;
    line[n] = 0;
    g_say("CHOOSE", line);
}

static int g_select(void)
{
    uint32_t sel = 0, now, last = 0, prev_keys = fm1_in.notes, hb = 1u << panel.btn[B_HOME];
    lcd_fill(0, 0, 240, 240, RGB(30, 18, 14));
    g_dojo(G_BAND_Y, 240u - G_BAND_Y);
    g_select_say();
    gf[0] = (gfighter_t){70, 1, 0, GA_IDLE, 0, G_HP, 0, 0};
    gf[1] = (gfighter_t){170, -1, 1, GA_IDLE, 0, G_HP, 0, 0};
    for (;;) {
        uint32_t keys, edge, ob = fm1_input_edges(0);
        fm1_wdt_feed();
        usb_retry(fm1_ms);
        now = fm1_ms;
        keys = fm1_in.notes;
        edge = keys & ~prev_keys;
        prev_keys = keys;
        if (ob & hb)
            return -1;
        if (edge & (1u << K_LEFT) || ob & (1u << panel.btn[B_OCTDN]))
            sel = 0;
        if (edge & (1u << K_RIGHT) || ob & (1u << panel.btn[B_OCTUP]))
            sel = 1;
        if (edge & (1u << K_ATTACK) || ob & (1u << panel.btn[B_PLAY]))
            return (int)sel;
        if (edge & (1u << K_BLOCK)) {                        /* A3: the CPU's difficulty */
            g_diff = (uint8_t)((g_diff + 1u) % 3u);
            g_select_say();
        }
        if (edge & (1u << K_FXTOG)) {                        /* B3: the music effects on / off */
            g_musfx ^= 1u;
            g_select_say();
        }
        if (now - last >= G_FRAME_MS) {
            uint32_t i, x;
            last = now;
            g_band(now, 0);
            cv_begin(240, 18, RGB(30, 18, 14));             /* the cursor under the chosen one */
            for (i = 0; i < 2u; i++)
                if (i == sel)
                    for (x = 0; x < 60u; x++)
                        cv_px[8u * 240u + 40u + i * 100u + x] = swap16(RGB(250, 200, 40));
            cv_text(sel ? 140 : 40, 0, &FONT_S, "P1", RGB(250, 200, 40));
            cv_text(184, 0, &FONT_S, "A3", RGB(150, 130, 110));
            cv_text(212, 0, &FONT_S, "B3", RGB(150, 130, 110));
            cv_blit(0, 216);
        }
    }
}

/* the stage select: the whole stage shown, F3 / G3 (OCT- / OCT+) to change, G5 or PLAY to fight. -1 HOME */
static int g_stage_select(void)
{
    uint32_t now, last = 0, prev_keys = fm1_in.notes, hb = 1u << panel.btn[B_HOME], shown = 0xFFu;
    for (;;) {
        uint32_t keys, edge, ob = fm1_input_edges(0);
        fm1_wdt_feed();
        usb_retry(fm1_ms);
        now = fm1_ms;
        keys = fm1_in.notes;
        edge = keys & ~prev_keys;
        prev_keys = keys;
        if (ob & hb)
            return -1;
        if (edge & (1u << K_LEFT) || ob & (1u << panel.btn[B_OCTDN]))
            g_stage = (uint8_t)((g_stage + G_STAGES - 1u) % G_STAGES);
        if (edge & (1u << K_RIGHT) || ob & (1u << panel.btn[B_OCTUP]))
            g_stage = (uint8_t)((g_stage + 1u) % G_STAGES);
        if (edge & (1u << K_ATTACK) || ob & (1u << panel.btn[B_PLAY]))
            return g_stage;
        if (g_stage != shown) {                              /* a new stage: draw it whole */
            shown = g_stage;
            g_dojo(0, 240);
            g_say(G_STAGE_NAME[g_stage], "F3 G3 STAGE   G5 FIGHT");
        }
        if (now - last >= G_FRAME_MS) {
            last = now;
            g_band(now, 0);
        }
    }
}

/* one round, the player as fighter p; the meters carry over. Returns 0 the player won it, 1 the CPU, 2 a double
 * K.O., -1 HOME */
static int g_round(uint32_t p, uint32_t round)
{
    uint32_t now = fm1_ms, last = 0, ko_t = 0, hb = 1u << panel.btn[B_HOME], acc = 0, say_t = 0, start = now;
    int16_t shown[4] = {-1, -1, -1, -1}, m0 = gf[0].meter, m1 = gf[1].meter;
    char title[8] = "ROUND 1";
    gf[0] = (gfighter_t){60, 1, (uint8_t)p, GA_IDLE, 0, G_HP, now, 0};
    gf[1] = (gfighter_t){180, -1, (uint8_t)(p ^ 1u), GA_IDLE, 0, G_HP, now, 0};
    gf[0].meter = round > 1u ? m0 : 0;
    gf[1].meter = round > 1u ? m1 : 0;
    g_spark.until = g_shake_until = 0;
    title[6] = (char)('0' + round);
    lcd_fill(0, 0, 240, 240, RGB(30, 18, 14));
    g_dojo(32, 240u - 32u);
    g_say(title, 0);
    for (;;) {
        uint32_t ob, keys = fm1_in.notes, btn = fm1_in.buttons;
        int mv, blk, atk, jmp, sp, cmv, cblk, catk, cjmp, csp, right, left;
        uint32_t nedge;
        fm1_wdt_feed();
        usb_retry(fm1_ms);
        now = fm1_ms;
        acc |= fm1_input_edges(0);
        if (acc & hb)
            return -1;
        if (now - last < G_FRAME_MS)
            continue;
        last = now;
        ob = acc;
        acc = 0;
        if (now - start < 1000u) {                           /* ROUND n, then FIGHT: nobody moves yet */
            g_fx_tick(now);
        g_band(now, 1);
            if (shown[0] < 0) {
                shown[0] = 0;
                g_bars();
            }
            continue;
        }
        if (!say_t && !ko_t && now - start < 1000u + G_FRAME_MS + 10u) {
            g_say("FIGHT", 0);
            g_fx(PX_RWD, 380u, 2, now);                      /* FIGHT: a rewind */
        }
        if (!ko_t && now - start > 1700u && now - start < 1700u + G_FRAME_MS + 10u)
            g_dojo(44, 48);                                  /* "FIGHT" goes */
        if (say_t && !ko_t && now - say_t > 800u) {          /* a special's name goes */
            say_t = 0;
            g_dojo(44, 48);
        }
        right = (keys >> K_RIGHT) & 1u || btn & (1u << panel.btn[B_OCTUP]);
        left = (keys >> K_LEFT) & 1u || btn & (1u << panel.btn[B_OCTDN]);
        mv = right - left;
        blk = (keys >> K_BLOCK) & 1u;
        nedge = fm1_input_note_edges();
        atk = (nedge >> K_ATTACK) & 1u || ob & (1u << panel.btn[B_PLAY]);
        jmp = (nedge >> K_JUMP) & 1u;
        sp = (nedge >> K_SPECIAL) & 1u;
        g_cpu(&gf[1], &gf[0], now, &cmv, &cblk, &catk, &cjmp, &csp);
        if (!ko_t) {
            uint32_t i;
            for (i = 0; i < 2u; i++) {                       /* a special starting: its name over the stage */
                int go = i ? csp : sp;
                if (go && gf[i].meter >= G_SPECIAL_COST && gf[i].anim != GA_KO && !g_busy(&gf[i], now) && gf[i].y == 0) {
                    g_say(gf[i].ch ? "FLASH STEP" : "CRESCENT", 0);
                    say_t = now;
                }
            }
            g_update(&gf[0], mv, blk, atk, jmp, sp, now);
            g_update(&gf[1], cmv, cblk, catk, cjmp, csp, now);
            g_strike(&gf[0], &gf[1], now);
            g_strike(&gf[1], &gf[0], now);
        } else {
            g_update(&gf[0], 0, 0, 0, 0, 0, now);
            g_update(&gf[1], 0, 0, 0, 0, 0, now);
        }
        {   /* face each other, stay apart and on screen */
            int32_t gap = gf[1].x - gf[0].x, i;
            if (gf[0].anim != GA_ATTACK && gf[1].anim != GA_ATTACK &&
                gf[0].anim != GA_SPECIAL && gf[1].anim != GA_SPECIAL) {   /* (not mid-swing) */
                gf[0].dir = gap >= 0 ? 1 : -1;
                gf[1].dir = (int8_t)-gf[0].dir;
            }
            if (gap < 26 && gap > -26 && gf[0].y < 12 && gf[1].y < 12 &&
                !(gf[0].anim == GA_SPECIAL && gf[0].ch == 1u) && !(gf[1].anim == GA_SPECIAL && gf[1].ch == 1u)) {
                int32_t push = (26 - (gap < 0 ? -gap : gap)) / 2 + 1;
                gf[0].x -= gf[0].dir * push;
                gf[1].x -= gf[1].dir * push;
            }
            for (i = 0; i < 2; i++)
                gf[i].x = gf[i].x < 24 ? 24 : gf[i].x > 216 ? 216 : gf[i].x;
        }
        if (gf[0].hp != shown[0] || gf[1].hp != shown[1] || gf[0].meter != shown[2] || gf[1].meter != shown[3]) {
            shown[0] = gf[0].hp;
            shown[1] = gf[1].hp;
            shown[2] = gf[0].meter;
            shown[3] = gf[1].meter;
            g_bars();
        }
        g_fx_tick(now);
        g_band(now, 1);
        if (!ko_t && (gf[0].anim == GA_KO || gf[1].anim == GA_KO)) {
            ko_t = now;
            g_say("K.O.", 0);
        }
        if (ko_t && now - ko_t > 1800u)                      /* the fall shown: the round is over */
            return gf[0].anim == GA_KO && gf[1].anim == GA_KO ? 2 : gf[1].anim == GA_KO ? 0 : 1;
    }
}

/* a match: best of 3 rounds. Returns 0 to play again, -1 HOME */
static int g_match(uint32_t p)
{
    uint32_t round = 1, now, last = 0, t0, prev_keys, hb = 1u << panel.btn[B_HOME];
    g_wins[0] = g_wins[1] = 0;
    gf[0].meter = gf[1].meter = 0;
    while (g_wins[0] < 2u && g_wins[1] < 2u) {
        int r = g_round(p, round);
        if (r < 0)
            return -1;
        if (r < 2)
            g_wins[r]++;
        round++;
    }
    g_bars();
    g_say(g_wins[0] == 2u ? "YOU WIN" : "YOU LOSE", "G5 AGAIN   HOME QUIT");
    t0 = fm1_ms;
    prev_keys = fm1_in.notes;
    fm1_input_edges(0);
    for (;;) {                                               /* the winner stands, the loser lies */
        uint32_t ob = fm1_input_edges(0), keys = fm1_in.notes, edge = keys & ~prev_keys;
        prev_keys = keys;
        fm1_wdt_feed();
        usb_retry(fm1_ms);
        now = fm1_ms;
        if (ob & hb)
            return -1;
        if (now - t0 > 500u && (edge & (1u << K_ATTACK) || ob & (1u << panel.btn[B_PLAY])))
            return 0;
        if (now - last >= G_FRAME_MS) {
            last = now;
            g_fx_tick(now);
        g_band(now, 1);
        }
    }
}

/* the game: the music plays on, the keys stop playing notes, the UI waits */
static void game_run(void)
{
    int p;
    game_on = 1;
    g_rng ^= fm1_ms * 2654435761u;
    fm1_input_edges(0);
    fm1_input_note_edges();
    while ((p = g_select()) >= 0 && g_stage_select() >= 0)
        while (g_match((uint32_t)p) == 0) {}
    g_fx_off();                                              /* no effect left on the music */
    game_on = 0;
    fm1_input_edges(0);
    fm1_input_note_edges();
    lcd_fill(0, 0, 240, 240, C_BLACK);
    ui.force = 1;
}

/* main loop: GLO + SAVE held 1 s opens the game */
static void game_poll(void)
{
    static uint32_t t0;
    uint32_t both = (1u << panel.btn[B_GLO]) | (1u << panel.btn[B_SAVE]);
    if ((fm1_in.buttons & both) != both) {
        t0 = fm1_ms;
        return;
    }
    if (fm1_ms - t0 >= 1000u) {
        game_run();
        t0 = fm1_ms;
    }
}
