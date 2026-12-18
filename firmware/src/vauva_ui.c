/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Dominik Siemon */
/* VAUVA: the panel and the screen (the main loop). With FELUCCA_VAUVA, felucca.c (and the browser build) call these in
 * place of Felucca's ui_input / ui_leds / ui_draw / draw_splash; Felucca's UI is still built (main.c's crash, update
 * and UBOOT screens use its drawing) but never runs. One page, no menus: every control does one thing (VAUVA.md).
 *   PRESETS    the sound: five for the night (moon), four for the day (sun). Crossing takes three clicks in a row
 *   PLAY       the bed on / off (night)
 *   KNOB 1..4  TEMPO, SHH, KEY (the twelve keys at A = 432 Hz, then the solfeggio tones), TIMER
 *   ALGORITHM  DELTA, the binaural hum
 *   OCT- OCT+  the keys an octave down / up
 * The keys and the music run in the audio ISR (vauva_play.c). */

#define VAUVA_PALETTE 4u                 /* ui_palettes.h VIOLET: Felucca's text ramps in colour (GREY is grey) */

/* ---------------------------------------------------------------- keys --- */
/* KEY: 0..11 the keys at A = 432 Hz (-32 cents); then the solfeggio tones as the home note: the nearest key, the whole
 * instrument retuned by at most 50 cents so its home note lands on the tone (an octave of it) */
static const struct { uint16_t hz; uint8_t root; int8_t cents; } VAUVA_SOLF[9] = {
    {174, 5, -6}, {285, 1, 48}, {396, 7, 18}, {417, 8, 7}, {528, 0, 16},
    {639, 3, 46}, {741, 6, 2}, {852, 8, 44}, {963, 11, -44},
};
#define VK_N 21u
#define VK_528 16u
static const char *const VAUVA_KEYNAME[12] = {"C", "C#", "D", "Eb", "E", "F", "F#", "G", "Ab", "A", "Bb", "B"};
static const uint8_t VAUVA_TIMERS[4] = {15, 30, 45, 60};

typedef struct { uint8_t key, bpm, shh, delta; } vauva_mem_t;   /* what each sound remembers */
static vauva_mem_t vauva_mem[VS_N];
static uint8_t vauva_ready;
static uint8_t vauva_next;               /* the sound PRESETS has turned to (shown at once, loaded after the dip) */
static uint8_t vauva_loaded = 0xFF;      /* the sound the parts hold */
static uint8_t vauva_key_now = 0xFF;     /* the key the parts are tuned to */
static uint8_t vauva_timer_i = 1;        /* TIMER: VAUVA_TIMERS[] */
static uint8_t vauva_cross;              /* PRESETS at the border between night and day: clicks so far */
static uint32_t vauva_edge_ms;           /* .. and since when it has rested there (a spin stops at the border) */
static uint32_t vauva_cross_ms, vauva_key_ms, vauva_pill_ms;
static const char *vauva_pill;           /* a word over the picture for a moment */
static uint8_t vauva_redraw = 1, vauva_head = 1, vauva_cells = 0xF, vauva_status = 1;

static void vauva_tune(uint32_t key)     /* the key: its home note, the whole instrument's tuning */
{
    int32_t c = key < 12u ? -32 : VAUVA_SOLF[key - 12u].cents;
    song.g[G_TUNE] = (int16_t)c;                         /* (voice.c track_render: every part, in cents) */
    vauva_tune_q16 = (uint32_t)(65536 + (c * 37855 + c * c * 11) / 1000);   /* 2 ^ (c / 1200), Q16 */
    vauva_root = (uint8_t)(key < 12u ? key : VAUVA_SOLF[key - 12u].root);
    vauva_key_now = (uint8_t)key;
}

/* part t to sound d; a part not used is left quiet */
static void vauva_part(track_t *t, const vauva_part_t *d, uint8_t rev)
{
    if (!d->level) {
        t->p[P_LEVEL] = 0;
        return;
    }
    set_engine_of(t, d->engine);
    apply_preset_to(t, d->preset);
    t->p[P_VOICE] = V_POLY;
    t->p[P_MUTE] = 0;
    t->p[P_PAN] = 0;
    t->p[P_LEVEL] = d->level;
    if (d->atk)
        t->p[P_ATK] = d->atk;
    if (d->rel)
        t->p[P_REL] = d->rel;
    t->p[P_REV] = rev;
    t->p[P_DLY] = 0;
}

