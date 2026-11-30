/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (JD-NEIN) */
/* A JD-990's patches from its System Exclusive data (syx.h says what). The JD's patch is 486 bytes: its common part
 * (name, levels, key effects, EQ, structure, key and velocity ranges, the effects) and four tones of 92 bytes each;
 * every value as the JD's display counts it. Most go straight to JD-NEIN's parameters, which keep the JD's own
 * ranges and lists; the rest (the filter mode's and the bias direction's order, the delay's and the reverb's time
 * tables, the waves) are translated here. */
#include "syx.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

#define PATCH_SIZE 486
#define TONE_AT 0x76
#define TONE_SIZE 0x5C

static float clampf(float x, float a, float b) { return x < a ? a : x > b ? b : x; }
static float pct(int v) { return clampf((float)v / 100.0f, 0, 1); }           /* 0 .. 100 (or -50 .. +50) -> 0 .. 1 */

/* ------------------------------------------------------------------------------- the waves --- */
/* each JD-990 wave (1 .. 195) as the JD-NEIN wave closest to it */
static const char *const WAVE_TO[195] = {
    /*   1 */ "Syn Saw 1", "Syn Saw 2", "Fat Saw", "Fat Square", "Syn Square", "Syn Pulse 1", "Syn Pulse 1", "Syn Pulse 2",
    /*   9 */ "Syn Pulse 2", "Analog Pulse", "Triangle", "Sine", "Digi Pad", "Wire Str", "Clav", "Solo Vox",
    /*  17 */ "Solo Vox", "Sax", "Clav", "Cello", "Harpsichord", "Feedback", "Syn Bass", "Flute",
    /*  25 */ "Breath Vox", "Digi Wave 1", "Digi Wave 2", "Digi Wave 3", "Can", "Can", "Spectrum 4", "Spectrum 1",
    /*  33 */ "Feedback", "Spectrum 2", "Bowed Glass", "Syn Bass", "Syn Bass", "Steel Gtr", "Harp", "Organ 1",
    /*  41 */ "Organ 1", "Pipe Organ", "Voice Aah", "Voice Ooh", "Vox Bell", "Kalimba", "Xylo", "Marimba",
    /*  49 */ "Marimba", "Steel Drum", "Crystal", "Gamelan", "Gamelan", "Gamelan", "Can", "Tubular",
    /*  57 */ "Harp", "Nylon Gtr", "Koto", "Syn Pluck", "Syn Pluck", "Crystal", "FM Bell", "Glocken",
    /*  65 */ "Glass Bell", "Bell Wave", "Bell", "Scrape", "Pick", "Syn Bass", "Piano", "E.Piano",
    /*  73 */ "Crystal EP", "FM EP", "Chiff", "Pick", "Clap", "Kalimba", "Xylo", "Chiff",
    /*  81 */ "Chiff", "Can", "Metal Noise", "Tubular", "Pizz", "Pick", "Hammer", "Metal Noise",
    /*  89 */ "Glocken", "Tine", "Pick", "Flute", "Pan Pipe", "Shakuhachi", "Shakuhachi", "Trumpet",
    /*  97 */ "French Horn", "White Noise", "Pink Noise", "Wind", "Breath", "Breath", "White Noise", "Breath",
    /* 105 */ "Metal Noise", "Metal Noise", "Gamelan", "Crystal", "Piano", "E.Piano", "E.Piano", "Tine",
    /* 113 */ "FM EP", "Clav", "Organ 1", "Organ 2", "Pipe Organ", "Nylon Gtr", "Steel Gtr", "Harp",
    /* 121 */ "Syn Pluck", "Steel Gtr", "Steel Gtr", "Syn Pluck", "Harp", "Syn Bass", "Syn Bass", "Syn Bass",
    /* 129 */ "Syn Bass", "Syn Bass", "Syn Bass", "Syn Bass", "Syn Bass", "Flute", "Trumpet", "French Horn",
    /* 137 */ "Trumpet", "Sax", "Sax", "Pan Pipe", "Brass", "Strings", "Voice Aah", "Voice Ooh",
    /* 145 */ "Voice Ooh", "Solo Vox", "Choir", "Vox Bell", "Vibes", "Steel Drum", "Voice Mmh", "Syn Saw 2",
    /* 153 */ "Feedback", "Metal Noise", "Can", "Metal Wave", "Hammer", "Hammer", "Hammer", "Clap",
    /* 161 */ "Clap", "Clap", "Clap", "Clap", "Hammer", "Metal Noise", "Metal Noise", "Metal Noise",
    /* 169 */ "Metal Noise", "Metal Noise", "Clap", "White Noise", "White Noise", "White Noise", "Can", "Can",
    /* 177 */ "Can", "Can", "Can", "Clap", "Metal Noise", "Can", "Syn Saw 1", "Syn Square",
    /* 185 */ "Syn Square", "Syn Pulse 1", "Syn Pulse 1", "Syn Pulse 2", "Syn Pulse 2", "Triangle", "Sine", "Digi Pad",
    /* 193 */ "Spectrum 2", "Digi Wave 1", "Spectrum 3",
};
static int wave_of(int jd)                 /* jd: 0 .. 194 */
{
    const char *n = WAVE_TO[jd < 0 ? 0 : jd > 194 ? 194 : jd];
    for (int w = 0; w < JN_NWAVE; w++) if (!strcmp(JN_WAVES[w].name, n)) return w;
    return 0;
}

