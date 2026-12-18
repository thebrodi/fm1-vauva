/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Dominik Siemon */
/* VAUVA: the music, in the audio ISR. seq.c includes this file with FELUCCA_VAUVA and calls vauva_block where
 * Felucca's keyboard_block was. VAUVA.md has the design.
 *   PLAY         the bed: the chord pad, the sound's own figure, the bass, the noise, the heartbeat, the delta hum.
 *                It fades in (15 s) and, pressed again, out (8 s); the timer ends it with a long, slowing fade.
 *   white keys   the parent's notes in the key's major scale, played as if in C (night); the child's in the key's
 *                pentatonic, low on the left (day). PLAY is not needed for them.
 *   black 1..5   night: the chords I IV V vi ii. A chord stays until the next; a minute untouched, the bed walks on by
 *                itself (I IV I V). A chord pressed while the bed is off starts it.
 *   black 6..11  moments: BOWL CHIMES WAVE SHH HEART STARS (Vauva's own sounds, vauva_dsp_mix below)
 * By day the bed starts with the child's first note and rests 8 s after the last: the harmony moves only between
 * I and vi, and PIANO adds a left hand in Mozart's way (an Alberti bass).
 * Parts: 1 the chord pad, 2 the keys, 3 the plucked and struck notes, 4 the bass (core.h: 8 voices in all; Felucca's
 * budget lets released voices go first, and a pad note it took comes back on the next beat: vauva_heal).
 * Nothing clashes: one key, and a chord tone a semitone from a held key steps aside (vauva_pad_update). */

#define VP_PAD 0u
#define VP_KEYS 1u
#define VP_PLUCK 2u
#define VP_BASS 3u

#define VE_ANALOG 0u                     /* engines.c ENGINES[] */
#define VE_SAMPLE 4u
#define VE_FORMANT 5u
#define VE_PHYS 9u
#define VE_FM6 12u

enum { VB_NONE, VB_SPARKLE, VB_BOX, VB_KANTELE, VB_ALBERTI };   /* the bed's figure on part 3 */
enum { VS_HUSH, VS_STARS, VS_HUM, VS_BOX, VS_KANTELE, VS_PIANO, VS_BELLS, VS_WOOD, VS_VOICES, VS_N };
#define VS_MOON 5u                       /* sounds 0..4 are the night's (moon), 5..8 the day's (sun) */
enum { VM_BOWL, VM_CHIMES, VM_WAVE, VM_SHH, VM_HEART, VM_STARS, VM_N };
static const char *const VAUVA_MOMENT[VM_N] = {"BOWL", "CHIMES", "WAVE", "SHH", "HEART", "STARS"};

/* a part's sound: an engine, one of its presets, a level and the envelope's attack and release (params.c F_TIME:
 * 10000 ^ (v / 127) ms: 54 = 50 ms, 95 = 1 s, 105 = 2 s, 110 = 3 s); level 0: the part is not used */
typedef struct { uint8_t engine, preset, level, atk, rel; } vauva_part_t;
typedef struct {
    const char *name;
    vauva_part_t pad, keys, pluck, bass;
    uint8_t bpm, shh, delta;             /* where TEMPO, SHH and DELTA start */
    uint8_t meter, bars;                 /* beats a bar; bars a chord lasts while the bed walks by itself */
    uint8_t figure;                      /* VB_* */
    uint8_t pad_lo, pluck_lo;            /* the pad's chord within the octave from pad_lo; the figure's from pluck_lo */
    uint8_t heart;                       /* the heartbeat in the bed (HUSH) */
    uint8_t vel;                         /* the keys' velocity (the FM-1's keys have none) */
} vauva_sound_t;
/* ANALOG 1 SOFT PAD, 5 SINE KEY, 7 SUB BASS; FM6 0 TINE EP, 1 BELL; PHYS 1 MARIMBA, 8 HARP; FORMANT 0 CHOIR AAH;
 * SAMPLE 0 PIANO (the CC0 grand) */
static const vauva_sound_t VAUVA_SOUNDS[VS_N] = {
    /* name        pad                      keys                       pluck                     bass
     *             bpm shh dlt  meter bars figure      pad pluck heart vel */
    {"HUSH",      {VE_ANALOG, 1, 60, 100, 112}, {VE_ANALOG, 1, 96, 70, 102}, {0, 0, 0, 0, 0},   {0, 0, 0, 0, 0},
                   66, 7, 0,   4, 4, VB_NONE,     55, 72, 1, 84},
    {"STARS",     {VE_ANALOG, 1, 86, 100, 110}, {VE_FM6, 1, 104, 20, 100},    {VE_FM6, 1, 82, 20, 104},
                  {VE_ANALOG, 7, 62, 80, 100},
                   60, 2, 0,   4, 4, VB_SPARKLE,  60, 72, 0, 80},
    {"HUM",       {VE_FORMANT, 0, 76, 100, 110}, {VE_ANALOG, 5, 96, 50, 100}, {0, 0, 0, 0, 0},  {0, 0, 0, 0, 0},
                   56, 2, 6,   4, 4, VB_NONE,     55, 72, 0, 84},
    {"MUSIC BOX", {VE_ANALOG, 1, 58, 100, 110}, {VE_FM6, 0, 106, 20, 96},    {VE_FM6, 0, 98, 20, 96},
                  {VE_ANALOG, 7, 58, 60, 96},
                   66, 1, 0,   3, 2, VB_BOX,      57, 72, 0, 84},
    {"KANTELE",   {VE_ANALOG, 1, 74, 105, 112}, {VE_PHYS, 8, 116, 20, 100},  {VE_PHYS, 8, 114, 20, 100},
                  {VE_ANALOG, 7, 62, 40, 96},
                  108, 0, 0,   4, 2, VB_KANTELE,  57, 55, 0, 92},
    {"PIANO",     {0, 0, 0, 0, 0},              {VE_SAMPLE, 0, 104, 20, 90}, {VE_SAMPLE, 0, 70, 20, 90}, {0, 0, 0, 0, 0},
                   84, 0, 0,   4, 4, VB_ALBERTI,  60, 48, 0, 88},
    {"BELLS",     {VE_ANALOG, 1, 54, 100, 110}, {VE_FM6, 1, 92, 20, 100},    {0, 0, 0, 0, 0},   {0, 0, 0, 0, 0},
                   72, 0, 0,   4, 4, VB_NONE,     60, 72, 0, 88},
    {"WOOD",      {VE_ANALOG, 1, 54, 100, 110}, {VE_PHYS, 1, 100, 20, 96},   {0, 0, 0, 0, 0},   {0, 0, 0, 0, 0},
                   76, 0, 0,   4, 4, VB_NONE,     60, 72, 0, 92},
    {"VOICES",    {VE_ANALOG, 1, 50, 100, 110}, {VE_FORMANT, 0, 96, 60, 100}, {0, 0, 0, 0, 0},  {0, 0, 0, 0, 0},
                   66, 0, 0,   4, 4, VB_NONE,     60, 72, 0, 88},
};