/* the sound: its four parts, the room, its key; then the ISR starts again from silence (vauva_resync) */
static void vauva_load(uint32_t s)
{
    const vauva_sound_t *d = &VAUVA_SOUNDS[s % VS_N];
    const vauva_mem_t *m = &vauva_mem[s % VS_N];
    vauva_part(&trk[VP_PAD], &d->pad, 56);
    vauva_part(&trk[VP_KEYS], &d->keys, 40);
    vauva_part(&trk[VP_PLUCK], &d->pluck, 60);
    vauva_part(&trk[VP_BASS], &d->bass, 12);
    trk[VP_PAD].p[P_CHOR] = 40;                          /* (the pad a little wide) */
    trk[VP_PAD].p[P_SPRD] = 40;
    song.g[G_RTYPE] = 2;                                 /* HALL, large and soft */
    song.g[G_RSIZE] = 104;
    song.g[G_RDAMP] = 76;
    vauva_tune(m->key);
    vauva_bpm = m->bpm;
    vauva_shh = m->shh;
    vauva_delta = m->delta;
    vauva_sound = (uint8_t)(s % VS_N);
    vauva_loaded = (uint8_t)(s % VS_N);
    vauva_head = 1;
    vauva_cells = 0xF;
    vauva_status = 1;
    vauva_seen++;
}

static int32_t vauva_turn(uint32_t role) /* a list knob: one step per turn, whatever its speed */
{
    int32_t s = panel_enc(role);
    return s > 0 ? 1 : s < 0 ? -1 : 0;
}
static uint8_t vauva_step(uint8_t v, int32_t s, int32_t lo, int32_t hi)
{
    int32_t x = (int32_t)v + s;
    return (uint8_t)(x < lo ? lo : x > hi ? hi : x);
}
static void vauva_say(const char *s)
{
    vauva_pill = s;
    vauva_pill_ms = fm1_ms;
}