/* ------------------------------------------------------------------------------- the times --- */
/* the TONE DELAY's time (0 .. 127): 10 ms steps to 1 s, 100 ms steps to 3 s, 200 ms steps to 4 s, then 4.5 s, 5 s */
static float td_time(int v)
{
    if (v <= 100) return (float)v * 0.01f;
    if (v <= 120) return 1.0f + (float)(v - 100) * 0.1f;
    if (v <= 125) return 3.0f + (float)(v - 120) * 0.2f;
    return v == 126 ? 4.5f : 5.0f;
}
/* the chorus's delay (0 .. 99): 0.1 ms steps to 5 ms, 0.5 ms steps to 10 ms, 1 ms steps to 50 ms */
static float ch_delay(int v)
{
    if (v < 50) return (float)(v + 1) * 0.0001f;
    if (v < 60) return 0.005f + (float)(v - 49) * 0.0005f;
    return 0.010f + (float)(v - 59) * 0.001f;
}
/* the delay's taps (0 .. 255): 0.1 ms .. 5 ms, .. 10 ms (0.5), .. 40 ms (1), .. 200 ms (10), .. 3 s (20), then note
   values (at 120 BPM: a quarter is half a second) */
static float dl_tap(int v)
{
    static const float BEATS[10] = { 0.25f, 1.0f / 3.0f, 0.5f, 2.0f / 3.0f, 0.75f, 1.0f, 4.0f / 3.0f, 1.5f, 2.0f, 4.0f };
    if (v < 50) return (float)(v + 1) * 0.0001f;
    if (v < 60) return 0.005f + (float)(v - 49) * 0.0005f;
    if (v < 90) return 0.010f + (float)(v - 59) * 0.001f;
    if (v < 106) return 0.040f + (float)(v - 89) * 0.010f;
    if (v < 246) return 0.200f + (float)(v - 105) * 0.020f;
    return BEATS[v - 246 > 9 ? 9 : v - 246] * 0.5f;
}
/* the reverb's time (0 .. 99): rooms and halls 0.1 .. 8 s (0.1), .. 16 s (0.5), .. 20 s (1); the others 5 .. 500 ms */
static float rv_time(int v, int short_type)
{
    if (short_type) return (float)(v + 1) * 0.005f;
    if (v < 80) return (float)(v + 1) * 0.1f;
    if (v < 96) return 8.0f + (float)(v - 79) * 0.5f;
    return 16.0f + (float)(v - 95);
}
/* the phaser's MANUAL (0 .. 99): 50 .. 300 Hz (10), 320 Hz, 350 .. 1010 Hz (30), 1.1 .. 8.1 kHz (200), 8.5 .. 15 kHz (500) */
static float ph_manual(int v)
{
    if (v < 26) return 50.0f + (float)v * 10.0f;
    if (v == 26) return 320.0f;
    if (v < 50) return 350.0f + (float)(v - 27) * 30.0f;
    if (v < 86) return 1100.0f + (float)(v - 50) * 200.0f;
    return 8500.0f + (float)(v - 86) * 500.0f;
}
/* back to JD-NEIN's sliders (the inverses of dsp/curves.h) */
static float inv_rate10(float hz) { return clampf(logf(hz / 0.1f) / logf(100.0f), 0, 1); }
static float inv_ph_manual(float hz) { return clampf(logf(hz / 50.0f) / logf(300.0f), 0, 1); }
static float inv_ch_delay(float s) { return clampf(sqrtf(fmaxf(0, s - 0.0001f) / 0.0499f), 0, 1); }
static float inv_dl_tap(float s) { return clampf(sqrtf(fmaxf(0, s - 0.0001f) / 2.9999f), 0, 1); }
static float inv_rv_time(float s, int short_type)
{
    return short_type ? clampf(logf(s / 0.005f) / logf(100.0f), 0, 1) : clampf(logf(s / 0.1f) / logf(200.0f), 0, 1);
}
static float fb98(int v) { return clampf(0.5f + (float)(v - 49) * 2.0f / 196.0f, 0, 1); }   /* -98 .. +98 % */