static const uint8_t VAUVA_SCALE[7] = {0, 2, 4, 5, 7, 9, 11};
static const uint8_t VAUVA_PENTA[5] = {0, 2, 4, 7, 9};
static const uint8_t VAUVA_BLACK[5] = {0, 3, 4, 5, 1};   /* black keys 1..5: I IV V vi ii */
static const uint8_t VAUVA_LOOP[4] = {0, 3, 0, 4};       /* the bed's own walk: I IV I V */

/* ---- set by the UI (vauva_ui.c), read here ---- */
static volatile uint8_t vauva_sound;     /* PRESETS: VS_* */
static volatile uint8_t vauva_root;      /* the key's home note, 0 = C */
static volatile uint8_t vauva_bpm = 66;  /* TEMPO */
static volatile uint8_t vauva_shh, vauva_delta;   /* SHH, DELTA: 0..10 */
static volatile uint8_t vauva_timer = 30;   /* TIMER, minutes */
static volatile int8_t vauva_oct;        /* OCT- / OCT+: -1 .. +1 */
static volatile uint32_t vauva_tune_q16 = 64336u;   /* the tuning as a ratio to A = 440 (A = 432 Hz: -32 cents) */
static volatile uint8_t vauva_run;       /* PLAY: the bed wanted (night) */
static volatile uint8_t vauva_resync;    /* the UI gave the parts new sounds: their notes are gone */
static volatile uint8_t vauva_xf_req;    /* a sound change: the whole sound dips out ... */
static volatile uint8_t vauva_xf_ready;  /* .. silent now: the UI loads the sound, sets vauva_resync, it comes back */
/* ---- set here, shown by the UI ---- */
static volatile uint8_t vauva_on;        /* the bed plays (until its fade out has ended) */
static volatile int8_t vauva_deg = -1;   /* the chord now (a scale degree, 0 = I), -1 none yet */
static volatile uint8_t vauva_seen;      /* bumped when the chord or the bed changes: the screen redraws */
static volatile uint32_t vauva_secs;     /* seconds since the bed started */
static volatile uint8_t vauva_sitting;   /* KANTELE: carried five minutes, now the still pad */
static volatile uint8_t vauva_lit;       /* the moments sounding, bit per VM_* */
static volatile uint16_t vauva_glow;     /* the bed's level now, Q15 (the screen's light) */
static volatile uint8_t vauva_act;       /* 255 as a note plays; the screen lets it fade */
static volatile uint8_t vauva_moment_seen, vauva_moment_last;   /* a moment started: its name a moment */

#define DV_ONE (1 << 24)
static uint32_t vauva_t;                 /* samples since the bed started */
static int32_t vauva_clock;              /* samples to the next eighth note */
static uint32_t vauva_eighth;            /* eighths since the bed started */
static uint32_t vauva_idle = 0xFFFFFFFFu;   /* samples since a chord was pressed */
static uint32_t vauva_day_idle = 0xFFFFFFFFu;   /* samples since the child's last note (day) */
static uint8_t vauva_cur;                /* the chord's degree */
static uint8_t vauva_loop;               /* the place on the bed's own walk */
static uint8_t vauva_bars;               /* bars on this chord */
static uint8_t vauva_quick;              /* the bed started by a chord key: a short fade in */
static int32_t vauva_bg, vauva_bg_to, vauva_bg_step;      /* the bed's fade (PLAY), Q24 */
static int32_t vauva_dip = DV_ONE, vauva_dip_to = DV_ONE, vauva_dip_step = DV_ONE;   /* the whole sound (a sound
                                                                                      * change), Q24 */
static uint8_t vauva_dip_in;             /* the dip is coming back after a sound change */
static int32_t vauva_tg = 32768;         /* the timer's fade, Q15 */
static uint32_t vauva_beat_q16 = 4u << 16;   /* the delta hum's beat, Hz Q16 (4 .. 1.5 as the timer runs) */
static uint32_t vauva_rng = 0x6C8E9CF5u;
static uint32_t vauva_rand(uint32_t n)
{
    vauva_rng ^= vauva_rng << 13;
    vauva_rng ^= vauva_rng >> 17;
    vauva_rng ^= vauva_rng << 5;
    return n ? vauva_rng % n : 0u;
}
static void vauva_fade_to(int32_t *to, int32_t *step, int32_t v, uint32_t ms)
{
    *to = v;
    *step = ms ? (int32_t)(167772160u / (ms * 441u)) + 1 : DV_ONE;   /* (1 << 24) * 10 / (ms * 441): a sample's */
}
static void vauva_ramp(int32_t *g, int32_t to, int32_t step, uint32_t n)
{
    int32_t d = step * (int32_t)n;
    if (*g < to)
        *g = to - *g > d ? *g + d : to;
    else if (*g > to)
        *g = *g - to > d ? *g - d : to;
}

/* ---------------------------------------------------------------- pitch --- */
static int32_t vauva_fold(int32_t n, int32_t lo)   /* n moved by octaves into [lo, lo + 12) */
{
    while (n < lo)
        n += 12;
    while (n >= lo + 12)
        n -= 12;
    return n;
}
static int32_t vauva_shift(void)         /* the key from C, nearest: -5 .. +6 semitones */
{
    int32_t r = vauva_root % 12u;
    return r > 6 ? r - 12 : r;
}
/* tone i of the chord on degree d (0 root, 1 third, 2 fifth), semitones above the key's home note */
static int32_t vauva_tone(uint32_t d, uint32_t i)
{
    uint32_t s = d + 2u * i;
    return 12 * (int32_t)(s / 7u) + VAUVA_SCALE[s % 7u];
}
/* a note's frequency, Hz Q16, in the tuning now (A = 432 Hz, or a solfeggio tone's) */
static const uint32_t VAUVA_HZ4[12] = {17145893u, 18165441u, 19245614u, 20390018u, 21602472u, 22887021u,
                                       24247954u, 25689813u, 27217409u, 28835840u, 30550508u, 32367136u};
