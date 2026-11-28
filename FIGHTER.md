# SLOOP + the dojo fighter

[SLOOP](https://github.com/isod89/sloop-fm1) 2.8.5 for the M-VAVE FM-1, with a new boot screen and a hidden
fighting game. Everything else is SLOOP as released.

![Boot screen](docs/fighter/boot.png)

![Select, fight, K.O., win](docs/fighter/screens.png)

## Install

1. **Back up** your projects, presets and samples.
2. In **Chrome or Edge**, open **https://boysclubcabo-prog.github.io/monkey-jedisloop-fm1/**
3. Plug in the FM-1, press **Install**, keep it plugged in until it restarts.

Rescue: hold **OCT−** while switching on. Back to stock: M-VAVE's **M-UPGRADE**.

## The game

**Hold GLO + SAVE for 1 second.** The synth goes quiet and the keys stop playing notes while you fight.

| | |
|---|---|
| F3 / G3 (or OCT− / OCT+) | move left / right |
| A3 (hold) | block (blocked hits do a little damage) |
| C5 (or PLAY) | sword attack |
| HOME | quit back to SLOOP |

Pick **MARTIAL HERO** or **SAMURAI** (F3 / G3, then C5); the CPU plays the other one. Empty its health bar to win.

## How it is built

- `firmware/src/game.c` — the game: select screen, fight, CPU, health bars, K.O.
- `firmware/src/game_gfx.c` — the dojo (drawn by code, no image) and the sprite drawing (also used by the splash).
- `firmware/src/fighters_data.h` — the sprites, converted by `tools/gen_fighters.py` from the packs' sheets
  (~12 KB: 44 frames, 16 colours per fighter, RLE). The original sheets are **not** in this repository
  (`assets/fighters-src/` is git-ignored): put them there to regenerate.
- 20 frames/s, only the fighters' band of the screen is redrawn; the health bars only when they change.

## Credits

- **Martial Hero 3** by LuizMelo — CC0 (public domain).
- **Samurai** asset pack — used under its licence (use and modify in a project; not resold or redistributed
  as an asset), credit appreciated. Only converted firmware data is included here.
- SLOOP by isod89, based on Felucca by Leo Kuroshita (Hügelton Instruments). GPL-3.0-only (`LICENSE`,
  `LICENSING.md`).