/* ------------------------------------------------------------------------------- a patch --- */
static void tone(const uint8_t *t, int k, float *v)
{
#define T(p) v[TP(k, p)]
    int w = (t[0x01] & 1) * 128 + t[0x02];
    T(TP_WAVE) = (float)wave_of(t[0x00] == 0 ? w : 0);          /* (a card's or an expansion's wave: not here) */
    T(TP_FXM_COLOR) = (float)(t[0x03] & 7);
    T(TP_FXM_DEPTH) = pct(t[0x04]);
    T(TP_SYNC) = t[0x05] ? 1.0f : 0.0f;
    T(TP_TD_MODE) = (float)(t[0x06] > 4 ? 0 : t[0x06]);
    T(TP_TD_TIME) = clampf(td_time(t[0x07]) / 5.0f, 0, 1);
    T(TP_COARSE) = clampf((float)t[0x08] / 96.0f, 0, 1);
    T(TP_FINE) = pct(t[0x09]);
    T(TP_RANDOM) = pct(t[0x0A]);
    T(TP_PKF) = (float)(t[0x0B] > 16 ? 12 : t[0x0B]);
    T(TP_PE_DEPTH) = (float)(t[0x0C] > 24 ? 12 : t[0x0C]);
    T(TP_BENDER) = t[0x0D] ? 1.0f : 0.0f;
    T(TP_PE_VELO) = pct(t[0x0E]); T(TP_PE_TVELO) = pct(t[0x0F]); T(TP_PE_TKF) = (float)(t[0x10] > 20 ? 10 : t[0x10]);
    T(TP_PE_L0) = pct(t[0x11]); T(TP_PE_T1) = pct(t[0x12]); T(TP_PE_L1) = pct(t[0x13]); T(TP_PE_T2) = pct(t[0x14]);
    T(TP_PE_LS) = pct(t[0x15]); T(TP_PE_T3) = pct(t[0x16]); T(TP_PE_L3) = pct(t[0x17]);
    /* the TVF (its modes the other way round: HPF, BPF, LPF) */
    T(TP_F_MODE) = (float)(2 - (t[0x18] > 2 ? 2 : t[0x18]));
    T(TP_CUTOFF) = pct(t[0x19]);
    T(TP_RES) = pct(t[0x1A]);
    {
        int kf = t[0x1B] > 40 ? 20 : t[0x1B];
        float p = kf <= 10 ? -100.0f + 10.0f * (float)kf : 5.0f * (float)(kf - 10);
        T(TP_F_KF) = clampf((p / 100.0f + 1.0f) / 2.5f, 0, 1);
    }
    T(TP_F_ENV) = pct(t[0x1C]);
    T(TP_F_VELO) = pct(t[0x1D]); T(TP_F_TVELO) = pct(t[0x1E]); T(TP_F_TKF) = (float)(t[0x1F] > 20 ? 10 : t[0x1F]);
    T(TP_FE_T1) = pct(t[0x20]); T(TP_FE_L1) = pct(t[0x21]); T(TP_FE_T2) = pct(t[0x22]); T(TP_FE_L2) = pct(t[0x23]);
    T(TP_FE_T3) = pct(t[0x24]); T(TP_FE_LS) = pct(t[0x25]); T(TP_FE_T4) = pct(t[0x26]); T(TP_FE_L4) = pct(t[0x27]);
    /* the TVA (the bias's directions: UPPER, LOWER, UP&LOW; the pan: L50 .. R50, then RND, ALT-L, ALT-R) */
    T(TP_LEVEL) = pct(t[0x28]);
    { static const float BD[3] = { BD_UPPER, BD_LOWER, BD_BOTH }; T(TP_BIAS_DIR) = BD[t[0x29] > 2 ? 0 : t[0x29]]; }
    T(TP_BIAS_PT) = clampf((float)t[0x2A] / 127.0f, 0, 1);
    T(TP_BIAS_LVL) = (float)(t[0x2B] > 20 ? 10 : t[0x2B]);
    if (t[0x2C] <= 100) { T(TP_PAN) = pct(t[0x2C]); T(TP_PAN_MODE) = PM_PAN; }
    else { T(TP_PAN) = 0.5f; T(TP_PAN_MODE) = (float)(t[0x2C] - 100 > 3 ? 1 : t[0x2C] - 100); }
    T(TP_PAN_KF) = (float)(t[0x2D] > 14 ? 7 : t[0x2D]);
    T(TP_VELO) = pct(t[0x2E]); T(TP_A_TVELO) = pct(t[0x2F]); T(TP_A_TKF) = (float)(t[0x30] > 20 ? 10 : t[0x30]);
    T(TP_AE_T1) = pct(t[0x31]); T(TP_AE_L1) = pct(t[0x32]); T(TP_AE_T2) = pct(t[0x33]); T(TP_AE_L2) = pct(t[0x34]);
    T(TP_AE_T3) = pct(t[0x35]); T(TP_AE_LS) = pct(t[0x36]); T(TP_AE_T4) = pct(t[0x37]);
    T(TP_VCURVE) = (float)(t[0x38] > 6 ? 2 : t[0x38]);
    T(TP_HOLD) = t[0x39] ? 1.0f : 0.0f;
    /* the LFOs (the offset's order: +, 0, -) */
    for (int l = 0; l < 2; l++) {
        const uint8_t *o = t + (l ? 0x43 : 0x3A);
        int b = TP_LFO(l);
        v[TP(k, b + LF_WAVE)] = (float)(o[0] & 7);
        v[TP(k, b + LF_RATE)] = pct(o[1]);
        v[TP(k, b + LF_DELAY)] = pct(o[2] > 100 ? 100 : o[2]);       /* (REL: as long as it gets) */
        v[TP(k, b + LF_FADE)] = pct(o[3]);
        v[TP(k, b + LF_OFS)] = (float)(2 - (o[4] > 2 ? 1 : o[4]));
        v[TP(k, b + LF_KEY)] = o[5] ? 1.0f : 0.0f;
        v[TP(k, b + LF_PITCH)] = pct(o[6]); v[TP(k, b + LF_TVF)] = pct(o[7]); v[TP(k, b + LF_TVA)] = pct(o[8]);
    }
    /* the control matrix (the JD's destinations start at PITCH: JD-NEIN's list has OFF before them) */
    for (int c = 0; c < 2; c++)
        for (int d = 0; d < 4; d++) {
            const uint8_t *x = t + (c ? 0x54 : 0x4C) + 2 * d;
            int base = c ? TP_C2_D1 : TP_C1_D1;
            v[TP(k, base + 2 * d)] = (float)(x[0] > 11 ? 0 : x[0] + 1);
            v[TP(k, base + 2 * d + 1)] = pct(x[1]);
        }
#undef T
}

