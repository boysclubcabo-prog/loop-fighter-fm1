# Monkey Jedi SLOOP

[SLOOP](https://github.com/isod89/sloop-fm1) 2.8.5 for the M-VAVE FM-1, with a custom boot screen: an original
16-bit fighter-style Monkey Jedi idle animation. Everything else is SLOOP as released.

![Boot screen](docs/monkey-jedi/monkey-jedi-boot.gif)

## Install

1. **Back up** your projects, presets and samples first.
2. Open the installer in **Chrome or Edge** (Safari has no Web MIDI):
   **https://boysclubcabo-prog.github.io/monkey-jedisloop-fm1/**
3. Plug in the FM-1, press **Install**, and keep it plugged in until it restarts.

To go back to stock, use M-VAVE's own updater (M-UPGRADE), as SLOOP's notes say.

## How it builds

Every push runs **Actions → Build firmware** on GitHub's Linux machines (no Mac or Windows tools needed).
Each run keeps a `monkey-jedi-firmware` download: the package (`felucca.fwsc`), the installer site, and
`splash.png`, the boot screen as the firmware itself draws it. Pushes to `main` also update the installer page.

## Changing the boot screen

The art is code: `tools/gen_monkey_logo.py` (needs Python with Pillow and numpy).

- `TITLE` is the text under the sprite (letters in its `FONT` table only).
- `PAL` holds the colours (16 at most, the first is the background). Try a different saber colour by
  changing `glow`, `glow_l` and `core`.
- `frame(t)` draws the sprite; `bob`, `sway`, `hum` and `hem` are the per-frame animation.

Preview without building:

```bash
python3 tools/gen_monkey_logo.py --preview docs/monkey-jedi
```

The animation plays for 1.2 s at power-on (`sloop_splash_play(1200)` in `firmware/src/main.c`), 150 ms per
frame (`firmware/src/splash.c`). Flash is tight: the art is about 5.4 KB against SLOOP's 4.6 KB logo. If a
build overflows, SLOOP's build falls back to a text logo (`FELUCCA_LOGO_TEXT`).

## Credit and license

SLOOP by isod89, based on Felucca by Leo Kuroshita (Hügelton Instruments). GPL-3.0-only, see `LICENSE` and
`LICENSING.md`. The boot screen says "based on SLOOP" with the version.
