/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (JD-NEIN) */
/* The engine's tests: every factory patch played (a chord, a line, a low and a high note) - no NaN, no silence, no
 * clipping far over 0 dBFS, the voices ending after their release; the structures, SOLO, the key ranges, the
 * effects; the CPU. Every patch also written as a WAV (out/NN-name.wav) to listen to.
 *   cc -O2 -o demo demo.c ../dsp/[a-z]*.c -lm && ./demo                                                                */
#include "../dsp/link.h"
#include "../dsp/jdn.h"
#include "../dsp/presets.h"
#include "../dsp/syx.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#define SR 48000
static int fails = 0;
static void check(int ok, const char *what) { printf("  [%s] %s\n", ok ? " ok " : "FAIL", what); if (!ok) fails++; }

static void load(jn_t *u, int preset)
{
    float v[JN_NPARAM];
    jn_legacy_values(preset, v);
    for (int i = 0; i < JN_NPARAM; i++) jn_param(u, i, v[i]);
}

static void wav(const char *path, const float *l, const float *r, int n)
{
    FILE *f = fopen(path, "wb");
    if (!f) return;
    int bytes = n * 4;
    unsigned char h[44] = { 'R', 'I', 'F', 'F', 0, 0, 0, 0, 'W', 'A', 'V', 'E', 'f', 'm', 't', ' ', 16, 0, 0, 0, 1, 0, 2, 0,
                            0x80, 0xBB, 0, 0, 0, 0xEE, 2, 0, 4, 0, 16, 0, 'd', 'a', 't', 'a', 0, 0, 0, 0 };
    int riff = 36 + bytes;
    memcpy(h + 4, &riff, 4); memcpy(h + 40, &bytes, 4);
    fwrite(h, 1, 44, f);
    for (int i = 0; i < n; i++) {
        float a = l[i], b = r[i];
        short s[2] = { (short)lrintf(fmaxf(-1, fminf(1, a)) * 32767), (short)lrintf(fmaxf(-1, fminf(1, b)) * 32767) };
        fwrite(s, 2, 2, f);
    }
    fclose(f);
}

typedef struct { float peak, rms; int nan; } stats_t;
static stats_t render(jn_t *u, float *l, float *r, int n)
{
    stats_t s = { 0, 0, 0 };
    double sum = 0;
    for (int pos = 0; pos < n; pos += 256) {
        int m = n - pos < 256 ? n - pos : 256;
        jn_render(u, l + pos, r + pos, m);
    }
    for (int i = 0; i < n; i++) {
        if (!isfinite(l[i]) || !isfinite(r[i])) { s.nan = 1; l[i] = r[i] = 0; }
        float a = fmaxf(fabsf(l[i]), fabsf(r[i]));
        if (a > s.peak) s.peak = a;
        sum += (double)l[i] * l[i] + (double)r[i] * r[i];
    }
    s.rms = (float)sqrt(sum / (2.0 * n));
    return s;
}

/* a performance: a chord, then a line, a low note and a high note; the key let go and the tail */
static void play(jn_t *u, float *l, float *r, int total)
{
    int seg = SR / 2, pos = 0;
    int chord[4] = { 60, 64, 67, 71 };
    for (int k = 0; k < 4; k++) jn_note_on(u, chord[k], 0.8f);
    render(u, l, r, seg * 3); pos += seg * 3;
    for (int k = 0; k < 4; k++) jn_note_off(u, chord[k]);
    render(u, l + pos, r + pos, seg); pos += seg;
    int line[6] = { 48, 55, 60, 62, 67, 72 };
    for (int k = 0; k < 6; k++) {
        jn_note_on(u, line[k], 0.5f + 0.08f * (float)k);
        render(u, l + pos, r + pos, seg / 2); pos += seg / 2;
        jn_note_off(u, line[k]);
    }
    jn_note_on(u, 28, 1.0f); render(u, l + pos, r + pos, seg); pos += seg; jn_note_off(u, 28);
    jn_note_on(u, 96, 1.0f); render(u, l + pos, r + pos, seg); pos += seg; jn_note_off(u, 96);
    render(u, l + pos, r + pos, total - pos);
}

static int wave_index(const char *name)
{
    for (int w = 0; w < JN_NWAVE; w++) if (!strcmp(JN_WAVES[w].name, name)) return w;
    return 0;
}