void jn_syx_patch(const uint8_t *p, float *v)
{
    for (int i = 0; i < JN_NPARAM; i++) v[i] = jn_param_info(i)->def;
    v[P_LEVEL] = pct(p[0x10]);
    v[P_PAN] = pct(p[0x11]);
    v[P_ANALOG] = pct(p[0x12]);
    v[P_PRIORITY] = p[0x13] ? 1.0f : 0.0f;
    v[P_BEND_DN] = clampf((float)p[0x14] / 48.0f, 0, 1);
    v[P_BEND_UP] = clampf((float)p[0x15] / 12.0f, 0, 1);
    v[P_CSRC1] = (float)(p[0x16] > 5 ? 0 : p[0x16]);
    v[P_CSRC2] = (float)(p[0x17] > 5 ? 1 : p[0x17]);
    int layer = p[0x18], active = p[0x19];
    v[P_EDIT_TONE] = (float)(active & 1 ? 0 : active & 2 ? 1 : active & 4 ? 2 : active & 8 ? 3 : 0);
    v[P_PORTA] = p[0x1A] ? 1.0f : 0.0f;
    v[P_PORTA_MODE] = p[0x1B] ? 1.0f : 0.0f;
    v[P_PORTA_TYPE] = p[0x1C] ? 1.0f : 0.0f;
    v[P_PORTA_TIME] = pct(p[0x1D]);
    v[P_SOLO] = p[0x1E] ? 1.0f : 0.0f;
    v[P_LEGATO] = p[0x1F] ? 1.0f : 0.0f;
    v[P_SYNC_MASTER] = (float)(p[0x20] > 4 ? 0 : p[0x20]);
    v[P_EQ_LOWF] = p[0x21] ? 1.0f : 0.0f;
    v[P_EQ_LOW] = clampf((float)p[0x22] / 30.0f, 0, 1);
    v[P_EQ_MIDF] = (float)(p[0x23] >= JN_NEQMID ? JN_NEQMID - 1 : p[0x23]);
    v[P_EQ_MIDQ] = (float)(p[0x24] > 4 ? 1 : p[0x24]);
    v[P_EQ_MID] = clampf((float)p[0x25] / 30.0f, 0, 1);
    v[P_EQ_HIGHF] = p[0x26] ? 1.0f : 0.0f;
    v[P_EQ_HIGH] = clampf((float)p[0x27] / 30.0f, 0, 1);
    v[P_STRUCT_AB] = (float)(p[0x28] > 5 ? 0 : p[0x28]);
    v[P_STRUCT_CD] = (float)(p[0x29] > 5 ? 0 : p[0x29]);
    for (int k = 0; k < 4; k++) {
        tone(p + TONE_AT + k * TONE_SIZE, k, v);
        v[TP(k, TP_ON)] = (layer >> k) & 1 ? 1.0f : 0.0f;
        v[TP(k, TP_KEY_LO)] = clampf((float)p[0x2A + k] / 127.0f, 0, 1);
        v[TP(k, TP_KEY_HI)] = clampf((float)p[0x2E + k] / 127.0f, 0, 1);
        v[TP(k, TP_VR_MODE)] = (float)(p[0x32 + k] > 2 ? 0 : p[0x32 + k]);
        v[TP(k, TP_VR_POINT)] = clampf((float)p[0x36 + k] / 127.0f, 0, 1);
        v[TP(k, TP_VR_FADE)] = clampf((float)p[0x3A + k] / 127.0f, 0, 1);
    }
    /* the effects */
    v[P_FX_BAL] = pct(p[0x3E]);
    v[P_FXC1_SRC] = (float)(p[0x3F] > 5 ? 0 : p[0x3F]); v[P_FXC1_DST] = (float)(p[0x40] >= NFXD ? 0 : p[0x40]); v[P_FXC1_AMT] = pct(p[0x41]);
    v[P_FXC2_SRC] = (float)(p[0x42] > 5 ? 1 : p[0x42]); v[P_FXC2_DST] = (float)(p[0x43] >= NFXD ? 0 : p[0x43]); v[P_FXC2_AMT] = pct(p[0x44]);
    int aseq = p[0x45] >= JN_NASEQ ? 0 : p[0x45];
    v[P_A_SEQ] = (float)aseq;
    {
        /* each switch belongs to a place in the chain, not to an effect */
        static const int ON[4] = { P_DS_ON, P_PH_ON, P_SP_ON, P_EH_ON };
        for (int b = 0; b < 4; b++) v[ON[JN_ASEQ[aseq][b]]] = p[0x46 + b] ? 1.0f : 0.0f;
    }
    v[P_DS_TYPE] = (float)(p[0x4A] > 6 ? 0 : p[0x4A]); v[P_DS_DRIVE] = pct(p[0x4B]); v[P_DS_LEVEL] = pct(p[0x4C]);
    v[P_PH_MANUAL] = inv_ph_manual(ph_manual(p[0x4D]));
    v[P_PH_RATE] = inv_rate10(0.1f * (float)(p[0x4E] + 1));
    v[P_PH_DEPTH] = pct(p[0x4F]); v[P_PH_RES] = pct(p[0x50]); v[P_PH_MIX] = pct(p[0x51]);
    for (int b = 0; b < 6; b++) v[P_SP_B1 + b] = clampf((float)p[0x52 + b] / 30.0f, 0, 1);
    v[P_SP_WIDTH] = (float)(p[0x58] > 4 ? 2 : p[0x58]);
    v[P_EH_SENS] = pct(p[0x59]); v[P_EH_MIX] = pct(p[0x5A]);
    int bseq = p[0x5B] >= JN_NBSEQ ? 0 : p[0x5B];
    v[P_B_SEQ] = (float)bseq;
    {
        static const int BS[JN_NBSEQ][3] = { { 0, 1, 2 }, { 0, 2, 1 }, { 1, 0, 2 }, { 1, 2, 0 }, { 2, 0, 1 }, { 2, 1, 0 } };
        static const int ON[3] = { P_CH_ON, P_DL_ON, P_RV_ON };
        for (int b = 0; b < 3; b++) v[ON[BS[bseq][b]]] = p[0x5C + b] ? 1.0f : 0.0f;
    }
    v[P_CH_RATE] = inv_rate10(0.1f * (float)(p[0x5F] + 1));
    v[P_CH_DEPTH] = pct(p[0x60]);
    v[P_CH_DELAY] = inv_ch_delay(ch_delay(p[0x61]));
    v[P_CH_FB] = fb98(p[0x62]);
    v[P_CH_LEVEL] = pct(p[0x63]);
    v[P_DL_CTAP] = inv_dl_tap(dl_tap((p[0x65] & 1) * 128 + p[0x66])); v[P_DL_CLVL] = pct(p[0x67]);
    v[P_DL_LTAP] = inv_dl_tap(dl_tap((p[0x68] & 1) * 128 + p[0x69])); v[P_DL_LLVL] = pct(p[0x6A]);
    v[P_DL_RTAP] = inv_dl_tap(dl_tap((p[0x6B] & 1) * 128 + p[0x6C])); v[P_DL_RLVL] = pct(p[0x6D]);
    v[P_DL_FB] = fb98(p[0x6E]);
    int rt = p[0x6F] >= NRV ? RV_HALL1 : p[0x6F];
    v[P_RV_TYPE] = (float)rt;
    v[P_RV_PRE] = clampf((float)p[0x70] / 120.0f, 0, 1);
    v[P_RV_ER] = pct(p[0x71]);
    v[P_RV_HF] = (float)(p[0x72] > 16 ? 16 : p[0x72]);
    v[P_RV_TIME] = inv_rv_time(rv_time(p[0x73], rt >= RV_GATE), rt >= RV_GATE);
    v[P_RV_LEVEL] = pct(p[0x74]);
    v[P_OCTAVE] = (float)(p[0x75] > 2 ? 1 : p[0x75]);
}

