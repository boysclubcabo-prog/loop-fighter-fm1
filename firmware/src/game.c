/* SPDX-License-Identifier: GPL-3.0-only */
/* The hidden fighting game: hold GLO + SAVE for 1 s. Pick MARTIAL HERO or SAMURAI, fight the other one (the CPU)
 * in a dojo, first to empty the other's health bar wins. HOME quits back to SLOOP. No sound effects.
 *
 * Keys (the lowest white keys and C5):  F3 left   G3 right   A3 block   C5 attack.  OCT- / OCT+ also move.
 *
 * Cheap on purpose: the dojo is drawn by code (no image), the sprites are RLE (fighters_data.h, ~12 KB), the screen
 * is redrawn only where the fighters are (one 240 x 124 band, 20 frames/s), the health bars only when they change.
 * The synth keeps running but the keys play nothing while the game is open (seq.c keyboard_block: game_on). */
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
    return (f->anim == GA_ATTACK || f->anim == GA_HIT) && now - f->t0 < (uint32_t)a->n * a->ms;
}

/* health bars: P1 left (drains to the left), CPU right */
static void g_bars(void)
{
    uint32_t i, x, y;
    cv_begin(240, 30, 0);
    for (y = 0; y < 30u; y++)
        for (x = 0; x < 240u; x++)
            cv_px[y * 240u + x] = swap16(RGB(30, 18, 14));
    for (i = 0; i < 2u; i++) {
        int32_t hp = gf[i].hp < 0 ? 0 : gf[i].hp, w = hp * 100 / G_HP, bx = i ? 132 : 8;
        for (y = 4; y < 14u; y++)
            for (x = 0; x < 100u; x++) {
                int32_t filled = i ? (int32_t)x < w : (int32_t)x >= 100 - w;
                uint16_t c = (y == 4u || y == 13u || x == 0u || x == 99u) ? RGB(250, 230, 170)
                             : filled ? (hp > 30 ? RGB(250, 200, 40) : RGB(230, 60, 40)) : RGB(90, 20, 20);
                cv_px[y * 240u + bx + x] = swap16(c);
            }
        cv_text(i ? 232 - text_w(&FONT_S, GCHAR[gf[i].ch].name) : 8, 14, &FONT_S, GCHAR[gf[i].ch].name,
                RGB(240, 232, 210));
    }
    cv_text(112, 1, &FONT_S, "VS", RGB(250, 200, 40));
    cv_blit(0, 0);
}

/* one fighter's hit check, on its attack's hit frame */
static void g_strike(gfighter_t *a, gfighter_t *d, uint32_t now)
{
    const gchar_t *c = &GCHAR[a->ch];
    int32_t dist = (d->x - a->x) * a->dir, reach = g_reach(a);
    if (a->anim != GA_ATTACK || a->hit_done || (now - a->t0) / c->anim[GA_ATTACK].ms < c->hitf)
        return;
    a->hit_done = 1;
    if (dist <= 0 || dist > reach || d->anim == GA_KO)
        return;
    if (d->anim == GA_BLOCK && d->dir == -a->dir) {          /* blocked: chip damage, a spark, a push */
        d->hp -= 2;
        d->flash = now + 120u;
        d->x += a->dir * 6;
    } else {
        d->hp -= 14 + (int16_t)(g_rand() % 5u);
        d->x += a->dir * 14;
        g_set(d, GA_HIT, now);
        d->t0 = now;
    }
    if (d->hp <= 0) {
        d->hp = 0;
        g_set(d, GA_KO, now);
    }
}

/* the CPU: walks in, attacks in range, sometimes blocks or steps back */
static void g_cpu(gfighter_t *me, const gfighter_t *you, uint32_t now, int *mv, int *blk, int *atk)
{
    static uint32_t next, mode;
    int32_t dist = (you->x - me->x) * me->dir;
    if (now >= next) {
        uint32_t r = g_rand() % 100u;
        next = now + 180u + g_rand() % 220u;
        if (you->anim == GA_ATTACK && dist < 90 && r < 45u)
            mode = 2;                                        /* block */
        else if (dist > g_reach(me) - 10)
            mode = r < 85u ? 1u : 0u;                        /* close in */
        else
            mode = r < 40u ? 3u : r < 55u ? 4u : 0u;         /* attack, back off, wait */
    }
    *mv = mode == 1u ? me->dir : mode == 4u ? -me->dir : 0;
    *blk = mode == 2u;
    *atk = mode == 3u;
    if (mode == 3u)
        mode = 0;
}