static uint32_t vauva_hz(int32_t note)
{
    int32_t o = note / 12 - 5;           /* (C4 = 60) */
    uint32_t f = VAUVA_HZ4[note % 12];
    f = o >= 0 ? f << o : f >> -o;
    return (uint32_t)(((uint64_t)f * vauva_tune_q16) >> 16);
}
static uint32_t vauva_inc(uint32_t hz_q16) { return (uint32_t)(((uint64_t)hz_q16 * 97392u) >> 16); }   /* 2^32 / FS */
/* the home note's hum: its frequency folded into [110, 220) Hz */
static uint32_t vauva_f0(void)
{
    uint32_t f = vauva_hz(48 + (int32_t)(vauva_root % 12u));   /* (C3 .. B3) */
    while (f >= 220u << 16)
        f >>= 1;
    while (f < 110u << 16)
        f <<= 1;
    return f;
}

/* ------------------------------------------------------------ the notes --- */
/* the notes a part holds now -> want (n of them): only what changes moves */
typedef struct { uint8_t part, n, note[4]; } vauva_held_t;
static vauva_held_t vauva_pad = {VP_PAD, 0, {0}}, vauva_bass = {VP_BASS, 0, {0}};
static void vauva_hold(vauva_held_t *h, const uint8_t *want, uint32_t n, uint32_t vel)
{
    uint32_t i, j;
    for (i = 0; i < h->n; i++) {
        for (j = 0; j < n && want[j] != h->note[i]; j++)
            ;
        if (j == n)
            trk_note_off(&trk[h->part], h->note[i]);
    }
    for (j = 0; j < n; j++) {
        for (i = 0; i < h->n && h->note[i] != want[j]; i++)
            ;
        if (i == h->n)
            trk_note_on(&trk[h->part], want[j], vel);
    }
    for (j = 0; j < n; j++)
        h->note[j] = want[j];
    h->n = (uint8_t)n;
}
/* 1 = part p sounds note held (the budget has not taken it) */
static int vauva_gated(uint32_t p, uint32_t note)
{
    const track_t *t = &trk[p];
    uint32_t i;
    for (i = 0; i < NVOICE; i++)
        if (t->v[i].active && t->v[i].gate && t->v[i].note == note)
            return 1;
    return 0;
}
static void vauva_heal(void)             /* the held notes the budget took: on again, with their own soft attack */
{
    vauva_held_t *const H[2] = {&vauva_pad, &vauva_bass};
    uint32_t h, j;
    for (h = 0; h < 2u; h++)
        for (j = 0; j < H[h]->n; j++)
            if (!vauva_gated(H[h]->part, H[h]->note[j]))
                trk_note_on(&trk[H[h]->part], H[h]->note[j], h ? 80u : 72u);
}

/* the keys held: their notes (0 = none), on the keys' part */
static uint8_t vauva_knote[27];
static uint32_t vauva_keys;              /* fm1_in.notes as the last block saw it */
/* 1 = note is a semitone (or a semitone and octaves) from a key held now: a chord tone there steps aside */
static int vauva_clash(int32_t note)
{
    uint32_t k;
    for (k = 0; k < 27u; k++)
        if (vauva_knote[k]) {
            int32_t d = (note - (int32_t)vauva_knote[k]) % 12;
            if (d < 0)
                d += 12;
            if (d == 1 || d == 11)
                return 1;
        }
    return 0;
}

/* plucked and struck notes on part 3: held a little, then let go to ring out on their release */
#define VAUVA_NSTRIKE 6u
#define VAUVA_STRIKE (FS / 10u)
static uint8_t vauva_sn[VAUVA_NSTRIKE];
static int32_t vauva_st[VAUVA_NSTRIKE];
static void vauva_strike(uint32_t note, uint32_t vel)
{
    uint32_t i, k = 0;
    if (note < 24u || note > 100u || vauva_clash((int32_t)note))
        return;
    for (i = 0; i < VAUVA_NSTRIKE; i++) {    /* a free slot (or this note's), else the one nearest its end */
        if (!vauva_sn[i] || vauva_sn[i] == note) {
            k = i;
            break;
        }
        if (vauva_st[i] < vauva_st[k])
            k = i;
    }
    if (vauva_sn[k])
        trk_note_off(&trk[VP_PLUCK], vauva_sn[k]);
    trk_note_on(&trk[VP_PLUCK], note, vel);
    vauva_sn[k] = (uint8_t)note;
    vauva_st[k] = (int32_t)VAUVA_STRIKE;
    vauva_act = 255;
}
/* a strum: notes a few ms apart */
#define VAUVA_NQ 8u
static uint8_t vauva_qn[VAUVA_NQ], vauva_qv[VAUVA_NQ];
static int32_t vauva_qt[VAUVA_NQ];
static void vauva_later(uint32_t note, uint32_t vel, uint32_t ms)
{
    uint32_t i;
    if (!ms) {
        vauva_strike(note, vel);
        return;
    }
    for (i = 0; i < VAUVA_NQ; i++)
        if (!vauva_qn[i]) {
            vauva_qn[i] = (uint8_t)note;
            vauva_qv[i] = (uint8_t)vel;
            vauva_qt[i] = (int32_t)(ms * (FS / 1000u));
            return;
        }
}
static void vauva_strikes_block(uint32_t n)
{
    uint32_t i;
    for (i = 0; i < VAUVA_NSTRIKE; i++)
        if (vauva_sn[i] && (vauva_st[i] -= (int32_t)n) <= 0) {
            trk_note_off(&trk[VP_PLUCK], vauva_sn[i]);
            vauva_sn[i] = 0;
        }
    for (i = 0; i < VAUVA_NQ; i++)
        if (vauva_qn[i] && (vauva_qt[i] -= (int32_t)n) <= 0) {
            vauva_strike(vauva_qn[i], vauva_qv[i]);
            vauva_qn[i] = 0;
        }
}

/* --------------------------------------------------------------- chords --- */
static const vauva_sound_t *vauva_snd(void) { return &VAUVA_SOUNDS[vauva_sound % VS_N]; }
/* the pad's chord and the bass's root for the chord now; a chord tone a semitone from a held key steps aside */
static void vauva_pad_update(void)
{
    const vauva_sound_t *s = vauva_snd();
    uint8_t want[3];
    uint32_t n = 0, i;
    int pad = vauva_on && s->pad.level && vauva_deg >= 0 && (s->figure != VB_KANTELE || vauva_sitting);
    if (pad)
        for (i = 0; i < 3u; i++) {
            int32_t nt = vauva_fold((int32_t)vauva_root + vauva_tone(vauva_cur, i), s->pad_lo);
            if (!vauva_clash(nt))
                want[n++] = (uint8_t)nt;
        }
    vauva_hold(&vauva_pad, want, n, 72);
    n = 0;
    if (vauva_on && s->bass.level && vauva_deg >= 0)
        want[n++] = (uint8_t)vauva_fold((int32_t)vauva_root + vauva_tone(vauva_cur, 0), 36);
    vauva_hold(&vauva_bass, want, n, 80);
}
static void vauva_chord(uint32_t d)
{
    vauva_cur = (uint8_t)(d % 7u);
    vauva_deg = (int8_t)vauva_cur;
    vauva_bars = 0;
    vauva_pad_update();
    vauva_seen++;
}

