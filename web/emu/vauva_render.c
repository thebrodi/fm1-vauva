/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Dominik Siemon */
/* VAUVA, heard without a browser: the browser build (felucca_web.c) compiled natively, playing a scripted night (and a
 * little day) into a 16-bit stereo WAV; each part's peak and loudness printed, and the screen saved at moments as
 * raw RGB565 (240 x 240) for tools to turn into pictures.
 *   cc -O2 -ffp-contract=off -w -Ibuild/gen -Ifirmware/src -Ifirmware/hal -Ifirmware/bsp/chip -Ifirmware/bsp/boards/fm1 \
 *      -o build/vauva_render web/emu/vauva_render.c -lm
 *   build/vauva_render OUT.wav [SHOTS_DIR] */
#include "felucca_web.c"

static FILE *out;
static const char *shots;
static uint32_t frames, sec_frames;
static double sum2, peak, sec_sum2, sec_peak;

static void render(double ms)
{
    uint32_t n = (uint32_t)(ms * 44.1 + 0.5), k, i;
    for (k = 0; k < n; k += 128u) {
        uint32_t m = n - k < 128u ? n - k : 128u;
        web_render(m);
        for (i = 0; i < m; i++) {
            float s[2] = {out_l[i], out_r[i]};
            int16_t q[2];
            uint32_t c;
            for (c = 0; c < 2u; c++) {
                double a = s[c] < 0 ? -s[c] : s[c];
                peak = a > peak ? a : peak;
                sec_peak = a > sec_peak ? a : sec_peak;
                sum2 += (double)s[c] * s[c];
                sec_sum2 += (double)s[c] * s[c];
                q[c] = (int16_t)(s[c] > 1.0f ? 32767 : s[c] < -1.0f ? -32767 : s[c] * 32767.0f);
            }
            if (out)
                fwrite(q, sizeof q, 1, out);
            frames++;
            sec_frames++;
        }
    }
}
static void put32(uint32_t v) { fputc(v & 255, out); fputc(v >> 8 & 255, out); fputc(v >> 16 & 255, out); fputc(v >> 24, out); }
static void put16(uint32_t v) { fputc(v & 255, out); fputc(v >> 8 & 255, out); }

static const char *sec_name;
static void mark(const char *what)       /* the section before: its peak and loudness; then the next */
{
    if (sec_name && sec_frames)
        printf("        peak %6.1f dBFS   rms %6.1f dBFS\n", 20.0 * log10(sec_peak + 1e-9),
               10.0 * log10(sec_sum2 / (2.0 * sec_frames) + 1e-12));
    sec_name = what;
    sec_frames = 0;
    sec_sum2 = sec_peak = 0;
    if (what)
        printf("%6.1f s  %s\n", frames / (double)FS, what);
}
static void shot(const char *name)
{
    char p[512];
    FILE *f;
    if (!shots)
        return;
    snprintf(p, sizeof p, "%s/%s.rgb565", shots, name);
    if ((f = fopen(p, "wb"))) {
        fwrite(web_screen(), 2, 240 * 240, f);
        fclose(f);
    }
}

/* key k (from F3 = 0): white keys at C positions 7, 9, 11, 12, 14 ..; black keys by place */
static const uint8_t BLACK[11] = {1, 3, 5, 8, 10, 13, 15, 17, 20, 22, 25};
static void key_down(uint32_t mask) { web_keys(mask); render(30); }
static void tap(uint32_t k, double hold)
{
    web_keys(1u << k);
    render(hold);
    web_keys(0);
    render(30);
}
static void button(uint32_t b)
{
    web_buttons(1u << b);
    render(30);
    web_buttons(0);
    render(30);
}
static void turn(uint32_t role, int32_t n)
{
    web_enc(role, n);
    render(40);
}
/* a little tune on the white keys (C positions: C4 = key 7): "do re mi re do", slow */
static void melody(void)
{
    static const uint8_t K[8] = {7, 9, 11, 9, 7, 4, 7, 7};
    uint32_t i;
    for (i = 0; i < 8u; i++)
        tap(K[i], 650);
}
static void sound_to(uint32_t s)
{
    while (vauva_next < s)
        turn(EN_PRESET, 1);
    while (vauva_next > s)
        turn(EN_PRESET, -1);
    render(2500);                        /* (the dip, the load, back in) */
}

/* the timer: KANTELE (carry, then sit) with TIMER 15 and DELTA 4, a minute at a time: the level, the tempo, the
 * delta beat, and silence at the end */