static void vauva_input(void)
{
    uint32_t pressed = fm1_input_edges(0), i;
    int32_t s;
    vauva_mem_t *m;
    fm1_input_note_edges();                              /* (the keys are vauva_play.c's) */
    if (!vauva_ready) {                                  /* first pass: after the boot and any autosave restore */
        vauva_ready = 1;
        palette_set(VAUVA_PALETTE);                      /* (a colour theme: GREY would turn every mix grey) */
        perf_latch_on = 0;
        perf_mask = 0;
        for (i = 0; i < VS_N; i++) {
            vauva_mem[i].key = i == VS_HUM ? VK_528 : 2u;   /* (D at 432; HUM on 528) */
            vauva_mem[i].bpm = VAUVA_SOUNDS[i].bpm;
            vauva_mem[i].shh = VAUVA_SOUNDS[i].shh;
            vauva_mem[i].delta = VAUVA_SOUNDS[i].delta;
        }
        vauva_timer = VAUVA_TIMERS[vauva_timer_i];
        vauva_load(vauva_next);
    }
    m = &vauva_mem[vauva_next];
    if ((s = vauva_turn(EN_PRESET)) != 0) {              /* the sound. Across the border between night and day:
                                                          * a spin stops there; rested there, three clicks */
        int32_t nx = (int32_t)vauva_next + s;
        if ((vauva_next == VS_MOON - 1u && s > 0) || (vauva_next == VS_MOON && s < 0)) {
            static const char *const MORE[2][3] = {{"TO THE DAY: 3 CLICKS", "TO THE DAY: 2 MORE", "TO THE DAY: 1 MORE"},
                                                   {"TO THE NIGHT: 3 CLICKS", "TO THE NIGHT: 2 MORE",
                                                    "TO THE NIGHT: 1 MORE"}};
            nx = vauva_next;
            if (fm1_ms - vauva_edge_ms < 600u) {         /* still turning: wait for a rest */
                vauva_edge_ms = fm1_ms;
                vauva_cross = 0;
            } else {
                if (fm1_ms - vauva_cross_ms > 1500u)
                    vauva_cross = 0;
                vauva_cross_ms = fm1_ms;
                if (++vauva_cross >= 3u) {
                    vauva_cross = 0;
                    nx = (int32_t)vauva_next + s;
                }
            }
            if (nx == (int32_t)vauva_next)
                vauva_say(MORE[s < 0][vauva_cross]);
        }
        nx = nx < 0 ? 0 : nx >= (int32_t)VS_N ? (int32_t)VS_N - 1 : nx;
        if (nx != vauva_next) {
            vauva_next = (uint8_t)nx;
            vauva_edge_ms = fm1_ms;
            vauva_head = 1;
            vauva_cells = 0xF;
            vauva_status = 1;
        }
    }
    if ((s = panel_enc(EN_K1)) != 0) {                   /* TEMPO: 50 .. 120 */
        m->bpm = vauva_step(m->bpm, s, 50, 120);
        if (vauva_loaded == vauva_next)
            vauva_bpm = m->bpm;
        vauva_cells |= 1u;
    }
    if ((s = vauva_turn(EN_K2)) != 0) {                  /* SHH: 0 .. 10 */
        m->shh = vauva_step(m->shh, s, 0, 10);
        if (vauva_loaded == vauva_next)
            vauva_shh = m->shh;
        vauva_cells |= 2u;
    }
    if ((s = vauva_turn(EN_K3)) != 0) {                  /* KEY: applied when the knob rests (a dip, then the key) */
        m->key = vauva_step(m->key, s, 0, VK_N - 1);
        vauva_key_ms = fm1_ms;
        vauva_cells |= 4u;
        vauva_status = 1;
    }
    if ((s = vauva_turn(EN_K4)) != 0) {                  /* TIMER: 15 30 45 60 */
        vauva_timer_i = vauva_step(vauva_timer_i, s, 0, 3);
        vauva_timer = VAUVA_TIMERS[vauva_timer_i];
        vauva_cells |= 8u;
    }
    if ((s = vauva_turn(EN_ALGO)) != 0) {                /* DELTA: 0 .. 10 */
        m->delta = vauva_step(m->delta, s, 0, 10);
        if (vauva_loaded == vauva_next)
            vauva_delta = m->delta;
        vauva_status = 1;
    }
    /* a new sound, or a new key at rest: dip out, load at silence, back in (vauva_play.c vauva_xf) */
    if (!vauva_xf_req && (vauva_next != vauva_loaded || (m->key != vauva_key_now && fm1_ms - vauva_key_ms > 400u)))
        vauva_xf_req = 1;
    if (vauva_xf_ready) {
        vauva_load(vauva_next);
        vauva_xf_req = 0;
        vauva_xf_ready = 0;
        vauva_resync = 1;
    }
    if ((pressed >> panel.btn[B_PLAY]) & 1u && vauva_next < VS_MOON) {
        vauva_run = !vauva_run;
        vauva_status = 1;
    }
    if ((pressed >> panel.btn[B_OCTDN]) & 1u && vauva_oct > -1) {
        vauva_oct--;
        vauva_status = 1;
    }
    if ((pressed >> panel.btn[B_OCTUP]) & 1u && vauva_oct < 1) {
        vauva_oct++;
        vauva_status = 1;
    }
    {   /* a moment started: its name a moment */
        static uint8_t seen;
        if (seen != vauva_moment_seen) {
            seen = vauva_moment_seen;
            if (vauva_moment_last < VM_N)
                vauva_say(VAUVA_MOMENT[vauva_moment_last]);
        }
    }
}

/* -------------------------------------------------------------- LEDs --- */
/* dim, never flashing: every key faintly lit (DIM LO, ~1/60); white keys while held; the chord sounding; the moments
 * while they sound; PLAY green while the bed plays, breathing slowly while it rests; OCT- / OCT+ while shifted. At
 * night "lit" is the steady mid level (~8 %, fm1_input.h), by day fully lit */