/* ------------------------------------------------------- Vauva's sounds --- */
/* The noise bed, the heartbeat, the delta hum and the moments: sines and filtered noise of their own, beside the
 * parts' eight voices, mixed by fx.c into the dry sound and the reverb's send (before the effects). fx.c's blocks
 * are CTL (32) samples: every decay here is a sample's. */
static uint32_t vd_rng = 0x9E3779B9u, vd_rng2 = 0x2545F491u;
static inline int32_t vd_white(uint32_t *s)   /* -32768 .. 32767 */
{
    *s ^= *s << 13;
    *s ^= *s >> 17;
    *s ^= *s << 5;
    return (int32_t)*s >> 16;
}
/* a level gliding to `to`, at most 2 (Q15) a sample (the whole way in ~0.4 s): its start now, *step a sample's */
static int32_t vd_glide(int32_t *g, int32_t to, uint32_t n, int32_t *step)
{
    int32_t g0 = *g, d = to - g0, max = 2 * (int32_t)n;
    d = d > max ? max : d < -max ? -max : d;
    *g = g0 + d;
    *step = d / (int32_t)n;
    return g0;
}
/* the noise bed (SHH): pink, a touch darker; HUSH's mostly brown, like the womb. Each side its own */
typedef struct { int32_t b0, b1, b2, br, lp; } vd_noise_t;
static vd_noise_t vd_nl, vd_nr;
static int32_t vd_noise(vd_noise_t *z, uint32_t *s, int brown)
{
    int32_t w = vd_white(s), p;
    z->b0 = ((z->b0 * 32691) >> 15) + ((w * 3246) >> 15);    /* (Paul Kellet's economy pink: three poles) */
    z->b1 = ((z->b1 * 31556) >> 15) + ((w * 9716) >> 15);
    z->b2 = ((z->b2 * 18678) >> 15) + w + ((w * 1727) >> 15);
    p = (z->b0 + z->b1 + z->b2 + ((w * 6056) >> 15)) >> 2;
    if (brown) {                                         /* (a leaky integrator: brown above ~14 Hz) */
        z->br += (w >> 5) - (z->br >> 9);
        p = (p >> 1) + z->br;
    }
    z->lp += ((p - z->lp) * 14000) >> 15;                /* (soft above ~3 kHz) */
    return z->lp;
}
static int32_t vd_shh_g;                 /* SHH's level now, Q15 */
static uint32_t vd_breath;               /* the noise's slow swell */

/* the heartbeat: a low thump gliding down, and 0.3 s later a softer second (lub-dub) */
#define VD_HATK (FS / 250)               /* 4 ms in */
#define VD_HDEC (FS * 11 / 100)          /* 110 ms out */
#define VD_HGLIDE (FS / 8)               /* the pitch falls 20 Hz over 125 ms */
#define VD_DUB (FS * 30 / 100)
static int32_t vd_ht = -1;               /* samples since the lub, -1 none */
static int32_t vd_hamp;                  /* its level, Q15 */
static uint32_t vd_hph;
static uint8_t vd_hearts;                /* HEART: beats still to come */
static int32_t vd_hwait;                 /* .. samples to the next */
static void vauva_heart(int32_t amp)
{
    vd_ht = 0;
    vd_hamp = amp;
    vd_hph = 0;
}

/* the delta hum (DELTA): the home note and its octaves, left and right a few hertz apart */
static uint32_t vd_dph[6];
static int32_t vd_delta_g;               /* its level now, Q15 */

/* BOWL: a singing bowl on the home note: three partials, each a pair a little apart (left, right), slowly beating */
static const uint16_t VD_BOWL_R[3] = {256, 694, 1318};   /* partial ratios, Q8 (1, 2.71, 5.15) */
static const uint16_t VD_BOWL_B[3] = {45, 83, 134};      /* each pair's beat, Hz Q6 (0.7, 1.3, 2.1) */
static const int32_t VD_BOWL_A[3] = {32768, 13000, 5200};
static const int32_t VD_BOWL_K[3] = {1073737766, 1073733708, 1073724433};   /* a sample's decay, Q30: 6, 3, 1.4 s */
static uint32_t vd_bph[6], vd_binc[6];
static int32_t vd_be[3];                 /* each partial's level, Q30 */
static int32_t vd_bt = -1;               /* samples since the strike, -1 none */

/* tines: CHIMES and STARS, soft glass struck; a second partial (2.76) gone soon */
#define VD_NT 5u
#define VD_TK1 1073687719                /* a sample's decay, Q30: 0.45 s (-60 dB in ~3 s) */
#define VD_TK2 1073538944                /* .. 0.12 s */
typedef struct { uint32_t ph, ph2, inc, inc2; int32_t e, e2, amp, wait, pan; } vd_tine_t;
static vd_tine_t vd_tine[VD_NT];
static void vd_tine_go(int32_t note, uint32_t wait_ms, int32_t amp)
{
    uint32_t i, k = 0;
    for (i = 0; i < VD_NT; i++) {        /* a free one, else the quietest */
        if (!vd_tine[i].e && !vd_tine[i].wait) {
            k = i;
            break;
        }
        if (vd_tine[i].e < vd_tine[k].e)
            k = i;
    }
    vd_tine[k].inc = vauva_inc(vauva_hz(note));
    vd_tine[k].inc2 = (uint32_t)(((uint64_t)vd_tine[k].inc * 706u) >> 8);   /* (2.76) */
    vd_tine[k].ph = vd_tine[k].ph2 = 0;
    vd_tine[k].wait = (int32_t)(wait_ms * (uint32_t)(FS / 1000)) + 1;
    vd_tine[k].e = vd_tine[k].e2 = 0;
    vd_tine[k].amp = amp;
    vd_tine[k].pan = 8192 + (int32_t)vauva_rand(16384u);
}
/* WAVE: noise swelling and falling, opening as it comes; SHH: a soft "shhh" */
static int32_t vd_wt = -1, vd_st = -1;   /* samples since each started, -1 none */
static int32_t vd_wlp_l, vd_wlp_r, vd_sbp, vd_slo, vd_shp;
/* x / d in Q15 (0 <= x <= d, d a constant): x times 2^31 / d, a 32-bit product (the AC79 build has no 64-bit
 * divide) */
