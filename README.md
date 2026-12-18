# Vauva

[![License: GPL-3.0-only](https://img.shields.io/badge/license-GPL--3.0--only-blue.svg)](LICENSE)

Lullabies and first music: custom firmware for the M-VAVE FM-1 pocket synth. *Vauva* is Finnish for a baby.

At night it is the parent's instrument. You play and sing, and Vauva holds soft chords under you, fits around every
note, and fades out by itself on a timer. By day a small child can play it: a piano, bells, wood and voices, where
nothing sounds wrong.

**Website:** <https://thebrodi.github.io/fm1-vauva/> · **[Try it in your browser](https://thebrodi.github.io/fm1-vauva/try/)**, no FM-1 needed.

![Vauva's screen: the splash, HUSH playing, HUM on 528 Hz, MUSIC BOX and PIANO by day](docs/vauva-screens.png)

> **Work in progress.** The night side runs in the browser emulator and the firmware builds, but it hasn't been
> tried on an FM-1 yet and there is no release to install. The day side has its four sounds; its nature sounds and
> child lock come next, and so does the volume ceiling.

## How to play

**PRESETS** chooses the sound: five for the night to the left, four for the day to the right. A turn stops at the
border between them; to cross, let the knob rest, then give three clicks.

| Night (moon) | Day (sun) |
|---|---|
| **HUSH**: soft womb noise, a slow heartbeat, a faint chord | **PIANO**, with a Mozart-style left hand |
| **STARS**: a soft pad with now and then a high glass note | **BELLS** |
| **HUM**: a humming choir and the delta hum | **WOOD** |
| **MUSIC BOX**: the chord turning in 3/4 | **VOICES** |
| **KANTELE**: walking pace while you carry, then still while you sit | |

At night:

| Control | Does |
|---|---|
| **PLAY** | Starts the bed, fading in over 15 s; again, it fades out over 8 s |
| **White keys** | Your melody, always in the key: play as if in C major |
| **Black keys 1–5** | Chords I, IV, V, vi, ii. A chord stays; after a minute untouched the bed walks on by itself |
| **Black keys 6–11** | Moments: a singing bowl, chimes, a wave, a shh, a few heartbeats, falling stars |
| **KNOB 1 TEMPO** | 50–120 beats a minute |
| **KNOB 2 SHH** | The soft noise under everything |
| **KNOB 3 KEY** | The twelve keys at A = 432 Hz, then the nine solfeggio tones (528 Hz and the others) |
| **KNOB 4 TIMER** | 15, 30, 45 or 60 minutes; the last third fades out and slows a little |
| **ALGORITHM** | DELTA, a soft binaural hum that slows from 4 to 1.5 beats a second |
| **OCT− / OCT+** | Your keys an octave down / up |

By day the white keys play a pentatonic scale and a quiet harmony follows the child, resting a few seconds after the
last key. The full design, its rules and the research behind it are in [VAUVA.md](VAUVA.md). It's honest about the
magic: 432 Hz, solfeggio, binaural beats and the Mozart effect are in because we like them, not because research backs
them.

Vauva is made for a speaker with bass on the FM-1's headphone output. On the FM-1's own small speaker it plays too,
only thinner.

## Safety

- At night, keep the speaker 1–2 m from the cot, never in or on it. Check the level once with a sound-meter app where
  the baby's head will be: aim for 40–45 dB(A), never above 50.
- Before the birth, sing to the bump yourself. Nothing goes on the belly: no speakers, no headphones.
- Binaural beats need headphones. Headphones are for you, never for a baby.
- The FM-1 is not a toy. Its knob caps are a choking hazard for children under 3. Unplug the cables, play together,
  and never leave it in the cot.

## Try it in your browser

The [online demo](https://thebrodi.github.io/fm1-vauva/try/) is the same code the FM-1 runs. To build it yourself you
need Python 3 with Pillow and fonttools, and [Emscripten](https://emscripten.org) (`brew install emscripten`):

```
python3 -c 'import sys; sys.path.insert(0,"tools"); import build; build.generate()'
EMU_VERSION=vauva-0.1 sh web/emu/build.sh
python3 -m http.server -d build/emu 8790
```

Then open <http://localhost:8790/> in Chrome or Edge and press **Switch on**.

`web/emu/vauva_render.c` plays a scripted night without a browser and writes it to a WAV file with its levels, and
`vauva_render timer` checks a 15-minute timer (build line at the top of the file).

## Building the firmware

Vauva builds like Felucca: see [BUILDING.md](BUILDING.md). That needs Docker Desktop on macOS, the JieLi toolchain and
the AC79 SDK. There is no Vauva installer yet; Felucca's web installer installs Felucca, not Vauva. Installing custom
firmware on an FM-1 is at your own risk. Back up first, and keep M-VAVE's updater (official V15) ready to go back.

## Based on Felucca

Vauva is a fork of [Felucca](https://github.com/hugelton/Felucca) by Leo Kuroshita (Hügelton Instruments), built the
same way as [Haave](https://github.com/thebrodi/fm1-haave). It replaces Felucca's keyboard, UI and screen with Vauva's
(`firmware/src/vauva_play.c`, `firmware/src/vauva_ui.c`) and keeps everything else as Felucca made it: the sound
engines, effects, USB, update loader and storage. Building with `FELUCCA_VAUVA=0` gives plain Felucca. Felucca's own
README is kept in [docs/FELUCCA.md](docs/FELUCCA.md).

## Credits and licence

Free software: [GPL-3.0-only](LICENSE), as Felucca. The engines in `firmware/engines` are MIT
([Felucca-Engines](https://github.com/hugelton/Felucca-Engines)), the Hügelton Sample Pack is CC0 1.0, and the bundled
fonts and ported DSP keep their own licences ([LICENSES/](LICENSES/), [LICENSING.md](LICENSING.md),
[CREDITS.md](CREDITS.md)). The browser build follows charlesvestal's [X0X](https://github.com/charlesvestal/fm1-x0x).

Vauva is developed with the help of AI coding agents.

M-VAVE and FM-1 are trademarks of their respective owners. Vauva is not affiliated with or endorsed by them, or by
Hügelton Instruments.

Felucca: Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments.
Vauva's changes: Copyright (C) 2026 Dominik Siemon.
