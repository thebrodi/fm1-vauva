# Vauva — design

Vauva (Finnish for *baby*) is a firmware for the M-VAVE FM-1, built on [Felucca](https://github.com/hugelton/Felucca).
It is a small instrument for a parent and a child:

- **At night (moon) it is the parent's.** You play and sing; Vauva holds soft chords under you, fits around every note
  you play, and fades out by itself.
- **By day (sun) it is the child's.** Every key gives a gentle sound, and a quiet harmony follows the child.

The knob **PRESETS** chooses the sound: five moon sounds to the left, four sun sounds to the right.

## Rules

Every feature keeps these. If an idea breaks one, the idea changes.

1. **You play, Vauva follows.** No songbook and no tune it plays by itself: you play and sing, it holds the chords
   and fits around you.
2. **No wrong notes, no roughness.** One key at a time. A chord tone a semitone from a note you hold steps aside. The
   only beating is the slow delta hum (1–4 beats a second), never fast detune or tremolo.
3. **Nothing sudden.** Slow attacks and long releases; every start, stop and change fades.
4. **Quiet, and it ends.** MASTER has a ceiling, Felucca's limiter catches peaks, and every night session fades out
   on a timer. There is no "forever".
5. **Soft light.** A dark screen in soft colours, nothing white or bright, nothing flashing. At night every key glows very faintly so you find them in the dark, and a key that is playing glows at about 8 %, never full. By day the keys light fully, for the child to see.
6. **The child leads by day.** Every press sounds at once. The music follows the child and rests when they stop.
7. **One hand, no menus.** Every control does one thing, the same thing every time.
8. **Magic is welcome if it fits.** 432 Hz, the solfeggio tones, binaural delta beats and Mozart's left hand are in
   because we like them, not because research backs them (it does not; see *Research*). None of them may break
   rule 2.

## Where it plays

Vauva is made for a **speaker with bass** on the FM-1's headphone output (at home: a Marshall Acton). The bass, the
heartbeat and the delta hum live below 300 Hz, where the FM-1's own small speaker is silent; on it, Vauva still plays,
only thinner.

The big speaker has its own volume knob, after the FM-1. Set it once, mark the spot, and leave it there: the MASTER
ceiling only means something while that knob stays put.

## PRESETS: nine sounds

Turn left for night, right for day. A turn stops at the border between the two sides, however fast. To cross, let the
knob rest a moment, then give three clicks (the screen counts them down). A slip or a spin at night never switches to
day.

| # | Side | Sound | The bed under you | Your keys |
|---|---|---|---|---|
| 1 | moon | **HUSH** | The womb: deep, soft noise and a slow heartbeat at TEMPO, a faint warm chord inside | a soft hum |
| 2 | moon | **STARS** | A soft pad and the root low; now and then a high glass note from the chord | glass |
| 3 | moon | **HUM** | A humming choir on the chord and the delta hum (DELTA up by default) | pure, sine-like |
| 4 | moon | **MUSIC BOX** | A music box turning the chord in 3/4, the way an Alberti bass does | music box |
| 5 | moon | **KANTELE** | *Carry, then sit:* a kantele at walking pace for 5 minutes while you carry the baby, then a still pad while you sit | kantele |
| 6 | sun | **PIANO** | A grand piano; while the child plays, a left hand in Mozart's style (Alberti bass) | piano |
| 7 | sun | **BELLS** | glockenspiel and celesta | bells |
| 8 | sun | **WOOD** | marimba | wood |
| 9 | sun | **VOICES** | a soft choir | "aah" |

Each sound remembers its own key, tempo, noise and delta, so your song sounds the same every night.

## Night (moon)

| Control | Does |
|---|---|
| **PLAY** | Starts the bed, fading in over 15 s. Again: it fades out over 8 s |
| **White keys** | Your notes, always in the key: play as if in C major, Vauva moves it to the key. Soft attacks, long tails. PLAY is not needed |
| **Black keys 1–3** | Chords **I, IV, V**: enough for almost every lullaby |
| **Black keys 4–5** | Chords **vi, ii** |
| **Black keys 6–11** | Moments: **BOWL** (a singing bowl on the home note), **CHIMES**, **WAVE**, **SHH**, **HEART** (a few heartbeats), **STARS** (a slow fall of high notes) |
| **KNOB 1 TEMPO** | 50–120 beats a minute (KANTELE starts at 108, a walking pace; the others around 60) |
| **KNOB 2 SHH** | The soft noise under everything, 0 = off |
| **KNOB 3 KEY** | The home note: the twelve keys at A = 432 Hz, then the nine solfeggio tones (below) |
| **KNOB 4 TIMER** | 15, 30, 45 or 60 minutes (30 to start). The last third, at most 10 minutes, fades out and slows a little |
| **ALGORITHM** | **DELTA**: the binaural hum, 0 = off |
| **OCT− / OCT+** | Your keys an octave down / up |
| **MASTER** | Volume, never above the ceiling |

A chord you press stays until your next one. Leave the chords alone for a minute and the bed walks on by itself
(I, IV, I, V), so your hands are free to carry and rock.

### The magic, and how it stays in tune

- **432 Hz.** Everything is tuned to A4 = 432 Hz (Felucca's TUNE at −32 cents).
- **Solfeggio.** Past the twelve keys, KEY offers 174, 285, 396, 417, 528, 639, 741, 852 and 963 Hz as the home
  note. Vauva takes the nearest key and tunes the whole instrument by at most 50 cents, so that key's home note lands
  on exactly that frequency (an octave of it). The chords, your keys and the hum all move with it: nothing clashes.
- **Binaural delta beats.** DELTA plays a pure hum on the home note (and its octaves) with the left and the right a
  few hertz apart. In headphones that is a binaural beat (headphones are for you, never for the baby); through a
  speaker the two sides meet in the air as a soft, slow pulsing. The beat slows from 4 a second (theta) to 1.5
  (delta) as the timer runs.
- **Mozart.** PIANO's left hand is an Alberti bass, the broken chords of Mozart's sonatas (K. 545), and MUSIC BOX
  turns its chords the same way.

### The ceiling (on the device, once)

1. Set the speaker's volume knob where it will stay, and mark it.
2. Press HOME: Vauva plays a steady test sound.
3. With a sound-meter app on your phone where the baby's head will be, turn MASTER until it reads 45–50 dB(A).
4. Press HOME again: that is now MASTER's top.

## Day (sun): the child's, with you

| Control | Does |
|---|---|
| **White keys** | The pentatonic scale of the key, low on the left, high on the right. The harmony under them moves only between I and vi, so no two notes can clash |
| **Black keys** | Eleven gentle nature sounds to name together: bird, songbird, owl, crickets, drops, bubbles, wind, wave, leaves, chimes, cascade |
| **The harmony** | Joins with the first press, rests about 8 s after the last. No beat (toddlers cannot follow one yet) |
| **Child lock** | On: the knobs, MASTER too, and the buttons do nothing. Hold OCT− and REC together for 3 s to unlock (two hands) |
| **Volume** | Capped at about 60 dB(A) at half a metre. Many keys at once are no louder: a whole palm is a soft strum |

## Safety (for the README)

- At night, keep the speaker at least 1–2 m from the cot, never in or on it, and check the level once with a phone.
  Aim for 40–45 dB(A) at the baby's head, never above 50.
- Before the birth: sing to the bump yourself. Nothing goes on the belly, no speakers, no headphones.
- By day: the FM-1 is not a toy. Its knob caps are a choking hazard under 3; unplug the cables, play together, and
  never leave it in the cot.

## What Vauva leaves out

No sequencer, recording, menus, sound editing, effect buttons or drums. No songbook. No nature sounds at night that
could startle (birds and owls are the day side's).

## How it is built

- Felucca's engines, effects, USB, update loader and storage stay as they are. One flag, `FELUCCA_VAUVA` in
  `firmware/src/core.h` (0 builds plain Felucca), swaps in Vauva's panel, screen and music:
  `firmware/src/vauva_ui.c` (the panel and the screen, from the main loop) and `firmware/src/vauva_play.c` (the keys,
  the bed and Vauva's own sounds, in the audio interrupt). The pattern is Haave's
  ([thebrodi/fm1-haave](https://github.com/thebrodi/fm1-haave)).
- Parts: 1 the chord pad, 2 your keys, 3 the plucked and struck notes (music box, kantele, glass, chimes), 4 the bass.
  The noise, the heartbeat, the delta hum, the bowl, the wave and the shh are Vauva's own (`vauva_dsp_mix`, mixed
  before the reverb).
- Package identity `FM-1_8XY`, versions `vauva-X.Y` (Haave is `FM-1_9XY`, Felucca `FM-1_900`).
- Order: the night side first, in the emulator; then the day side; then the device (loudness measured, the ceiling).

## Research

The design leans on a literature review (December 2026). The strongest findings:

- A parent's live singing calms infants best, about twice as long as speech; familiar songs most
  ([Corbeil, Trehub & Peretz](https://www.sciencedaily.com/releases/2015/10/151028054532.htm);
  [Cirelli & Trehub 2020](https://doi.org/10.31234/osf.io/uj4hz)).
- Lullabies are recognisably alike across cultures: slow, soft, smooth, repetitive
  ([Mehr et al. 2018](https://pmc.ncbi.nlm.nih.gov/articles/PMC5805477);
  [Bainbridge et al. 2021](https://www.nature.com/articles/s41562-020-00963-z)).
- Infant sleep machines can be far too loud: all 14 tested exceeded 50 dB(A) at 30 cm at full volume
  ([Hugh et al. 2014](https://pubmed.ncbi.nlm.nih.gov/24590753/)).
- Carrying while walking calms a crying baby; sitting 5–8 minutes before laying them down helps them stay asleep
  ([Ohmura et al. 2022](https://pubmed.ncbi.nlm.nih.gov/36103877/)).
- Making music together helps toddlers more than listening
  ([Gerry, Unrau & Trainor 2012](https://pubmed.ncbi.nlm.nih.gov/22490179/)).
- There is no evidence for special frequencies (432 Hz, solfeggio), binaural or "delta" beats, or the Mozart effect in
  babies ([Chabris 1999](https://www.nature.com/articles/23608) on the Mozart effect). Vauva has them anyway, harmless
  and in tune (rule 8).