#define VD_Q15(x, d) ((int32_t)(((uint32_t)(x) * ((1u << 31) / (uint32_t)(d))) >> 16))
#define VD_WAVE_IN (FS * 5 / 2)
#define VD_WAVE_LEN (FS * 7)
#define VD_SHH_IN (FS * 35 / 100)
#define VD_SHH_HOLD (FS * 2)
#define VD_SHH_LEN (FS * 3)

static void vauva_moment(uint32_t m)
{
    static const int8_t FALL[5] = {24, 21, 19, 16, 12};   /* STARS: down the pentatonic */
    uint32_t i;
    int32_t home = 60 + (int32_t)(vauva_root % 12u);     /* (C4 .. B4) */
    switch (m) {
    case VM_BOWL: {
        uint32_t f = vauva_f0() << 1;                    /* (220 .. 440 Hz) */
        for (i = 0; i < 3u; i++) {
            uint32_t fp = (uint32_t)(((uint64_t)f * VD_BOWL_R[i]) >> 8), b = (uint32_t)VD_BOWL_B[i] << 10;
            vd_binc[2u * i] = vauva_inc(fp - b / 2u);
            vd_binc[2u * i + 1u] = vauva_inc(fp + b / 2u);
            vd_be[i] = 0;
        }
        vd_bt = 0;
        break;
    }
    case VM_CHIMES:                                      /* the key's pentatonic, high, at random moments */
        for (i = 0; i < 5u; i++)
            vd_tine_go(home + 12 + 12 * (int32_t)vauva_rand(2u) + VAUVA_PENTA[vauva_rand(5u)],
                       i ? 150u + vauva_rand(1400u) : 0u, 7000 + (int32_t)vauva_rand(4000u));
        break;
    case VM_STARS:
        for (i = 0; i < 5u; i++)
            vd_tine_go(home + FALL[i], i * 280u, 8000 - (int32_t)i * 900);
        break;
    case VM_WAVE:
        vd_wt = 0;
        break;
    case VM_SHH:
        vd_st = 0;
        break;
    case VM_HEART:
        vd_hearts = 4;
        vd_hwait = 0;
        break;
    }
    vauva_moment_last = (uint8_t)m;
    vauva_moment_seen++;
}

/* the noise, the heartbeat of the bed and the hum follow the bed (its fade and the timer's); the moments play as
 * they are */