static int timer_test(void)
{
    uint32_t m;
    web_nor_erase();
    web_boot();
    render(2000);
    sound_to(VS_KANTELE);
    turn(EN_K4, -1);                     /* (TIMER 30 -> 15) */
    for (m = 0; m < 4u; m++)
        turn(EN_ALGO, 1);                /* (DELTA 4) */
    button(B_PLAY);
    for (m = 0; m <= 16u; m++) {
        sec_sum2 = sec_peak = 0;
        sec_frames = 0;
        render(m ? 60000 : 1000);
        printf("min %2u  on %u run %u sitting %u  rms %6.1f dBFS  beat %.2f Hz  bed %5d  voices %u\n", m, vauva_on,
               vauva_run, vauva_sitting, 10.0 * log10(sec_sum2 / (2.0 * sec_frames) + 1e-12),
               vauva_beat_q16 / 65536.0, vauva_bed_q15, voices_busy());
        {
            uint32_t p, i;
            for (p = 0; p < NPART; p++) {
                printf("    part %u:", p + 1u);
                for (i = 0; i < NVOICE; i++)
                    if (trk[p].v[i].active)
                        printf(" %u%s%s", trk[p].v[i].note, trk[p].v[i].gate ? "g" : "", trk[p].v[i].stage == 4u ? "f" : "");
                printf("\n");
            }
        }
    }
    return 0;
}

int main(int argc, char **argv)
{
    uint32_t i;
    if (argc > 1 && !strcmp(argv[1], "timer"))
        return timer_test();
    if (argc < 2 || !(out = fopen(argv[1], "wb")))
        return 2;
    shots = argc > 2 ? argv[2] : 0;
    fwrite("RIFF\0\0\0\0WAVEfmt ", 1, 16, out);
    put32(16); put16(1); put16(2); put32(FS); put32(FS * 4u); put16(4); put16(16);
    fwrite("data\0\0\0\0", 1, 8, out);
    web_nor_erase();
    web_boot();
    render(300);
    shot("00_splash");
    render(1500);
    frames = 0;
    sum2 = peak = 0;
    shot("01_hush_stopped");

    mark("HUSH: PLAY, 15 s fade in (noise, heartbeat, a faint chord)");
    button(B_PLAY);
    render(16000);
    shot("02_hush_playing");
    mark("HUSH: the melody over it");
    melody();
    mark("HUSH: chords IV, V, I (black keys 2, 3, 1)");
    tap(BLACK[1], 80); render(4000);
    tap(BLACK[2], 80); render(4000);
    tap(BLACK[0], 80); render(4000);

    mark("STARS (PRESETS +1): pad, bass, glass sparkles; the melody");
    sound_to(VS_STARS);
    render(10000);
    melody();
    shot("03_stars");

    mark("HUM (528 Hz, DELTA 6): choir, the delta hum; the melody");
    sound_to(VS_HUM);
    render(10000);
    melody();
    shot("04_hum_528");

    mark("MUSIC BOX: the box turning the chord in 3/4; vi, ii");
    sound_to(VS_BOX);
    render(8000);
    tap(BLACK[3], 80); render(5000);
    tap(BLACK[4], 80); render(5000);
    tap(BLACK[2], 80); render(5000);
    shot("05_music_box");

    mark("KANTELE: carried, at 108; the melody");
    sound_to(VS_KANTELE);
    render(8000);
    melody();
    shot("06_kantele");

    mark("moments: BOWL");
    tap(BLACK[5], 80);
    render(9000);
    shot("07_bowl");
    mark("moments: CHIMES");
    tap(BLACK[6], 80);
    render(4000);
    mark("moments: WAVE");
    tap(BLACK[7], 80);
    render(7500);
    mark("moments: SHH");
    tap(BLACK[8], 80);
    render(3500);
    mark("moments: HEART");
    tap(BLACK[9], 80);
    render(4500);
    mark("moments: STARS");
    tap(BLACK[10], 80);
    render(4000);

    mark("PLAY: the fade out (8 s), then the tails");
    button(B_PLAY);
    render(10000);
    shot("08_stopped");

    mark("day: PIANO (PRESETS: three clicks across), the child's notes, the left hand");
    for (i = 0; i < 12u; i++)            /* a spin from HUSH: it stops at the border */
        turn(EN_PRESET, i < 6u ? -1 : 1);
    render(100);
    printf("        a spin ends on %s (KANTELE wanted)\n", VAUVA_SOUNDS[vauva_next].name);
    render(1000);
    turn(EN_PRESET, 1);
    render(200);
    turn(EN_PRESET, 1);
    render(200);
    turn(EN_PRESET, 1);
    printf("        three clicks after a rest: %s (PIANO wanted)\n", VAUVA_SOUNDS[vauva_next].name);
    render(2500);
    for (i = 0; i < 16u; i++) {
        static const uint8_t W[16] = {0, 2, 4, 6, 7, 9, 11, 12, 14, 16, 18, 19, 21, 23, 24, 26};
        tap(W[(i * 5u) % 16u], 300);
        render(200);
    }
    shot("09_piano_day");
    render(12000);
    mark(0);

    fseek(out, 4, SEEK_SET);
    put32(36u + frames * 4u);
    fseek(out, 40, SEEK_SET);
    put32(frames * 4u);
    fclose(out);
    printf("%u frames (%.0f s), peak %.3f (%.1f dBFS), rms %.1f dBFS\n", frames, frames / (double)FS, peak,
           20.0 * log10(peak + 1e-9), 10.0 * log10(sum2 / (2.0 * frames) + 1e-12));
    return 0;
}