/* ---------------------------------------------------------------------------------- the dump --- */
/* where patches lie (in the JD's address space, its four 7-bit bytes as one number) */
typedef struct { uint32_t at; char where[8]; } slot_t;
static uint32_t addr4(int a, int b, int c, int d) { return (((uint32_t)a * 128u + (uint32_t)b) * 128u + (uint32_t)c) * 128u + (uint32_t)d; }

#define NSLOT (1 + 7 + 64 + 64)
static void slots(slot_t *s)
{
    int k = 0;
    s[k].at = addr4(3, 0, 0, 0); strcpy(s[k++].where, "TEMP");
    for (int i = 0; i < 7; i++) { s[k].at = addr4(2, i, 0, 0); s[k].where[0] = 0; strcpy(s[k].where, "PART "); s[k].where[5] = (char)('1' + i); s[k++].where[6] = 0; }
    for (int i = 0; i < 64; i++) {
        s[k].at = addr4(6, i, 0, 0);
        s[k].where[0] = 'I'; s[k].where[1] = '-'; s[k].where[2] = (char)('1' + i / 8); s[k].where[3] = (char)('1' + i % 8); s[k].where[4] = 0;
        k++;
    }
    for (int i = 0; i < 64; i++) {
        s[k].at = addr4(10, i, 0, 0);
        s[k].where[0] = 'C'; s[k].where[1] = '-'; s[k].where[2] = (char)('1' + i / 8); s[k].where[3] = (char)('1' + i % 8); s[k].where[4] = 0;
        k++;
    }
}