static volatile int32_t vauva_bed_q15;   /* (vauva_player) */
static void vauva_dsp_mix(int32_t *l, int32_t *r, int32_t *sd, int32_t *sv, uint32_t n)
{
    uint32_t i, j, lit = 0;
    const vauva_sound_t *s = vauva_snd();
    int32_t bed = vauva_on ? vauva_bed_q15 : 0, to, g, st;
    (void)sd;
    /* SHH: 0..10, its square (an audio taper); HUSH's noise louder and browner (it is the bed there) */
    to = (int32_t)vauva_shh * vauva_shh * (s->heart ? 300 : 210);
    to = (int32_t)(((int64_t)to * bed) >> 15);
    if (to || vd_shh_g) {
        g = vd_glide(&vd_shh_g, to, n, &st);
        vd_breath += n * 7791u;                          /* (~0.08 Hz: the swell of a breath) */
        for (i = 0; i < n; i++, g += st) {
            int32_t a = vd_noise(&vd_nl, &vd_rng, s->heart), b = vd_noise(&vd_nr, &vd_rng2, s->heart);
            int32_t gb = (int32_t)(((int64_t)g * (26214 + (osc_sine(vd_breath) >> 3))) >> 15);
            l[i] += (int32_t)(((int64_t)a * gb) >> 15);
            r[i] += (int32_t)(((int64_t)b * gb) >> 15);
        }
    }
    /* the heartbeat (HUSH's bed, HEART): ~62 Hz falling to ~42, then the second, softer */
    if (vd_hearts && (vd_hwait -= (int32_t)n) <= 0) {
        vauva_heart(15000);
        vd_hearts--;
        vd_hwait = FS * 60 / 64;
    }
    if (vd_hearts)
        lit |= 1u << VM_HEART;
    if (vd_ht >= 0) {
        int32_t t = vd_ht, a = vd_hamp;
        for (i = 0; i < n; i++, t++) {
            int32_t u = t < VD_DUB ? t : t - VD_DUB, e, f, x;
            if (u < VD_HATK)
                e = u * 32768 / VD_HATK;
            else if (u < VD_HATK + VD_HDEC) {
                int32_t q = 32768 - (u - VD_HATK) * (32768 / VD_HDEC);
                e = q < 0 ? 0 : (q * (q >> 1)) >> 14;
            } else
                e = 0;
            if (t >= VD_DUB)
                e = e * 2 / 3;
            f = ((t < VD_DUB ? 42 : 48) << 16) + (u < VD_HGLIDE ? (VD_HGLIDE - u) * ((20 << 16) / VD_HGLIDE) : 0);
            vd_hph += vauva_inc((uint32_t)f);
            x = (int32_t)(((int64_t)osc_sine(vd_hph) * e) >> 15);
            x = (int32_t)(((int64_t)x * a) >> 15);
            l[i] += x;
            r[i] += x;
        }
        vd_ht = t > VD_DUB + FS / 4 ? -1 : t;
    }
    /* the delta hum: left f, 2f, 4f; right each a beat higher */
    to = (int32_t)vauva_delta * vauva_delta * 24;
    to = (int32_t)(((int64_t)to * bed) >> 15);
    if (to || vd_delta_g) {
        static const int32_t A[3] = {32768, 14000, 3600};
        uint32_t f = vauva_f0(), inc[6], b = vauva_beat_q16;
        g = vd_glide(&vd_delta_g, to, n, &st);
        inc[0] = vauva_inc(f);
        inc[1] = vauva_inc(f + b);
        inc[2] = vauva_inc(f << 1);
        inc[3] = vauva_inc((f << 1) + b);
        inc[4] = vauva_inc(f << 2);
        inc[5] = vauva_inc((f << 2) + b);
        for (i = 0; i < n; i++, g += st) {
            int32_t xl = 0, xr = 0;
            for (j = 0; j < 3u; j++) {
                xl += (osc_sine(vd_dph[2u * j]) * A[j]) >> 15;
                xr += (osc_sine(vd_dph[2u * j + 1u]) * A[j]) >> 15;
                vd_dph[2u * j] += inc[2u * j];
                vd_dph[2u * j + 1u] += inc[2u * j + 1u];
            }
            l[i] += (int32_t)(((int64_t)xl * g) >> 15);
            r[i] += (int32_t)(((int64_t)xr * g) >> 15);
        }
    }
    /* BOWL: 10 ms in, then each partial its own decay */
    if (vd_bt >= 0) {
        lit |= 1u << VM_BOWL;
        for (i = 0; i < n; i++, vd_bt++) {
            int32_t xl = 0, xr = 0;
            for (j = 0; j < 3u; j++) {
                int32_t e;
                if (vd_bt < FS / 100)
                    vd_be[j] = VD_BOWL_A[j] * VD_Q15(vd_bt, FS / 100);
                else
                    vd_be[j] = (int32_t)(((int64_t)vd_be[j] * VD_BOWL_K[j]) >> 30);
                e = vd_be[j] >> 15;
                xl += (osc_sine(vd_bph[2u * j]) * e) >> 15;
                xr += (osc_sine(vd_bph[2u * j + 1u]) * e) >> 15;
                vd_bph[2u * j] += vd_binc[2u * j];
                vd_bph[2u * j + 1u] += vd_binc[2u * j + 1u];
            }
            xl = (xl * 7) >> 5;                          /* (its level) */
            xr = (xr * 7) >> 5;
            l[i] += xl;
            r[i] += xr;
            sv[i] += (xl + xr) >> 2;
        }
        if (vd_bt > FS / 100 && vd_be[0] < (6 << 15))
            vd_bt = -1;
    }
    /* the tines */
    for (j = 0; j < VD_NT; j++) {
        vd_tine_t *v = &vd_tine[j];
        if (v->wait) {
            if ((v->wait -= (int32_t)n) > 0)
                continue;
            v->wait = 0;
            v->e = v->amp << 15;                         /* (struck: both partials at their start, Q30) */
            v->e2 = v->amp << 13;
            vauva_act = 255;
        }
        if (!v->e)
            continue;
        lit |= 1u << VM_CHIMES;
        for (i = 0; i < n; i++) {
            int32_t x = (int32_t)(((int64_t)osc_sine(v->ph) * (v->e >> 15)) >> 15) +
                        (int32_t)(((int64_t)osc_sine(v->ph2) * (v->e2 >> 15)) >> 15);
            v->ph += v->inc;
            v->ph2 += v->inc2;
            v->e = (int32_t)(((int64_t)v->e * VD_TK1) >> 30);
            v->e2 = (int32_t)(((int64_t)v->e2 * VD_TK2) >> 30);
            l[i] += (x * (32768 - v->pan)) >> 15;
            r[i] += (x * v->pan) >> 15;
            sv[i] += x >> 1;
        }
        if (v->e < (12 << 15))
            v->e = v->e2 = 0;
    }
    /* WAVE: up over 2.5 s, down over 4.5 s; the low-pass opens with it, the sound crossing from left to right */
    if (vd_wt >= 0) {
        int32_t t = vd_wt;
        lit |= 1u << VM_WAVE;
        for (i = 0; i < n; i++, t++) {
            int32_t e = t < VD_WAVE_IN    ? VD_Q15(t, VD_WAVE_IN)
                        : t < VD_WAVE_LEN ? VD_Q15(VD_WAVE_LEN - t, VD_WAVE_LEN - VD_WAVE_IN)
                                          : 0;
            int32_t c, pan = t < VD_WAVE_LEN ? VD_Q15(t, VD_WAVE_LEN) : 32767;
            e = e < 0 ? 0 : (e * (e >> 1)) >> 14;
            c = 900 + (e >> 4);                          /* (a one-pole low-pass, ~200 Hz .. ~2 kHz) */
            vd_wlp_l += ((vd_white(&vd_rng) - vd_wlp_l) * c) >> 15;
            vd_wlp_r += ((vd_white(&vd_rng2) - vd_wlp_r) * c) >> 15;
            l[i] += (int32_t)(((int64_t)vd_wlp_l * e * (40000 - pan / 2)) >> 31);
            r[i] += (int32_t)(((int64_t)vd_wlp_r * e * (24000 + pan / 2)) >> 31);
            sv[i] += (int32_t)(((int64_t)(vd_wlp_l + vd_wlp_r) * e) >> 18);
        }
        vd_wt = t >= VD_WAVE_LEN ? -1 : t;
    }
    /* SHH: noise through a wide band-pass around 2 kHz: 0.35 s in, held, 1 s out */
    if (vd_st >= 0) {
        int32_t t = vd_st;
        lit |= 1u << VM_SHH;
        for (i = 0; i < n; i++, t++) {
            int32_t e = t < VD_SHH_IN     ? VD_Q15(t, VD_SHH_IN)
                        : t < VD_SHH_HOLD ? 32768
                        : t < VD_SHH_LEN  ? VD_Q15(VD_SHH_LEN - t, VD_SHH_LEN - VD_SHH_HOLD)
                                          : 0;
            int32_t w = vd_white(&vd_rng), hp, x;
            e = e < 0 ? 0 : (e * (e >> 1)) >> 14;
            vd_slo += (6066 * vd_sbp) >> 15;             /* (a state-variable band-pass, fc ~1.3 kHz, wide) */
            hp = w - vd_slo - ((40000 * vd_sbp) >> 15);
            vd_sbp += (6066 * hp) >> 15;
            vd_sbp = vd_sbp > 98304 ? 98304 : vd_sbp < -98304 ? -98304 : vd_sbp;
            vd_slo = vd_slo > 98304 ? 98304 : vd_slo < -98304 ? -98304 : vd_slo;
            vd_shp += ((vd_sbp - vd_shp) * 12000) >> 15;   /* (softened above ~2.5 kHz) */
            x = (int32_t)(((int64_t)vd_shp * e) >> 16);
            l[i] += x;
            r[i] += x;
            sv[i] += x >> 2;
        }
        vd_st = t >= VD_SHH_LEN ? -1 : t;
    }
    vauva_lit = (uint8_t)lit;
}

