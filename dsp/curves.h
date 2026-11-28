/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (JD-NEIN) */
/* From a parameter's 0..1 to its unit - the curves the JD-990's manual draws. Shared by the engine and the display.
 * A slider's 0..1 is the JD's 0..100; a bipolar one's is -50..+50 (jc_bip: -1..1). */
#pragma once
#include <math.h>

static inline float jc_bip(float v) { return (v - 0.5f) * 2.0f; }                           /* -1 .. 1 (-50 .. +50) */
static inline float jc_bip2(float v) { float e = jc_bip(v); return e * fabsf(e); }

/* the envelopes' times, 0 .. 100: flat a long way, then rising steeply to about 30 s (the manual's "Time Curve") */
static inline float jc_time(float v) { return v <= 0.0f ? 0.0f : 0.0015f + 30.0f * powf(v, 3.6f); }
/* the TVA's levels, 0 .. 100: the manual's "Level Curve" (in decibels: the straight segments decay as a real sound) */
static inline float jc_tva_level(float l)
{
    if (l <= 0.0f) return 0.0f;
    float a = powf(10.0f, -2.4f * (1.0f - l));                  /* 48 dB across */
    return l < 0.04f ? a * l / 0.04f : a;
}
/* the TVF's levels, 0 .. 100 (the change they make, in cutoff units, with the depth at +50) */
static inline float jc_tvf_level(float l) { return l <= 0 ? 0 : powf(l, 2.2f); }
/* the pitch envelope's levels, -50 .. +50: up to an octave above, three below (with the depth at +12) */
static inline float jc_pitch_level(float b)
{
    return b >= 0 ? 12.0f * powf(b, 1.7f) : -36.0f * powf(-b, 2.3f);
}
/* the cutoff, 0 .. 100 units: 100 units are ten octaves */
static inline float jc_cutoff_hz(float units) { return 20.0f * powf(2.0f, units * 0.1f); }
static inline float jc_coarse(float v) { return (float)lroundf((v - 0.5f) * 96.0f); }       /* -48 .. +48 */
static inline float jc_fine(float v) { return (v - 0.5f) * 100.0f; }                        /* -50 .. +50 cents */
static inline float jc_random(float v) { return 600.0f * v * v; }                           /* cents at most */
static inline float jc_lfo(float v) { return 0.05f * powf(600.0f, v); }                     /* 0.05 .. 30 Hz */
static inline float jc_lfo_delay(float v) { return v <= 0.0f ? 0.0f : 10.0f * v * v * v; }  /* 0 .. 10 s */
static inline float jc_lfo_fade(float v) { float b = jc_bip(v); return (b < 0 ? -1.0f : 1.0f) * 10.0f * b * b; }
static inline float jc_lfo_pitch(float v) { return jc_bip2(v) * 12.0f; }                    /* semitones */
static inline float jc_tdelay(float v) { return 5.0f * v; }                                 /* 0 .. 5 s */
static inline float jc_porta(float v) { return 0.003f + 6.0f * v * v * v; }
static inline float jc_kf_cut(float v) { return -1.0f + 2.5f * v; }                         /* -100 .. +150 % */
static inline int jc_note(float v) { return (int)lroundf(v * 127.0f); }
static inline float jc_db15(float v) { return jc_bip(v) * 15.0f; }
static inline float jc_ph_manual(float v) { return 50.0f * powf(300.0f, v); }               /* 50 Hz .. 15 kHz */
static inline float jc_rate10(float v) { return 0.1f * powf(100.0f, v); }                   /* 0.1 .. 10 Hz */
static inline float jc_ch_delay(float v) { return 0.0001f + 0.0499f * v * v; }              /* 0.1 .. 50 ms */
static inline float jc_dl_tap(float v) { return 0.0001f + 2.9999f * v * v; }                /* 0.1 ms .. 3 s */
static inline float jc_rv_pre(float v) { return 0.12f * v; }
static inline float jc_rv_time(float v, int short_type)                                     /* 0.1 .. 20 s; 5 .. 500 ms */
{
    return short_type ? 0.005f * powf(100.0f, v) : 0.1f * powf(200.0f, v);
}
static inline float jc_tune(float v) { return jc_bip(v) * 50.0f; }                          /* cents */