static void g_update(gfighter_t *f, int mv, int blk, int atk, uint32_t now)
{
    if (f->anim == GA_KO || g_busy(f, now))
        return;
    if (atk) {
        g_set(f, GA_ATTACK, now);
        f->t0 = now;
        f->hit_done = 0;
    } else if (blk) {
        g_set(f, GA_BLOCK, now);
    } else if (mv) {
        f->x += mv * 4;
        g_set(f, GA_WALK, now);
    } else {
        g_set(f, GA_IDLE, now);
    }
}

/* the select screen: both fighters, OCT/F3/G3 to choose, C5 or PLAY to fight. Returns the player's fighter, -1 HOME */
static int g_select(void)
{
    uint32_t sel = 0, now, last = 0, prev_keys = fm1_in.notes, hb = 1u << panel.btn[B_HOME];
    lcd_fill(0, 0, 240, 240, RGB(30, 18, 14));
    g_dojo(G_BAND_Y, 240u - G_BAND_Y);
    g_say("CHOOSE", "F3 G3 MOVE  A3 BLOCK  C5 HIT");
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
            cv_blit(0, 216);
        }
    }
}

/* one fight, the player as fighter p. Returns 0 to fight again, -1 HOME */
static int g_fight(uint32_t p)
{
    uint32_t now = fm1_ms, last = 0, ko_t = 0, hb = 1u << panel.btn[B_HOME], acc = 0;
    int16_t shown[2] = {-1, -1};
    gf[0] = (gfighter_t){60, 1, (uint8_t)p, GA_IDLE, 0, G_HP, now, 0};
    gf[1] = (gfighter_t){180, -1, (uint8_t)(p ^ 1u), GA_IDLE, 0, G_HP, now, 0};
    lcd_fill(0, 0, 240, 240, RGB(30, 18, 14));
    g_dojo(30, 240u - 30u);
    g_say("FIGHT", 0);
    for (;;) {
        uint32_t ob, keys = fm1_in.notes, btn = fm1_in.buttons;
        int mv, blk, atk, cmv, cblk, catk, right, left;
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
        if (!ko_t && now - gf[0].t0 > 900u && now - gf[0].t0 < 900u + G_FRAME_MS + 10u)
            g_dojo(44, 48);                                  /* "FIGHT" goes */
        right = (keys >> K_RIGHT) & 1u || btn & (1u << panel.btn[B_OCTUP]);
        left = (keys >> K_LEFT) & 1u || btn & (1u << panel.btn[B_OCTDN]);
        mv = right - left;
        blk = (keys >> K_BLOCK) & 1u;
        atk = (fm1_input_note_edges() >> K_ATTACK) & 1u || ob & (1u << panel.btn[B_PLAY]);
        g_cpu(&gf[1], &gf[0], now, &cmv, &cblk, &catk);
        if (!ko_t) {
            g_update(&gf[0], mv, blk, atk, now);
            g_update(&gf[1], cmv, cblk, catk, now);
            g_strike(&gf[0], &gf[1], now);
            g_strike(&gf[1], &gf[0], now);
        }
        {   /* face each other, stay apart and on screen */
            int32_t gap = gf[1].x - gf[0].x, i;
            gf[0].dir = gap >= 0 ? 1 : -1;
            gf[1].dir = (int8_t)-gf[0].dir;
            if (gap < 34 && gap > -34) {
                int32_t push = (34 - (gap < 0 ? -gap : gap)) / 2 + 1;
                gf[0].x -= gf[0].dir * push;
                gf[1].x -= gf[1].dir * push;
            }
            for (i = 0; i < 2; i++)
                gf[i].x = gf[i].x < 24 ? 24 : gf[i].x > 216 ? 216 : gf[i].x;
        }
        if (gf[0].hp != shown[0] || gf[1].hp != shown[1]) {
            shown[0] = gf[0].hp;
            shown[1] = gf[1].hp;
            g_bars();
        }
        g_band(now, 1);
        if (!ko_t && (gf[0].anim == GA_KO || gf[1].anim == GA_KO)) {
            ko_t = now;
            g_say("K.O.", 0);
        }
        if (ko_t && now - ko_t > 1600u && now - ko_t < 1600u + G_FRAME_MS + 10u)
            g_say(gf[1].anim == GA_KO ? "YOU WIN" : "YOU LOSE", "C5 AGAIN   HOME QUIT");
        if (ko_t && now - ko_t > 1700u && (atk || ob & (1u << panel.btn[B_PLAY])))
            return 0;
    }
}

/* the game: the synth goes quiet, the keys stop playing, the UI waits */
static void game_run(void)
{
    int p;
    if (song.playing)
        seq_stop();
    panic_req = (1u << NTRK) - 1u;
    game_on = 1;
    g_rng ^= fm1_ms * 2654435761u;
    fm1_input_edges(0);
    fm1_input_note_edges();
    while ((p = g_select()) >= 0)
        while (g_fight((uint32_t)p) == 0) {}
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