/* ----------------------------------------------------------------- keys --- */
static void vauva_keys_block(void)
{
    uint32_t cur = fm1_in.notes, down = cur & ~vauva_keys, up = vauva_keys & ~cur, k;
    const vauva_sound_t *s = vauva_snd();
    int day = vauva_sound >= VS_MOON, moved = 0;
    vauva_keys = cur;
    for (k = 0; (down | up) && k < 27u; k++) {
        uint32_t p, dn = (down >> k) & 1u;
        if (!(((down | up) >> k) & 1u))
            continue;
        p = key_place(k);
        if (key_black(k)) {
            if (!dn)
                continue;
            if (p >= 5u)
                vauva_moment(p - 5u);
            else if (day)
                vauva_moment(p == 0u ? VM_CHIMES : p == 1u ? VM_STARS : p == 2u ? VM_WAVE : p == 3u ? VM_BOWL : VM_HEART);
            else {                                       /* a chord: it stays; the bed starts if it is off */
                vauva_idle = 0;
                vauva_chord(VAUVA_BLACK[p]);
                if (!vauva_run) {
                    vauva_quick = 1;
                    vauva_run = 1;
                }
            }
        } else if (dn) {                                 /* a note: the key's major scale as if in C; by day its
                                                          * pentatonic, from the home note up */
            int32_t note;
            if (day)
                note = 48 + vauva_shift() + 12 * (int32_t)(p / 5u) + VAUVA_PENTA[p % 5u];
            else
                note = 53 + (int32_t)k + vauva_shift();
            note += 12 * vauva_oct;
            note = note < 24 ? 24 : note > 100 ? 100 : note;
            if (vauva_knote[k])
                trk_note_off(&trk[VP_KEYS], vauva_knote[k]);
            vauva_knote[k] = (uint8_t)note;
            trk_note_on(&trk[VP_KEYS], (uint32_t)note, s->vel);
            vauva_act = 255;
            vauva_day_idle = 0;
            moved = 1;
        } else if (vauva_knote[k]) {
            trk_note_off(&trk[VP_KEYS], vauva_knote[k]);
            vauva_knote[k] = 0;
            moved = 1;
        }
    }
    if (moved)
        vauva_pad_update();                              /* (the chord makes room for the keys held) */
}

/* a / b in Q15 (a <= b) without a 64-bit divide: both halved alike until a << 15 fits */
static uint32_t vauva_q15(uint32_t a, uint32_t b)
{
    while (a >= 0x20000u) {
        a >>= 1;
        b >>= 1;
    }
    a = b ? (a << 15) / b : 32768u;
    return a > 32768u ? 32768u : a;
}

/* -------------------------------------------------------------- the bed --- */
#define VAUVA_CARRY (FS * 300u)                         /* KANTELE: five minutes carried, then the still pad */
static void vauva_figure(const vauva_sound_t *s, uint32_t pos)
{
    int32_t r = vauva_fold((int32_t)vauva_root + vauva_tone(vauva_cur, 0), s->pluck_lo);
    int32_t t3 = r + vauva_tone(vauva_cur, 1) - vauva_tone(vauva_cur, 0);
    int32_t t5 = r + vauva_tone(vauva_cur, 2) - vauva_tone(vauva_cur, 0);
    switch (s->figure) {
    case VB_SPARKLE:                                     /* now and then a high glass note from the chord */
        if ((pos == 0u && !(vauva_bars & 1u) && vauva_rand(100u) < 60u) || (pos == 3u && vauva_rand(100u) < 12u)) {
            int32_t c = vauva_rand(3u) == 0u ? r : vauva_rand(2u) ? t3 : t5;
            vauva_strike((uint32_t)(c + (vauva_rand(3u) == 0u ? 12 : 0)), 46u + vauva_rand(18u));
        }
        break;
    case VB_BOX: {                                       /* the music box turns the chord: an Alberti bass in 3/4 */
        static const uint8_t AL[6] = {0, 2, 1, 2, 1, 2};
        int32_t c = AL[pos % 6u] == 0u ? r : AL[pos % 6u] == 1u ? t3 : t5;
        vauva_strike((uint32_t)c, pos == 0u ? 70u : 54u + vauva_rand(6u));
        break;
    }
    case VB_KANTELE:                                     /* carried: a strum on the first beat, single strings after */
        if (vauva_sitting || (pos & 1u))
            break;
        if (pos == 0u) {
            vauva_later((uint32_t)r, 88u, 0u);
            vauva_later((uint32_t)t5, 74u, 40u);
            vauva_later((uint32_t)(r + 12), 66u, 80u);
        } else
            vauva_strike((uint32_t)(pos == 4u ? t5 : t3), pos == 4u ? 70u : 62u);
        break;
    case VB_ALBERTI: {                                   /* PIANO's left hand while the child plays: R 5 3 5 */
        static const uint8_t AL[4] = {0, 2, 1, 2};
        int32_t c = AL[pos % 4u] == 0u ? r : AL[pos % 4u] == 1u ? t3 : t5;
        vauva_strike((uint32_t)c, pos % 4u ? 48u : 56u);
        break;
    }
    }
}

static void vauva_tick(void)             /* an eighth note of the bed */
{
    const vauva_sound_t *s = vauva_snd();
    uint32_t per = 2u * s->meter, pos = vauva_eighth % per;
    if (!pos && vauva_eighth) {                          /* a new bar */
        if (vauva_bars < 255u)
            vauva_bars++;
        if (vauva_sound >= VS_MOON) {                    /* day: I and vi, four bars each */
            if (vauva_bars >= 4u)
                vauva_chord(vauva_cur ? 0u : 5u);
        } else if (vauva_idle >= FS * 60u && vauva_bars >= s->bars * (vauva_sitting ? 2u : 1u)) {   /* night: a
                                                          * minute untouched, it walks (sitting: half as fast) */
            uint32_t i;
            for (i = 0; i < 4u && VAUVA_LOOP[vauva_loop % 4u] != vauva_cur; i++)
                vauva_loop++;                            /* (from where the hands left it) */
            vauva_loop = (uint8_t)((vauva_loop + 1u) % 4u);
            vauva_chord(VAUVA_LOOP[vauva_loop]);
        }
    }
    if (s->heart && !(pos & 1u))                         /* HUSH: a heartbeat on every beat, as loud as the bed */
        vauva_heart((int32_t)(((int64_t)12000 * vauva_bed_q15) >> 15));
    if (s->figure != VB_ALBERTI || (vauva_bg_to && vauva_day_idle < FS * 8u))
        vauva_figure(s, pos);
    if (!(pos & 1u))
        vauva_heal();
    vauva_eighth++;
}

static void vauva_stop_notes(void)
{
    uint32_t k;
    vauva_hold(&vauva_pad, 0, 0, 0);
    vauva_hold(&vauva_bass, 0, 0, 0);
    for (k = 0; k < VAUVA_NQ; k++)
        vauva_qn[k] = 0;
}

