# SLOOP + the dojo fighter

[SLOOP](https://github.com/isod89/sloop-fm1) 2.8.5 for the M-VAVE FM-1, with a new boot screen and a hidden
fighting game. Everything else is SLOOP as released.

![Boot screen](docs/fighter/boot.png)

![Select, fight, jump, win](docs/fighter/screens.png)

![Stages: dojo, sunset beach, night rooftop, jungle, desert](docs/fighter/stages.png)

![Specials: crescent, flash step](docs/fighter/specials.png)

## Install

1. **Back up** your projects, presets and samples.
2. In **Chrome or Edge**, open **https://boysclubcabo-prog.github.io/monkey-jedisloop-fm1/**
3. Plug in the FM-1, press **Install**, keep it plugged in until it restarts.

Rescue: hold **OCT−** while switching on. Back to stock: M-VAVE's **M-UPGRADE**.

## The game

**Hold GLO + SAVE for 1 second.** Your music keeps playing; the keys stop playing notes while you fight
(set the volume first: the master knob is not read during the game).

| | |
|---|---|
| F3 / G3 (or OCT− / OCT+) | move left / right |
| A3 (hold) | block (blocked hits do a little damage) |
| F5 (the highest F) | jump (~56 px, 0.7 s: up fast, down faster; move and attack in the air; jump over the other fighter) |
| G5 (the highest key, or PLAY) | sword attack |
| F#5 (the highest black key) | special move, when the blue meter is full |
| HOME | quit back to SLOOP |

Pick **MARTIAL HERO** or **SAMURAI** (F3 / G3; **A3** sets the CPU: EASY, NORMAL, HARD; **B3** turns the music FX on or off; then G5), then a stage — **DOJO**, **SUNSET BEACH**, **NIGHT ROOFTOP**, **JUNGLE** or
**DESERT** (F3 / G3, then G5). The CPU plays the other fighter. **Best of 3 rounds**: health resets each round,
special meters carry over, the pips under VS count rounds won. G5 after a match plays again on the same stage.
Clean hits throw a spark and shake the arena (more for specials).

### Special moves

The blue meter under each health bar fills as you land hits (and a little when you take them). Full (white): press
**F#5**.

- **MARTIAL HERO: CRESCENT** — a huge crescent slash with long reach. Slow to start, heavy damage.
- **SAMURAI: FLASH STEP** — a dash straight through the other fighter, leaving afterimages, cutting on the way.

Blocking a special still costs some health. The CPU uses its special too.

### The music answers the fight

Your SLOOP song keeps playing, and the fight plays it through SLOOP's punch-in effects:

| In the fight | Your music |
|---|---|
| a clean hit | the reverb blooms for a moment (FREEZE) |
| a special | an echo, then a big reverb when it lands |
| a blocked hit | a crunch (CRUSH) |
| a swing | a stutter |
| a jump | a high-pass whoosh |
| a K.O. | a tape stop |
| FIGHT! | a rewind |

One at a time (the stronger event wins); walking plays nothing; HOME leaves no effect on. Want the music left alone?
Press **B3** on the character select screen: MUSIC FX OFF (B3 again turns it back on).

## Memory

To make room, SLOOP's built-in **STRGS** (strings) sample set was taken out (20 KB). Its slot stays, named
**EMPTY**, so the other sets (FLUTE, SCRCH, PERC, your user sets) keep their numbers and projects open as before.

## How it is built

- `firmware/src/game.c` — the game: select screen, fight, CPU, health bars, K.O.
- `firmware/src/game_gfx.c` — the five stages (drawn by code, no images) and the sprite drawing ; `firmware/src/splash.c` — the LOOP FIGHTER boot logo (`tools/gen_title.py`).
- `firmware/src/fighters_data.h` — the sprites, converted by `tools/gen_fighters.py` from the packs' sheets
  (~21 KB: 73 frames, 16 colours per fighter, RLE; drawn at 1.5x and 1.75x so both stand ~60 px tall). The original sheets are **not** in this repository
  (`assets/fighters-src/` is git-ignored): put them there to regenerate.
- 20 frames/s, only the fighters' band of the screen is redrawn; the health bars only when they change.

## Credits

- **Martial Hero 3** by LuizMelo — CC0 (public domain).
- **Samurai** asset pack — used under its licence (use and modify in a project; not resold or redistributed
  as an asset), credit appreciated. Only converted firmware data is included here.
- SLOOP by isod89, based on Felucca by Leo Kuroshita (Hügelton Instruments). GPL-3.0-only (`LICENSE`,
  `LICENSING.md`).