static void vauva_leds(void)
{
    uint8_t nl[FM1_NCOL] = {0}, nd[FM1_NCOL] = {0}, nb[FM1_NCOL] = {0};
    static uint8_t ready;
    uint32_t k, c, night = vauva_next < VS_MOON;
    if (fm1_led_anim_on())
        return;
    if (!ready) {
        led_pos_init();
        ready = 1;
    }
    for (k = 0; k < 27u; k++) {
        uint32_t p = key_place(k), on = (fm1_in.notes >> k) & 1u;
        if (key_black(k)) {
            if (p < 5u && night)
                on |= vauva_on && vauva_deg == (int8_t)VAUVA_BLACK[p];
            else if (p >= 5u)
                on |= (vauva_lit >> (p - 5u)) & 1u;
        }
        led_put(nl, 14u + k, (int)on);
        led_put(nd, 14u + k, 1);
    }
    led_put(nl, panel.btn[B_OCTDN], vauva_oct < 0);
    led_put(nl, panel.btn[B_OCTUP], vauva_oct > 0);
    if (night) {
        if (vauva_on)
            nl[LED_PLAY_GREEN >> 3] |= (uint8_t)(1u << (LED_PLAY_GREEN & 7u));
        else
            led_put(nb, panel.btn[B_PLAY], 1);
    }
    fm1_led_dim_level(1);
    for (c = 0; c < FM1_NCOL; c++) {
        fm1_led_breath[c] = nb[c];
        if (night) {                                     /* (mid: the glow under it, the caller sets both) */
            fm1_led_dim[c] = (uint8_t)(nd[c] | nl[c]);
            fm1_led_mid[c] = nl[c];
            fm1_led[c] = 0;
        } else {
            fm1_led_dim[c] = (uint8_t)(nd[c] & ~nl[c]);
            fm1_led_mid[c] = 0;
            fm1_led[c] = nl[c];
        }
    }
}

/* ------------------------------------------------------------ screen --- */
/* One page, dark and soft: nothing white, nothing bright, nothing flashing (VAUVA.md rule 5).
 *     4  the sound's name, moon or sun, the nine sounds as dots
 *    40  the picture: a moon (a sun by day) that glows with the bed, little lights for the moments
 *   150  the chord, or what the bed is doing
 *   178  the four knobs: TEMPO SHH KEY TIMER
 *   222  the tuning, DELTA, the octave, the time */
#define D_BG RGB(10, 12, 28)
#define D_TEXT RGB(206, 200, 236)
#define D_MID RGB(132, 130, 182)
#define D_DIM RGB(44, 48, 86)
#define D_MOON RGB(232, 212, 162)
#define D_SUN RGB(240, 176, 104)
#define D_ROSE RGB(214, 136, 162)
#define D_SKY RGB(118, 160, 216)
#define D_MINT RGB(136, 200, 180)
#define PIC_Y 40u
#define PIC_H 104u

/* colour c at strength a / 32 over the background */
static uint16_t d_tone(uint16_t c, uint32_t a)
{
    uint32_t pct = a * 100u / 32u;
    return pct >= 100u ? c : ux_mix(D_BG, c, (int32_t)pct);
}
/* a solid disc of radius r, its edge smoothed over a pixel */
static void d_disc(int32_t cx, int32_t cy, int32_t r, uint16_t c, uint32_t a)
{
    int32_t x, y, r2 = r * r, ri = (r - 1) * (r - 1);
    uint16_t t = d_tone(c, a);
    for (y = -r; y <= r; y++)
        for (x = -r; x <= r; x++) {
            int32_t d = x * x + y * y, px = cx + x, py = cy + y + cv_oy;
            if (d > r2 || (uint32_t)px >= cv_w || (uint32_t)py >= cv_h)
                continue;
            if (d <= ri)
                cv_px[(uint32_t)py * cv_w + (uint32_t)px] = swap16(t);
            else
                cv_px[(uint32_t)py * cv_w + (uint32_t)px] =
                    swap16(ux_mix(swap16(cv_px[(uint32_t)py * cv_w + (uint32_t)px]), t, 50));
        }
}

static void vauva_key_text(char *b, uint32_t key)   /* "D" or "528" */
{
    const char *s;
    uint32_t n = 0;
    if (key < 12u)
        for (s = VAUVA_KEYNAME[key]; *s; s++)
            b[n++] = *s;
    else {
        uint32_t hz = VAUVA_SOLF[key - 12u].hz;
        b[n++] = (char)('0' + hz / 100u);
        b[n++] = (char)('0' + hz / 10u % 10u);
        b[n++] = (char)('0' + hz % 10u);
    }
    b[n] = 0;
}
static void vauva_num(char *b, uint32_t v)
{
    uint32_t n = 0;
    if (v >= 100u)
        b[n++] = (char)('0' + v / 100u);
    if (v >= 10u)
        b[n++] = (char)('0' + v / 10u % 10u);
    b[n++] = (char)('0' + v % 10u);
    b[n] = 0;
}