static void vauva_player(uint32_t n)
{
    const vauva_sound_t *s = vauva_snd();
    int day = vauva_sound >= VS_MOON;
    int want = day ? vauva_day_idle < FS * 8u : vauva_run != 0;
    int32_t g;
    if (vauva_idle < 0xFFFFFFFFu - n)
        vauva_idle += n;
    if (vauva_day_idle < 0xFFFFFFFFu - n)
        vauva_day_idle += n;
    if (want && (!vauva_on || !vauva_bg_to)) {           /* on: from silence, or back during a fade out */
        if (!vauva_on) {
            vauva_on = 1;
            vauva_t = 0;
            vauva_eighth = 0;
            vauva_clock = 0;
            vauva_sitting = 0;
            vauva_bg = 0;
            if (vauva_deg < 0 || day || vauva_idle > FS * 60u)
                vauva_chord(0);
        }
        vauva_fade_to(&vauva_bg_to, &vauva_bg_step, DV_ONE, day ? 1500u : vauva_quick ? 3000u : 15000u);
        vauva_quick = 0;
        vauva_pad_update();
        vauva_seen++;
    } else if (!want && vauva_on && vauva_bg_to)         /* off: a fade out first */
        vauva_fade_to(&vauva_bg_to, &vauva_bg_step, 0, day ? 3000u : 8000u);
    if (!vauva_on)
        return;
    vauva_ramp(&vauva_bg, vauva_bg_to, vauva_bg_step, n);
    if (!vauva_bg && !vauva_bg_to) {                     /* faded out: the bed stops (its tails ring on) */
        vauva_on = 0;
        vauva_stop_notes();
        vauva_seen++;
        return;
    }
    vauva_t += n;
    vauva_secs = vauva_t / FS;
    {   /* the timer (night): the last third, at most ten minutes, fades out (the square of a straight line) and
         * slows a little (MUSIC BOX: winding down); at its end the bed stops. The delta hum's beat slows from 4 to 1.5
         * a second over the first two thirds */
        uint32_t total = (uint32_t)vauva_timer * 60u, fade = total / 3u > 600u ? 600u : total / 3u, slow = 0;
        uint32_t now = vauva_t, end = total * (uint32_t)FS, from = (total - fade) * (uint32_t)FS;   /* (< 2^28) */
        uint32_t six;
        vauva_tg = 32768;
        if (!day && now >= end) {
            vauva_run = 0;
            vauva_bg = vauva_bg_to = 0;
            vauva_on = 0;
            vauva_stop_notes();
            vauva_seen++;
            return;
        }
        if (!day && now > from) {
            uint32_t q = vauva_q15(end - now, end - from);   /* 1 .. 0, Q15 */
            vauva_tg = (int32_t)((q * q) >> 15);
            slow = 32768u - q;                           /* 0 .. 1 */
        }
        {
            uint32_t two = end / 3u * 2u;
            uint32_t p = day ? 0u : now >= two ? 32768u : vauva_q15(now, two);
            vauva_beat_q16 = (4u << 16) - p * 5u;        /* 4 .. 1.5 Hz, Q16 */
        }
        if (s->figure == VB_KANTELE && !vauva_sitting && vauva_t >= VAUVA_CARRY) {
            vauva_sitting = 1;                           /* carried: now sit, the still pad */
            vauva_pad_update();
            vauva_seen++;
        }
        vauva_clock -= (int32_t)n;
        while (vauva_clock <= 0) {                       /* an eighth: 30 / bpm s, slowing by 10 % (the box 30 %) */
            uint32_t bq = (uint32_t)vauva_bpm * 256u;
            bq -= bq * (slow >> 3) * (s->figure == VB_BOX ? 3u : 1u) / 40960u;
            six = (uint32_t)FS * 30u * 256u / bq;
            vauva_clock += (int32_t)six;
            vauva_tick();
        }
    }
    g = (int32_t)(((int64_t)vauva_bg * vauva_bg) >> 24);   /* (the fade's square: gentle at its start) */
    g = (int32_t)(((int64_t)(g >> 9) * vauva_tg) >> 15);   /* Q15 */
    vauva_bed_q15 = g;
    vauva_glow = (uint16_t)(g > 32767 ? 32767 : g);
}

/* the parts' levels (fx.c mix_part: x vauva_pgain[part], Q15): the bed's parts follow its fade, the keys play as they
 * are (only a sound change's dip, on the whole sound) */
static void vauva_levels(void)
{
    int32_t g = vauva_on ? vauva_bed_q15 : 0;
    vauva_pgain[VP_PAD] = g;
    vauva_pgain[VP_BASS] = g;
    vauva_pgain[VP_PLUCK] = vauva_sound >= VS_MOON ? 32768 : g;   /* (by day part 3 is PIANO's left hand: its own) */
    vauva_pgain[VP_KEYS] = 32768;
}

/* the whole sound (audio.c audio_block, after the mix): a sound change dips it out and back */
static void vauva_gain_block(int32_t *out, uint32_t n)
{
    uint32_t i;
    if (vauva_dip == DV_ONE && vauva_dip_to == DV_ONE)
        return;
    for (i = 0; i < n; i++) {
        int32_t g;
        vauva_ramp(&vauva_dip, vauva_dip_to, vauva_dip_step, 1u);
        g = (int32_t)(((int64_t)vauva_dip * vauva_dip) >> 33);   /* Q15, its square */
        out[2u * i] = (int32_t)(((int64_t)out[2u * i] * g) >> 15);
        out[2u * i + 1u] = (int32_t)(((int64_t)out[2u * i + 1u] * g) >> 15);
    }
}

static void vauva_xf(void)               /* a sound change: out, the UI loads at silence, back in */
{
    if (vauva_resync) {                                  /* the new sounds are in: what the parts held is gone */
        uint32_t k;
        vauva_resync = 0;
        vauva_pad.n = vauva_bass.n = 0;
        memset(vauva_sn, 0, sizeof vauva_sn);
        memset(vauva_qn, 0, sizeof vauva_qn);
        for (k = 0; k < 27u; k++)
            vauva_knote[k] = 0;
        vauva_keys = fm1_in.notes;                       /* (keys held through the change: silent until pressed again) */
        if (vauva_sound >= VS_MOON) {                    /* (to the day side: the night's bed ends) */
            vauva_run = 0;
            vauva_on = 0;
            vauva_bg = vauva_bg_to = 0;
        }
        vauva_pad_update();
        vauva_fade_to(&vauva_dip_to, &vauva_dip_step, DV_ONE, vauva_on ? 1500u : 250u);
        vauva_dip_in = 1;
    }
    if (vauva_xf_req && !vauva_xf_ready) {
        if (vauva_dip_to)
            vauva_fade_to(&vauva_dip_to, &vauva_dip_step, 0, vauva_on ? 700u : 150u);
        else if (!vauva_dip)
            vauva_xf_ready = 1;
    }
}

/* each audio block, before the voices */
static void vauva_block(uint32_t n)
{
    if (kb_boot_hold) {                                  /* (main.c: under the splash the keys are silent) */
        vauva_keys = fm1_in.notes;
        return;
    }
    vauva_xf();
    vauva_strikes_block(n);
    if (!vauva_xf_req)
        vauva_keys_block();
    vauva_player(n);
    vauva_levels();
}