int main(int argc, char **argv)
{
    {   /* TONE LINK: an edit on a linked tone goes to the other linked tones, never the tone switch, nothing unlinked */
        int out[JN_NTONE];
        check(jn_link_targets(0x5, TP(0, TP_CUTOFF), out) == 1 && out[0] == TP(2, TP_CUTOFF), "tone link: A+C, A's cutoff -> C's");
        check(jn_link_targets(0xF, TP(1, TP_RES), out) == 3, "tone link: all four, B's resonance -> A, C, D");
        check(jn_link_targets(0xF, TP(1, TP_ON), out) == 0, "tone link: the tone switch stays per tone");
        check(jn_link_targets(0x1, TP(0, TP_CUTOFF), out) == 0, "tone link: one tone is no link");
        check(jn_link_targets(0x3, TP(3, TP_CUTOFF), out) == 0, "tone link: an unlinked tone's edit stays its own");
        check(jn_link_targets(0xF, P_COMMON, out) == 0, "tone link: common parameters are not tone parameters");
    }

    check(JN_NPRESETS == 4, "factory: INIT + 3 SIGNATURE");
    int loud = argc > 1 && !strcmp(argv[1], "--loud");   /* (writes ../tools/loudness.txt: each patch's leveling) */
    FILE *lf = loud ? fopen("../tools/loudness.txt", "w") : 0;
    if (lf) fprintf(lf, "# each patch's loudness factor (tests/demo --loud)\nLOUD = {\n");
    if (system("mkdir -p out")) {}
    const int N = SR * 12;
    float *l = (float *)calloc(N, sizeof(float)), *r = (float *)calloc(N, sizeof(float));
    char what[200];

    printf("the factory patches (%d)\n", JN_NLEGACY);
    double cpu = 0;
    for (int p = 0; p < JN_NLEGACY; p++) {
        jn_t *u = jn_new(SR);
        load(u, p);
        clock_t c0 = clock();
        play(u, l, r, N);
        cpu += (double)(clock() - c0) / CLOCKS_PER_SEC;
        stats_t s;
        s.peak = 0; s.nan = 0;
        double sum = 0;
        for (int i = 0; i < N; i++) {
            if (!isfinite(l[i]) || !isfinite(r[i])) s.nan = 1;
            float a = fmaxf(fabsf(l[i]), fabsf(r[i]));
            if (a > s.peak) s.peak = a;
            sum += (double)l[i] * l[i];
        }
        s.rms = (float)sqrt(sum / N);
        if (lf && p > 0) {
            /* the factor that brings its rms to the others' (the PATCH LEVEL's square root follows it) */
            float lv = jn_get(u, P_LEVEL), target = 0.07f;
            float f = s.rms > 1e-5f ? (target / s.rms) * (lv / 0.8f) * (lv / 0.8f) : 1.0f;   /* (the level counts squared) */
            f = f < 0.2f ? 0.2f : f > 1.5625f ? 1.5625f : f;
            fprintf(lf, "    %c%s%c: %.3f,\n", 39, JN_LEGACY[p].name, 39, f);
        }
        snprintf(what, sizeof what, "%2d %-16s peak %5.2f  rms %6.4f", p, JN_LEGACY[p].name, s.peak, s.rms);
        check(!s.nan && s.peak > 0.02f && s.peak < 1.6f, what);
        /* everything let go: the voices end (the reverb's tail aside) */
        float tail[SR];
        float tr[SR];
        for (int k = 0; k < 30 && jn_active(u) > 0; k++) render(u, tail, tr, SR);
        snprintf(what, sizeof what, "   %s: the voices end after their release", JN_LEGACY[p].name);
        check(jn_active(u) == 0, what);
        char path[128], name[40];
        snprintf(name, sizeof name, "%s", JN_LEGACY[p].name);
        for (char *c = name; *c; c++) if (*c == ' ' || *c == '/' || *c == '.') *c = '_';
        snprintf(path, sizeof path, "out/%02d-%s.wav", p, name);
        wav(path, l, r, N);
        jn_free(u);
    }
    if (lf) { fprintf(lf, "}\n"); fclose(lf); }
    printf("  CPU: %.1f %% of real time for a patch (12 s, the chord and the line)\n", 100.0 * cpu / JN_NLEGACY / 12.0);
    check(cpu / JN_NLEGACY / 12.0 < 0.25, "the CPU: below 25 % of real time on one core");

    printf("the voices\n");
    {
        jn_t *u = jn_new(SR);
        load(u, 1);
        for (int n = 0; n < 40; n++) jn_note_on(u, 40 + n, 0.7f);
        render(u, l, r, SR / 4);
        check(jn_active(u) == JN_NVOICE, "40 keys: 24 voices (the rest stolen)");
        jn_all_off(u);
        check(jn_active(u) == 0, "ALL OFF");
        jn_param(u, P_SOLO, 1);
        jn_note_on(u, 60, 1); jn_note_on(u, 64, 1); jn_note_on(u, 67, 1);
        render(u, l, r, SR / 4);
        check(jn_active(u) == 1, "SOLO: one voice");
        jn_note_off(u, 67); jn_note_off(u, 64); jn_note_off(u, 60);
        for (int k = 0; k < 12; k++) render(u, l, r, SR);
        check(jn_active(u) == 0, "SOLO: let go, silent");
        jn_free(u);
    }
    printf("the key ranges\n");
    {
        int p = -1;
        for (int i = 0; i < JN_NLEGACY; i++) if (!strcmp(JN_LEGACY[i].name, "Split Bass/Pad")) p = i;
        jn_t *u = jn_new(SR);
        load(u, p);
        jn_note_on(u, 40, 1); render(u, l, r, SR / 4);
        check(jn_tone_level(u, 0) > 0.01f && jn_tone_level(u, 1) == 0, "a low key: tone A, not B");
        jn_note_off(u, 40); jn_all_off(u);
        jn_note_on(u, 72, 1); render(u, l, r, SR);
        check(jn_tone_level(u, 0) == 0 && jn_tone_level(u, 1) > 0.01f, "a high key: tone B, not A");
        jn_free(u);
    }
    printf("the waves (each one alone)\n");
    {
        int bad = 0;
        for (int w = 0; w < JN_NWAVE; w++) {
            jn_t *u = jn_new(SR);
            load(u, 0);
            jn_param(u, TP(0, TP_WAVE), (float)w);
            jn_param(u, P_CH_ON, 0); jn_param(u, P_RV_ON, 0);
            jn_note_on(u, w % 2 ? 45 : 72, 0.9f);
            stats_t s = render(u, l, r, SR / 4);
            if (s.nan || s.peak < 0.01f || s.peak > 1.6f) { printf("  wave %d %s: peak %.3f%s\n", w, JN_WAVES[w].name, s.peak, s.nan ? " NaN" : ""); bad++; }
            jn_free(u);
        }
        snprintf(what, sizeof what, "%d waves: every one sounds, none blows up", JN_NWAVE);
        check(bad == 0, what);
    }
    printf("the tone delay, the velocity range, HOLD\n");
    {
        jn_t *u = jn_new(SR);
        load(u, 0);
        jn_param(u, TP(0, TP_TD_MODE), TD_NORMAL); jn_param(u, TP(0, TP_TD_TIME), 0.1f);   /* 0.5 s */
        jn_note_on(u, 60, 1); render(u, l, r, SR / 4);
        check(jn_tone_level(u, 0) == 0, "TONE DELAY: silent before its time");
        render(u, l, r, SR / 2);
        check(jn_tone_level(u, 0) > 0.01f, "TONE DELAY: then it sounds");
        jn_all_off(u);
        jn_param(u, TP(0, TP_TD_MODE), TD_KOFFN); jn_param(u, TP(0, TP_TD_TIME), 0);
        jn_note_on(u, 60, 1); render(u, l, r, SR / 4);
        check(jn_tone_level(u, 0) == 0, "K-OFF N: silent while the key is down");
        jn_note_off(u, 60); render(u, l, r, SR / 50);
        check(jn_tone_level(u, 0) > 0.001f, "K-OFF N: sounds when it goes up");
        jn_all_off(u);
        jn_param(u, TP(0, TP_TD_MODE), TD_NORMAL);
        jn_param(u, TP(0, TP_VR_MODE), VR_HIGH); jn_param(u, TP(0, TP_VR_POINT), 100.0f / 127.0f); jn_param(u, TP(0, TP_VR_FADE), 0);
        jn_note_on(u, 60, 0.5f); render(u, l, r, SR / 10);
        check(jn_active(u) == 0, "VELO RANGE HIGH: a soft key plays nothing");
        jn_note_on(u, 62, 1.0f); render(u, l, r, SR / 10);
        check(jn_tone_level(u, 0) > 0.01f, "VELO RANGE HIGH: a hard one plays");
        jn_all_off(u);
        jn_param(u, TP(0, TP_VR_MODE), VR_ALL);
        jn_param(u, TP(0, TP_HOLD), 0);
        jn_sustain(u, 1); jn_note_on(u, 60, 1); render(u, l, r, SR / 10); jn_note_off(u, 60);
        for (int k = 0; k < 4; k++) render(u, l, r, SR / 2);
        check(jn_active(u) == 0, "HOLD off: the pedal does not hold the tone");
        jn_free(u);
    }
    printf("the structures (A a sine, B a saw a fifth up)\n");
    {
        float base = 0;
        for (int st = ST_TYPE1; st <= ST_TYPE6; st++) {
            jn_t *u = jn_new(SR);
            load(u, 0);
            jn_param(u, TP(1, TP_ON), 1);
            jn_param(u, TP(1, TP_COARSE), 0.5f + 7.0f / 96.0f);
            jn_param(u, TP(0, TP_WAVE), (float)wave_index("Sine"));
            jn_param(u, P_STRUCT_AB, (float)st);
            jn_param(u, P_CH_ON, 0); jn_param(u, P_RV_ON, 0);
            jn_note_on(u, 57, 1);
            stats_t s = render(u, l, r, SR / 2);
            static const char *const N[] = { "TYPE 1", "TYPE 2", "TYPE 3", "TYPE 4", "TYPE 5", "TYPE 6" };
            /* each changes the sound: the samples differ from MIX's */
            double d = 0;
            static float ref[SR / 2];
            if (st == 0) { memcpy(ref, l, sizeof ref); base = s.rms; }
            else for (int i = 0; i < SR / 2; i++) d += fabs(l[i] - ref[i]);
            snprintf(what, sizeof what, "%-9s rms %.3f %s", N[st], s.rms, st ? "(differs from TYPE 1)" : "");
            check(!s.nan && s.rms > 0.005f && (st == 0 || d > 1.0), what);
            jn_free(u);
        }
        (void)base;
    }
    printf("the effects (each on its own, the INIT saw)\n");
    {
        static const int SW[] = { P_DS_ON, P_PH_ON, P_SP_ON, P_EH_ON, P_CH_ON, P_DL_ON, P_RV_ON };
        static const char *const N[] = { "DISTORTION", "PHASER", "SPECTRUM", "ENHANCER", "CHORUS", "DELAY", "REVERB" };
        for (int e = 0; e < 7; e++) {
            jn_t *u = jn_new(SR);
            load(u, 0);
            for (int k = 0; k < 7; k++) jn_param(u, SW[k], 0);
            jn_param(u, SW[e], 1);
            if (SW[e] == P_SP_ON) { jn_param(u, P_SP_B3, 1.0f); jn_param(u, P_SP_B6, 0.0f); }
            jn_note_on(u, 52, 1);
            stats_t s = render(u, l, r, SR);
            jn_note_off(u, 52);
            stats_t t = render(u, l, r, SR);
            snprintf(what, sizeof what, "%-10s peak %.2f, after the key %.4f", N[e], s.peak, t.rms);
            check(!s.nan && !t.nan && s.peak > 0.05f && s.peak < 1.6f, what);
            jn_free(u);
        }
        for (int q = 0; q < JN_NASEQ; q += 5) {
            jn_t *u = jn_new(SR);
            load(u, 0);
            jn_param(u, P_A_SEQ, (float)q); jn_param(u, P_B_SEQ, (float)(q % JN_NBSEQ));
            jn_param(u, P_DS_ON, 1); jn_param(u, P_PH_ON, 1); jn_param(u, P_DL_ON, 1); jn_param(u, P_DL_CLVL, 0.5f);
            jn_note_on(u, 60, 1);
            stats_t s = render(u, l, r, SR / 2);
            snprintf(what, sizeof what, "GROUP A order %d, B order %d: peak %.2f", q, q % JN_NBSEQ, s.peak);
            check(!s.nan && s.peak > 0.05f && s.peak < 1.6f, what);
            jn_free(u);
        }
        for (int ty = 0; ty < NRV; ty++) {
            jn_t *u = jn_new(SR);
            load(u, 0);
            jn_param(u, P_RV_TYPE, (float)ty); jn_param(u, P_RV_TIME, 0.8f); jn_param(u, P_RV_LEVEL, 1.0f);
            jn_note_on(u, 60, 1); render(u, l, r, SR / 4); jn_note_off(u, 60);
            stats_t s = render(u, l, r, SR * 2);
            snprintf(what, sizeof what, "REVERB type %d: stable (peak %.2f)", ty, s.peak);
            check(!s.nan && s.peak < 2.0f, what);
            jn_free(u);
        }
    }
    printf("JD-990 SysEx import\n");
    {
        /* a patch built by hand, sent as the JD would: DT1 messages of 128 bytes to I-12 (06 01 00 00), the addresses
           counting in 7 bits */
        static uint8_t pt[486];
        memset(pt, 0, sizeof pt);
        memcpy(pt, "Test Patch      ", 16);
        pt[0x10] = 80; pt[0x11] = 50; pt[0x18] = 0x05;            /* LEVEL 80, PAN C, tones A and C on */
        pt[0x28] = 2; pt[0x45] = 6; pt[0x46] = 1;                 /* STRUCTURE A&B TYPE 3; group A PH-DS-SP-EN, its first on */
        pt[0x5B] = 0; pt[0x5C] = 0; pt[0x5D] = 0; pt[0x5E] = 1;   /* group B: CH-DL-RV, the reverb on */
        pt[0x6F] = 5; pt[0x73] = 49; pt[0x74] = 40;               /* HALL 4, 5 s */
        pt[0x75] = 1;
        for (int k = 0; k < 4; k++) { pt[0x2E + k] = 127; pt[0x36 + k] = 64; }   /* (all keys, all velocities) */
        for (int k = 0; k < 4; k++) {
            uint8_t *t = pt + 0x76 + k * 0x5C;
            t[0x01] = 1; t[0x02] = 13;                            /* (wave 142: strings) */
            t[0x08] = 48; t[0x09] = 50; t[0x0B] = 12; t[0x0C] = 12;
            t[0x18] = 2; t[0x19] = 70; t[0x1A] = 30;              /* LPF, cutoff 70, resonance 30 */
            t[0x28] = 90; t[0x2C] = k == 0 ? 20 : 102;            /* A at L30, C ALT-L */
            t[0x31] = 10; t[0x32] = 100; t[0x36] = 80; t[0x37] = 40;
            t[0x2B] = 10; t[0x2E] = 50; t[0x1C] = 50; t[0x1D] = 50;  /* (the neutral middles: bias, velocity, TVF env depth) */
            t[0x40] = t[0x41] = t[0x42] = t[0x49] = t[0x4A] = t[0x4B] = 50;
            for (int d = 0; d < 8; d++) t[0x4D + 2 * d] = 50;
        }
        static uint8_t syx[8192];
        size_t n = 0;
        for (int off = 0; off < 486; off += 128) {
            int len = 486 - off < 128 ? 486 - off : 128;
            unsigned a = (unsigned)(((6 * 128 + 1) * 128) * 128 + off);
            uint8_t ad[4] = { (uint8_t)((a >> 21) & 127), (uint8_t)((a >> 14) & 127), (uint8_t)((a >> 7) & 127), (uint8_t)(a & 127) };
            uint8_t *m = syx + n;
            m[0] = 0xF0; m[1] = 0x41; m[2] = 0x10; m[3] = 0x57; m[4] = 0x12;
            memcpy(m + 5, ad, 4);
            unsigned sum = ad[0] + ad[1] + ad[2] + ad[3];
            for (int k = 0; k < len; k++) { m[9 + k] = pt[off + k]; sum += pt[off + k]; }
            m[9 + len] = (uint8_t)((128 - (sum & 127)) & 127);
            m[10 + len] = 0xF7;
            n += (size_t)(11 + len);
        }
        static jn_syx_patch_t got[8];
        int c = jn_syx_read(syx, n, got, 8);
        check(c == 1, "one patch found");
        if (c == 1) {
            jn_syx_patch_t *g = &got[0];
            snprintf(what, sizeof what, "its name and place: \"%s\" at %s", g->name, g->where);
            check(!strcmp(g->name, "Test Patch") && !strcmp(g->where, "I-12"), what);
            check(g->v[TP(0, TP_ON)] > 0.5f && g->v[TP(1, TP_ON)] < 0.5f && g->v[TP(2, TP_ON)] > 0.5f, "the tones' switches");
            check((int)g->v[P_STRUCT_AB] == ST_TYPE3, "STRUCTURE A&B: TYPE 3");
            check((int)g->v[TP(0, TP_F_MODE)] == FM_LPF && fabsf(g->v[TP(0, TP_CUTOFF)] - 0.7f) < 1e-4f, "the TVF: LPF at 70");
            check((int)g->v[TP(2, TP_PAN_MODE)] == PM_ALTL && fabsf(g->v[TP(0, TP_PAN)] - 0.2f) < 1e-4f, "the pans: L30, ALT-L");
            check(!strcmp(JN_WAVES[(int)g->v[TP(0, TP_WAVE)]].name, "Strings"), "the wave: strings");
            check(g->v[P_PH_ON] > 0.5f && g->v[P_DS_ON] < 0.5f && g->v[P_RV_ON] > 0.5f && g->v[P_CH_ON] < 0.5f,
                  "the effects' switches follow their places in the chain");
            jn_t *u = jn_new(SR);
            for (int i = 0; i < JN_NPARAM; i++) jn_param(u, i, g->v[i]);
            jn_note_on(u, 60, 0.8f);
            stats_t s = render(u, l, r, SR / 2);
            snprintf(what, sizeof what, "it plays (peak %.3f)", s.peak);
            check(!s.nan && s.peak > 0.02f && s.peak < 1.6f, what);
            jn_free(u);
        }
        syx[20] ^= 1;                                             /* a broken checksum: that message is passed over */
        check(jn_syx_read(syx, n, got, 8) == 0, "a broken message: the patch is not taken half");
    }
    printf("CC 74\n");
    {
        jn_t *u = jn_new(SR);
        load(u, 0);
        jn_param(u, TP(0, TP_CUTOFF), 0.4f);
        jn_param(u, P_CH_ON, 0); jn_param(u, P_RV_ON, 0);
        jn_note_on(u, 48, 1);
        /* the brightness: how much the signal moves from one sample to the next (the highs) */
        double hi[2] = { 0, 0 };
        for (int k = 0; k < 2; k++) {
            if (k) jn_brightness(u, 1.0f);
            render(u, l, r, SR / 2);
            for (int i = SR / 4; i < SR / 2; i++) hi[k] += (double)(l[i] - l[i - 1]) * (l[i] - l[i - 1]) * 1e4;
        }
        snprintf(what, sizeof what, "CC 74 up: brighter (%.1f -> %.1f)", hi[0], hi[1]);
        check(hi[1] > hi[0] * 1.5, what);
        check(fabsf(jn_get(u, TP(0, TP_CUTOFF)) - 0.4f) < 1e-6f, "the CUTOFF slider stays where it is");
        jn_free(u);
    }
    printf("the parameters fuzzed (as a host's validator does)\n");
    {
        /* every parameter at random values, notes on and off: never a NaN or an infinity in the output */
        srand(1);
        int bad = 0;
        for (int run = 0; run < 40 && !bad; run++) {
            jn_t *u = jn_new(run & 1 ? 44100 : SR);
            for (int b = 0; b < 400 && !bad; b++) {
                for (int k = 0; k < 20; k++) { int p = rand() % JN_NPARAM; jn_param(u, p, (rand() / (float)RAND_MAX) * jn_param_max(p)); }
                if (b % 7 == 0) jn_note_on(u, 30 + rand() % 60, (rand() % 100) / 100.0f);
                if (b % 11 == 0) jn_note_off(u, 30 + rand() % 60);
                jn_render(u, l, r, 1024);
                for (int i = 0; i < 1024; i++) if (!isfinite(l[i]) || !isfinite(r[i])) { bad = 1; break; }
            }
            jn_free(u);
        }
        check(!bad, "no NaN or infinity, whatever the settings");
    }
    printf(fails ? "\n%d FAILED\n" : "\nall ok\n", fails);
    free(l); free(r);
    /* the amp envelope's RELEASE all the way up: the note still sounds a second after the key (a release cut short
       was a bug in SUPER GEMEIN - this keeps it from coming back) */
    {
        jn_t *w = jn_new(SR); load(w, 0);
        for (int t = 0; t < 4; t++) { jn_param(w, TP(t, TP_AE_LS), 1.0f); jn_param(w, TP(t, TP_AE_T4), 1.0f); }
        static float l[SR], r[SR];
        jn_render(w, l, r, SR / 10); jn_note_on(w, 60, 0.8f); jn_render(w, l, r, SR / 2); jn_note_off(w, 60);
        jn_render(w, l, r, SR); jn_render(w, l, r, SR / 10);
        double s2 = 0; for (int k = 0; k < SR / 10; k++) s2 += l[k] * l[k] + r[k] * r[k];
        double rms = sqrt(s2 / (SR / 5));
        char what[100]; snprintf(what, sizeof what, "TVA RELEASE at max: still %.4f rms a second after the key", rms);
        check(rms > 0.001, what);
        jn_free(w);
    }
    /* a patch change while keys are held: letting go ends every note (a bug SCH1T had - Phillix, Discord). Compared
       with the same keys on the new patch alone, so a patch that rings on by design does not count */
    {
        static float hl[1024], hr[1024], hv[JN_NPARAM];
        for (int k = 0; k < JN_NLEGACY; k++) {
            int k2 = (k + 1) % JN_NLEGACY;
            double res[2];
            for (int pass = 0; pass < 2; pass++) {
                jn_t *w = jn_new(SR);
                jn_legacy_values(pass ? k2 : k, hv);
                for (int i = 0; i < JN_NPARAM; i++) jn_param(w, i, hv[i]);
                double s2 = 0;
                int total = SR / 10 + (pass ? 0 : SR / 10) + SR / 20 + SR * 12 + SR / 10;
                for (int t = 0, step = 0; t < total; step++) {
                    if (step == 0) { int M = SR / 10; while (M > 0) { int m = M > 1024 ? 1024 : M; jn_render(w, hl, hr, m); M -= m; t += m; } continue; }
                    if (step == 1) { jn_note_on(w, 60, 0.8f); jn_note_on(w, 64, 0.8f); int M = SR / 10; while (M > 0) { int m = M > 1024 ? 1024 : M; jn_render(w, hl, hr, m); M -= m; t += m; } continue; }
                    if (step == 2) {
                        if (!pass) { jn_legacy_values(k2, hv); for (int i = 0; i < JN_NPARAM; i++) jn_param(w, i, hv[i]); }
                        int M = SR / 20; while (M > 0) { int m = M > 1024 ? 1024 : M; jn_render(w, hl, hr, m); M -= m; t += m; }
                        jn_note_off(w, 60); jn_note_off(w, 64);
                        continue;
                    }
                    int m = total - t > 1024 ? 1024 : total - t;
                    jn_render(w, hl, hr, m);
                    t += m;
                    if (t > total - SR / 10)
                        for (int i = 0; i < m; i++) s2 += (double)hl[i] * hl[i] + (double)hr[i] * hr[i];
                }
                res[pass] = sqrt(s2 / (SR / 5));
                jn_free(w);
            }
            double a = res[0], b = res[1];
            char what[160];
            snprintf(what, sizeof what, "patch %d -> %d while keys are held: %.5f rms 12 s after the keys (%.5f without the change)", k, k2, a, b);
            if (a > b * 2.0 + 1e-4) printf("FAIL held %s\n", what);
            check(a <= b * 2.0 + 1e-4, what);
        }
    }
    #define NOTE(n_) jn_note_on(w, n_, 0.9f)
    /* crackle and NaN check (as pluginval does): every parameter at random, presets and automation; a NaN fails */
    {
        unsigned seed = 0x1234567u;
        #define RNDU() (seed = seed * 1664525u + 1013904223u, (float)(seed >> 8) / 16777216.0f)
        #define RNDV(p_) (jn_param_info(p_)->count > 1 ? (float)(int)(RNDU() * jn_param_info(p_)->count * 0.999f) : RNDU())
        int nanAt = -1;
        static float fl[64], fr[64], pv[JN_NPARAM];
        for (int it = 0; it < 120; it++) {
            jn_t *w = jn_new(48000.0f);
            jn_legacy_values(it % JN_NLEGACY, pv);
            for (int i = 0; i < JN_NPARAM; i++) jn_param(w, i, it >= 30 ? RNDV(i) : pv[i]);
            NOTE(48); NOTE(55); NOTE(60); NOTE(64);
            for (int b = 0; b < 48000 / 64; b++) {
                if (b > 100 && (b % 4) == 0) { int k = (int)(RNDU() * JN_NPARAM) % JN_NPARAM; jn_param(w, k, RNDV(k)); }
                jn_render(w, fl, fr, 64);
                for (int i = 0; i < 64; i++)
                    if ((!isfinite(fl[i]) || !isfinite(fr[i])) && nanAt < 0) nanAt = it;
            }
            jn_free(w);
        }
        if (nanAt >= 0) { printf("FAIL: fuzz: NaN or infinity (run %d)\n", nanAt); fails++; }
        #undef RNDU
        #undef RNDV
    }
    /* clicks: a switch while a chord sounds (a wave, the effects in and out, a cutoff jump). Measured as the hiss of
       the change (the 2nd difference's energy in 1.3 ms windows) in its first 15 ms against the sound's usual (the
       brighter of before and after, or a quarter of its loudest burst before) - a click stands out */
    {
        struct { const char *what; int p; float from, to; } evs[] = {
            {"DIST DRIVE", P_DS_DRIVE, 0.0f, 1.0f},
            {"PH_MIX IN", P_PH_MIX, 0.0f, 0.8f},
            {"PH_MIX OUT", P_PH_MIX, 0.8f, 0.0f},
            {"CH_LEVEL IN", P_CH_LEVEL, 0.0f, 0.8f},
            {"CH_LEVEL OUT", P_CH_LEVEL, 0.8f, 0.0f},
            {"RV_LEVEL IN", P_RV_LEVEL, 0.0f, 0.8f},
            {"RV_LEVEL OUT", P_RV_LEVEL, 0.8f, 0.0f},
            {"PH_ON ON", P_PH_ON, 0.0f, 1.0f},
            {"PH_ON OFF", P_PH_ON, 1.0f, 0.0f},
            {"CH_ON ON", P_CH_ON, 0.0f, 1.0f},
            {"CH_ON OFF", P_CH_ON, 1.0f, 0.0f},
            {"DL_ON ON", P_DL_ON, 0.0f, 1.0f},
            {"DL_ON OFF", P_DL_ON, 1.0f, 0.0f},
            {"RV_ON ON", P_RV_ON, 0.0f, 1.0f},
            {"RV_ON OFF", P_RV_ON, 1.0f, 0.0f}
        };
        static float cl[48000], cr[48000], pv[JN_NPARAM];
        float worst = 0.0f;
        const char *worstWhat = "";
        for (unsigned e = 0; e < sizeof evs / sizeof evs[0]; e++) {
            jn_t *w = jn_new(48000.0f);
            jn_legacy_values(0, pv);
            pv[evs[e].p] = evs[e].from;
            for (int i = 0; i < JN_NPARAM; i++) jn_param(w, i, pv[i]);
            NOTE(48); NOTE(55); NOTE(60);
            const int W = 64;
            #define HF(w_) ({ double s_ = 0; for (int i_ = (w_) * W + 2; i_ < ((w_) + 1) * W; i_++) { float a_ = cl[i_] - 2 * cl[i_ - 1] + cl[i_ - 2], b_ = cr[i_] - 2 * cr[i_ - 1] + cr[i_ - 2]; s_ += a_ * a_ + b_ * b_; } s_; })
            for (int k = 0; k < 24000; k += 1000) jn_render(w, cl, cr, 1000);
            jn_render(w, cl, cr, 1777);
            double bef[64]; int nb = 0;
            for (int q = 0; q < 1777 / W; q++) bef[nb++] = HF(q);
            jn_param(w, evs[e].p, evs[e].to);
            jn_render(w, cl, cr, 4800);
            double burst = 0, aft[64]; int na = 0;
            for (int q = 0; q < 720 / W + 1; q++) if (HF(q) > burst) burst = HF(q);
            for (int q = 1440 / W; q < 3840 / W; q++) aft[na++] = HF(q);
            #undef HF
            /* the medians */
            for (int i = 0; i < nb; i++) for (int j = i + 1; j < nb; j++) if (bef[j] < bef[i]) { double t = bef[i]; bef[i] = bef[j]; bef[j] = t; }
            for (int i = 0; i < na; i++) for (int j = i + 1; j < na; j++) if (aft[j] < aft[i]) { double t = aft[i]; aft[i] = aft[j]; aft[j] = t; }
            double usual = (bef[nb / 2] > aft[na / 2] ? bef[nb / 2] : aft[na / 2]) + 1e-9;
            if (bef[nb - 1] / 4 > usual) usual = bef[nb - 1] / 4;
            if (aft[na - 1] / 4 > usual) usual = aft[na - 1] / 4;   /* (a driven wave's own edges, after) */   /* (a sharp low wave has a burst every period: a click must stand out of those) */
            float ratio = (float)(burst / usual);
            printf("  click %-16s %.1f x\n", evs[e].what, ratio);
            if (ratio > worst) { worst = ratio; worstWhat = evs[e].what; }
            jn_free(w);
        }
        printf("  clicks: worst %s %.1f x the sound's usual hiss\n", worstWhat, worst);
        if (worst >= 20.0f) { printf("FAIL: a click: %s, %.1f x the sound's usual hiss\n", worstWhat, worst); fails++; }
    }
    #undef NOTE

    /* USER WAVE: a single cycle (a 600-sample saw) and a sample (a second of 440 Hz, looped and not) on tone A */
    {
        static float cyc[600], smp[44100], L[48000], R[48000];
        for (int i = 0; i < 600; i++) cyc[i] = 2.0f * (float)i / 600.0f - 1.0f;
        for (int i = 0; i < 44100; i++) smp[i] = sinf(6.2831853f * 440.0f * (float)i / 44100.0f);
        for (int k = 0; k < 3; k++) {
            jn_t *w = jn_new(48000);
            jn_user_t *uw = k == 0 ? jn_user_new(cyc, 600, 44100, 0, 0) : jn_user_new(smp, 44100, 44100, 0, k == 1 ? 44100 : 0);
            jn_user_free(jn_user_set(w, 0, uw));
            jn_param(w, P_USER_A, 1.0f);
            for (int t = 1; t < JN_NTONE; t++) jn_param(w, TP(t, TP_ON), 0.0f);   /* (tone A alone) */
            jn_note_on(w, 60, 0.9f);
            jn_render(w, L, R, 48000);
            for (int sec = 0; sec < 3; sec++) jn_render(w, L, R, 48000);   /* (the 5th second: a sample played once is over) */
            double e = 0; int fin = 1;
            for (int i = 0; i < 48000; i++) { e += (double)L[i] * L[i]; if (!isfinite(L[i]) || !isfinite(R[i])) fin = 0; }
            float rms = (float)sqrt(e / 48000.0);
            char what[96];
            snprintf(what, sizeof what, "user wave %s: rms %.4f in the 5th second", k == 0 ? "cycle" : k == 1 ? "sample, looped" : "sample, once", rms);
            check(fin && (k == 2 ? rms < 1e-3f : rms > 1e-3f), what);
            jn_free(w);
        }
    }

    /* the sample's LOOP (FORWARD, PING-PONG, REVERSE between START and END: it goes on sounding; OFF: once), HOLD, and the
       LO-FI rates (sound, nothing broken) */
    {
        static float smp[44100], L[48000], R[48000];
        for (int i = 0; i < 44100; i++) smp[i] = sinf(6.2831853f * 440.0f * (float)i / 44100.0f);
        static const char *const nm[] = { "OFF", "FORWARD", "PING-PONG", "REVERSE", "FWD + HOLD", "FWD, LO-FI 32k", "FWD, LO-FI 22k", "FWD, LO-FI 11k" };
        static const int md[] = { UL_OFF, UL_FWD, UL_PINGPONG, UL_REVERSE, UL_FWD, UL_FWD, UL_FWD, UL_FWD };
        for (int k = 0; k < 8; k++) {
            jn_t *w = jn_new(48000);
            jn_user_free(jn_user_set(w, 0, jn_user_new(smp, 44100, 44100, 0, 0)));
            jn_param(w, P_USER_A, 1.0f);
            jn_param(w, P_ULOOP_A, (float)md[k]); jn_param(w, P_ULS_A, 0.2f); jn_param(w, P_ULE_A, 0.6f);
            if (k == 4) jn_param(w, P_UHOLD, 1.0f);
            if (k >= 5) jn_param(w, P_LOFI, (float)(k - 4));
            for (int t = 1; t < JN_NTONE; t++) jn_param(w, TP(t, TP_ON), 0.0f);
            jn_note_on(w, 60, 0.9f);
            for (int sec = 0; sec < 4; sec++) jn_render(w, L, R, 48000);
            double e = 0; int fin = 1;
            for (int i = 0; i < 48000; i++) { e += (double)L[i] * L[i]; if (!isfinite(L[i]) || !isfinite(R[i])) fin = 0; }
            float rms = (float)sqrt(e / 48000.0);
            char what[96];
            snprintf(what, sizeof what, "user loop %s: rms %.4f in the 4th second", nm[k], rms);
            check(fin && (k == 0 ? rms < 1e-3f : rms > 1e-3f), what);
            jn_free(w);
        }
    }

    /* MPE: a note's own bend and slide (on its channel) move that note only; another channel leaves it alone; with
       MPE off a bend on any channel moves every note, as before */
    {
        const int n_ = 24000;
        float *l1 = malloc(sizeof(float) * n_), *r1 = malloc(sizeof(float) * n_), *l2 = malloc(sizeof(float) * n_), *r2 = malloc(sizeof(float) * n_);
        double res[4] = { 0, 0, 0, 0 };
        for (int t = 0; t < 4; t++) {
            for (int pass = 0; pass < 2; pass++) {
                jn_t *w = jn_new(SR); load(w, 0);
                jn_mpe(w, t < 3);
                jn_note_on_ch(w, 60, 0.8f, 3);
                if (pass) {
                    if (t == 0) { jn_bend_ch(w, 0.5f, 2); jn_slide(w, 2, 1.0f); }
                    if (t == 1) jn_bend_ch(w, 0.5f, 3);
                    if (t == 2) jn_slide(w, 3, 1.0f);
                    if (t == 3) jn_bend_ch(w, 0.5f, 2);
                }
                for (int i = 0; i < n_; i += 256) jn_render(w, (pass ? l2 : l1) + i, (pass ? r2 : r1) + i, n_ - i < 256 ? n_ - i : 256);
                jn_free(w);
            }
            for (int i = 0; i < n_; i++) res[t] += fabs((double)l1[i] - l2[i]);
        }
        printf("  MPE: other channel %.6f, own bend %.2f, own slide %.2f, MPE off %.2f\n", res[0], res[1], res[2], res[3]);
        if (!(res[0] < 1e-6)) { printf("FAIL: MPE: another channel moved the note\n"); fails++; }
        if (!(res[1] > 1.0)) { printf("FAIL: MPE: the note's own bend did nothing\n"); fails++; }
        if (!(res[2] > 0.1)) { printf("FAIL: MPE: the note's own slide did nothing\n"); fails++; }
        if (!(res[3] > 1.0)) { printf("FAIL: MPE off: a bend should move every note\n"); fails++; }
        free(l1); free(r1); free(l2); free(r2);
    }
    /* VCM: off, the sound is exactly as before; on, the voices differ (and stay the same each time) */
    {
        const int n_ = 24000;
        float *a = malloc(sizeof(float) * n_), *b = malloc(sizeof(float) * n_), *c = malloc(sizeof(float) * n_), *rr = malloc(sizeof(float) * n_);
        for (int k = 0; k < 3; k++) {
            jn_t *w = jn_new(SR); load(w, 0);
            if (k) jn_vcm(w, 1.0f);
            jn_note_on(w, 60, 0.8f);
            float *o = k == 0 ? a : k == 1 ? b : c;
            for (int i = 0; i < n_; i += 256) jn_render(w, o + i, rr + i, n_ - i < 256 ? n_ - i : 256);
            jn_free(w);
        }
        double d_on = 0, d_again = 0;
        for (int i = 0; i < n_; i++) { d_on += fabs((double)a[i] - b[i]); d_again += fabs((double)b[i] - c[i]); }
        printf("  VCM: off vs on %.3f, on vs on again %.6f\n", d_on, d_again);
        if (!(d_on > 0.5)) { printf("FAIL: VCM: turning it on changed nothing\n"); fails++; }
        if (!(d_again < 1e-6)) { printf("FAIL: VCM: the same voice sounded different the second time\n"); fails++; }
        free(a); free(b); free(c); free(rr);
    }
    return fails ? 1 : 0;
}