static void vauva_draw_head(void)
{
    const vauva_sound_t *d = &VAUVA_SOUNDS[vauva_next % VS_N];
    uint32_t i, night = vauva_next < VS_MOON;
    cv_begin(240, 30, D_BG);
    if (night) {                                         /* a crescent */
        d_disc(17, 14, 9, D_MOON, 22);
        d_disc(21, 11, 8, D_BG, 32);
    } else
        d_disc(17, 14, 8, D_SUN, 22);
    cv_text(34, 5, &AF_M, d->name, D_TEXT);
    for (i = 0; i < VS_N; i++) {                         /* the nine, a gap between night and day */
        int32_t x = 158 + (int32_t)i * 8 + (i >= VS_MOON ? 6 : 0);
        uint16_t c = i == vauva_next ? (i < VS_MOON ? D_MOON : D_SUN) : D_DIM;
        d_disc(x, 15, i == vauva_next ? 3 : 2, c, i == vauva_next ? 24u : 32u);
    }
    cv_rect(8, 29, 224, 1, D_DIM);
    cv_blit(0, 4);
}

/* the picture: a moon (a sun by day) glowing with the bed; faint stars; the moments as small lights */
static const uint8_t VAUVA_STAR[9][2] = {{24, 18}, {54, 70}, {38, 92}, {200, 22}, {214, 66}, {186, 90}, {70, 12},
                                         {168, 8}, {226, 44}};
static void vauva_draw_pic(void)
{
    uint32_t i, night = vauva_next < VS_MOON, g = vauva_glow, act = vauva_act;
    int32_t cx = 120, cy = (int32_t)PIC_H / 2, r = 26 + (int32_t)(g * 10u >> 15);
    uint32_t a = 10u + (g * 12u >> 15) + (act >> 5);
    cv_begin(240, PIC_H, D_BG);
    for (i = 0; i < 9u; i++)
        d_disc(VAUVA_STAR[i][0], VAUVA_STAR[i][1], 1, night ? D_MOON : D_SUN, 6u + ((vauva_lit >> (i % 6u)) & 1u) * 14u);
    d_disc(cx, cy, r + 10, night ? D_MOON : D_SUN, 2u + (g * 3u >> 15));   /* the halo */
    d_disc(cx, cy, r + 4, night ? D_MOON : D_SUN, 4u + (g * 4u >> 15));
    d_disc(cx, cy, r, night ? D_MOON : D_SUN, a > 24u ? 24u : a);
    if (night)
        d_disc(cx + r / 3, cy - r / 4, r - 3, D_BG, 32);   /* (a crescent) */
    if (vauva_pill && fm1_ms - vauva_pill_ms < 1600u)
        cv_text(120 - text_w(&AF_S, vauva_pill) / 2, (int32_t)PIC_H - 16, &AF_S, vauva_pill, D_MID);
    else
        vauva_pill = 0;
    cv_blit(0, PIC_Y);
    if (vauva_act > 8u)
        vauva_act = (uint8_t)(vauva_act - 8u);
    else
        vauva_act = 0;
}

static void vauva_draw_line(void)        /* the chord, or what the bed is doing */
{
    static const char *const ROMAN[7] = {"I", "II", "III", "IV", "V", "VI", "VII"};
    char b[24];
    const char *s = b;
    uint32_t night = vauva_next < VS_MOON;
    if (vauva_xf_req)
        s = "";
    else if (night && !vauva_on)
        s = "PRESS PLAY OR A CHORD";
    else if (!night && !vauva_on)
        s = "PLAY ME";
    else {
        uint32_t n = 0;
        const char *t = vauva_deg >= 0 ? ROMAN[vauva_deg % 7] : "";
        if (VAUVA_SOUNDS[vauva_next].figure == VB_KANTELE)
            for (t = vauva_sitting ? "SIT   " : "CARRY   "; *t; t++)
                b[n++] = *t;
        for (t = vauva_deg >= 0 ? ROMAN[vauva_deg % 7] : ""; *t; t++)
            b[n++] = *t;
        b[n] = 0;
    }
    draw_text_line(0, 150, 240, &AF_M, s, vauva_on ? D_TEXT : D_MID, D_BG, 1);
}