int jn_syx_read(const uint8_t *data, size_t n, jn_syx_patch_t *out, int max)
{
    slot_t sl[NSLOT];
    slots(sl);
    uint8_t *mem = (uint8_t *)calloc(NSLOT, PATCH_SIZE);
    uint16_t *got = (uint16_t *)calloc(NSLOT, sizeof(uint16_t));
    uint8_t *seen = (uint8_t *)calloc((size_t)NSLOT * PATCH_SIZE, 1);
    if (!mem || !got || !seen) { free(mem); free(got); free(seen); return 0; }
    size_t i = 0;
    while (i < n) {
        if (data[i] != 0xF0) { i++; continue; }
        size_t e = i + 1;
        while (e < n && data[e] != 0xF7) e++;
        if (e >= n) break;
        /* F0 41 dev 57 12 a b c d data.. sum F7 */
        const uint8_t *m = data + i;
        size_t len = e - i + 1;
        if (len >= 12 && m[1] == 0x41 && m[3] == 0x57 && m[4] == 0x12) {
            size_t nd = len - 11;
            unsigned sum = 0;
            for (size_t k = 5; k < len - 2; k++) sum += m[k];
            int ok = ((sum + m[len - 2]) & 0x7F) == 0;
            if (ok) {
                uint32_t at = addr4(m[5], m[6], m[7], m[8]);
                for (size_t k = 0; k < nd; k++) {
                    uint32_t a = at + (uint32_t)k;
                    for (int s = 0; s < NSLOT; s++)
                        if (a >= sl[s].at && a < sl[s].at + PATCH_SIZE) {
                            size_t o = (size_t)s * PATCH_SIZE + (a - sl[s].at);
                            mem[o] = m[9 + k] & 0x7F;
                            if (!seen[o]) { seen[o] = 1; got[s]++; }
                            break;
                        }
                }
            }
        }
        i = e + 1;
    }
    int found = 0;
    for (int s = 0; s < NSLOT && found < max; s++) {
        if (got[s] < PATCH_SIZE * 9 / 10) continue;                   /* (only patches that came whole, or nearly) */
        const uint8_t *p = mem + (size_t)s * PATCH_SIZE;
        jn_syx_patch_t *o = &out[found++];
        int len = 16;
        for (int c = 0; c < 16; c++) { uint8_t ch = p[c]; o->name[c] = (char)(ch >= 0x20 && ch < 0x7F ? ch : ' '); }
        while (len > 0 && o->name[len - 1] == ' ') len--;
        o->name[len] = 0;
        if (len == 0) strcpy(o->name, sl[s].where);
        strcpy(o->where, sl[s].where);
        jn_syx_patch(p, o->v);
    }
    free(mem); free(got); free(seen);
    return found;
}
