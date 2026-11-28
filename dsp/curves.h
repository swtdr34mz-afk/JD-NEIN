/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (JD-NEIN) */
/* The sliders' curves: from a slider's 0..1 to its unit. Shared by the engine and the display's texts. */
#pragma once
#include <math.h>

static inline float jc_bip(float v) { return (v - 0.5f) * 2.0f; }                           /* -1 .. 1 */
static inline float jc_bip2(float v) { float e = jc_bip(v); return e * fabsf(e); }          /* fine near the middle */
static inline float jc_time(float v) { return v < 0.004f ? 0.0f : 0.001f * powf(20000.0f, v); }   /* 0, 1 ms .. 20 s */
static inline float jc_cutoff(float v) { return 20.0f * powf(1000.0f, v); }                /* 20 Hz .. 20 kHz */
static inline float jc_coarse(float v) { return (float)lroundf((v - 0.5f) * 96.0f); }       /* -48 .. +48 semitones */
static inline float jc_fine(float v) { return (v - 0.5f) * 100.0f; }                        /* +-50 cents */
static inline float jc_random(float v) { return 1200.0f * v * v; }                          /* cents, at most */
static inline float jc_lfo(float v) { return 0.05f * powf(600.0f, v); }                     /* 0.05 .. 30 Hz */
static inline float jc_lfo_delay(float v) { return v < 0.004f ? 0.0f : 0.002f * powf(2500.0f, v); }   /* 0 .. 5 s */
static inline float jc_lfo_fade(float v) { return jc_bip(v) * 5.0f; }                       /* s: + fades in, - out */
static inline float jc_porta(float v) { return 0.002f * powf(5000.0f, v); }                 /* s per octave */
static inline float jc_pe_depth(float v) { return jc_bip2(v) * 36.0f; }                     /* semitones at level 1 */
static inline float jc_fe_depth(float v) { return jc_bip2(v) * 8.0f; }                      /* octaves at level 1 */
static inline float jc_plfo(float v) { return jc_bip2(v) * 24.0f; }                         /* semitones */
static inline float jc_flfo(float v) { return jc_bip2(v) * 4.0f; }                          /* octaves */
static inline int jc_note(float v) { return (int)lroundf(v * 127.0f); }                     /* a MIDI note */
static inline float jc_at_bend(float v) { return jc_bip(v) * 12.0f; }
static inline float jc_eq_mid(float v) { return 200.0f * powf(40.0f, v); }                  /* 200 Hz .. 8 kHz */
static inline float jc_db15(float v) { return jc_bip(v) * 15.0f; }
static inline float jc_ch_rate(float v) { return 0.1f * powf(100.0f, v); }                  /* 0.1 .. 10 Hz */
static inline float jc_ch_delay(float v) { return 0.0005f + 0.0495f * v * v; }             /* 0.5 .. 50 ms */
static inline float jc_dl_time(float v) { return 1.2f * v; }                                /* 0 .. 1.2 s */
static inline float jc_rv_time(float v) { return 0.1f * powf(200.0f, v); }                  /* 0.1 .. 20 s */
static inline float jc_rv_pre(float v) { return 0.12f * v; }                                /* 0 .. 120 ms */
static inline float jc_ph_manual(float v) { return 50.0f * powf(160.0f, v); }               /* 50 Hz .. 8 kHz */
static inline float jc_ph_rate(float v) { return 0.05f * powf(200.0f, v); }                 /* 0.05 .. 10 Hz */
static inline float jc_tune(float v) { return jc_bip(v) * 50.0f; }                          /* cents */