static void vauva_draw_cell(uint32_t i)  /* a knob: its name, its value */
{
    static const char *const NAME[4] = {"TEMPO", "SHH", "KEY", "TIMER"};
    static const uint16_t COL[4] = {D_SKY, D_MINT, D_MOON, D_ROSE};
    const vauva_mem_t *m = &vauva_mem[vauva_next % VS_N];
    char b[8];
    if (i == 0u)
        vauva_num(b, m->bpm);
    else if (i == 1u)
        vauva_num(b, m->shh);
    else if (i == 2u)
        vauva_key_text(b, m->key);
    else
        vauva_num(b, vauva_timer);
    cv_begin(58, 40, D_BG);
    cv_text(29 - text_w(&AF_S, NAME[i]) / 2, 0, &AF_S, NAME[i], D_MID);
    cv_text(29 - text_w(&AF_M, b) / 2, 17, &AF_M, b, COL[i]);
    cv_blit(2u + i * 59u, 178);
}

static void vauva_draw_status(void)      /* the tuning, DELTA, the octave, the time */
{
    const vauva_mem_t *m = &vauva_mem[vauva_next % VS_N];
    char b[40], v[8];
    uint32_t n = 0;
    const char *s;
    for (s = m->key < 12u ? "A 432 HZ" : "SOLFEGGIO"; *s; s++)
        b[n++] = *s;
    for (s = "   DELTA "; *s; s++)
        b[n++] = *s;
    vauva_num(v, m->delta);
    for (s = m->delta ? v : "OFF"; *s; s++)
        b[n++] = *s;
    if (vauva_oct)
        for (s = vauva_oct < 0 ? "   OCT -1" : "   OCT +1"; *s; s++)
            b[n++] = *s;
    b[n] = 0;
    cv_begin(240, 16, D_BG);
    cv_rect(8, 0, 224, 1, D_DIM);
    cv_text(8, 3, &AF_S, b, D_MID);
    if (vauva_on && vauva_next < VS_MOON) {              /* minutes played of the timer's */
        uint32_t mn = vauva_secs / 60u;
        n = 0;
        vauva_num(v, mn);
        for (s = v; *s; s++)
            b[n++] = *s;
        b[n++] = '/';
        vauva_num(v, vauva_timer);
        for (s = v; *s; s++)
            b[n++] = *s;
        b[n] = 0;
        cv_text_r(232, 3, &AF_S, b, D_MID, D_BG);
    }
    cv_blit(0, 222);
}

/* the splash (main.c, in place of Felucca's): a crescent, VAUVA, a line */
static void vauva_splash(void)
{
    palette_set(VAUVA_PALETTE);
    lcd_fill(0, 0, 240, 240, D_BG);
    cv_begin(240, 120, D_BG);
    d_disc(120, 40, 24, D_MOON, 22);
    d_disc(130, 33, 22, D_BG, 32);
    d_disc(84, 22, 1, D_MOON, 12);
    d_disc(160, 56, 1, D_MOON, 12);
    cv_text(120 - text_w(&AF_L, "VAUVA") / 2, 76, &AF_L, "VAUVA", D_TEXT);
    cv_blit(0, 40);
    draw_text_line(0, 176, 240, &AF_S, "LULLABIES AND FIRST MUSIC", D_MID, D_BG, 1);
    draw_text_line(0, 196, 240, &AF_S, "FOR THE FM-1", D_DIM, D_BG, 1);
}

static void vauva_draw(void)
{
    static uint8_t seen = 0xFF, frame, on, sit, xf;
    static uint32_t secs, last_pill;
    uint32_t i;
    if (vauva_redraw) {
        lcd_fill(0, 0, 240, 240, D_BG);
        vauva_redraw = 0;
        vauva_head = 1;
        vauva_cells = 0xF;
        vauva_status = 1;
        seen = (uint8_t)(vauva_seen + 1u);
    }
    if (vauva_head) {
        vauva_head = 0;
        vauva_draw_head();
    }
    for (i = 0; i < 4u; i++)
        if ((vauva_cells >> i) & 1u) {
            vauva_cells &= (uint8_t)~(1u << i);
            vauva_draw_cell(i);
        }
    if (seen != vauva_seen || on != vauva_on || sit != vauva_sitting || xf != vauva_xf_req) {
        seen = vauva_seen;
        on = vauva_on;
        sit = vauva_sitting;
        xf = vauva_xf_req;
        vauva_draw_line();
        vauva_status = 1;
    }
    if (vauva_status || secs / 60u != vauva_secs / 60u) {
        vauva_status = 0;
        secs = vauva_secs;
        vauva_draw_status();
    }
    if (++frame >= 2u || last_pill != vauva_pill_ms) {   /* the picture, ~15 frames a second */
        frame = 0;
        last_pill = vauva_pill_ms;
        vauva_draw_pic();
    }
}
