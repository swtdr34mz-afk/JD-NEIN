/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (JD-NEIN) */
/* JD-NEIN's effects, as the JD-990's:
 *   EQ      a low shelf (200 / 400 Hz), a parametric mid, a high shelf (4 / 8 kHz)
 *   GROUP A DISTORTION (seven types, oversampled), PHASER (eight stages), SPECTRUM (six fixed bands, a width) and
 *           ENHANCER, in any of the 24 orders, each on or off
 *   GROUP B CHORUS (stereo, with feedback), DELAY (three taps: the centre one with feedback, each its level, up to
 *           3 s), REVERB (ROOM 1/2, HALL 1-4, GATE, REVERSE, FLYING 1/2: an eight-line feedback delay network), in
 *           any of the six orders
 *   BALANCE between what leaves group A (the dry sound and FX A) and what group B adds
 * All memory taken in fx_new / fx_set_rate (never while rendering). */
#pragma once

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    /* EQ (Hz, dB) */
    float eq_lowf, eq_low, eq_midf, eq_midq, eq_mid, eq_highf, eq_high;
    /* EFX A */
    int a_seq;
    int ds_on, ds_type; float ds_drive, ds_level;
    int ph_on; float ph_manual, ph_rate, ph_depth, ph_res, ph_mix;
    int sp_on, sp_width; float sp_band[6];
    int eh_on; float eh_sens, eh_mix;
    /* GROUP B */
    int b_seq;
    int ch_on; float ch_rate, ch_depth, ch_delay, ch_fb, ch_level;
    int dl_on; float dl_tap[3], dl_lvl[3], dl_fb;              /* centre, left, right (s, 0..1); fb -0.98 .. 0.98 */
    int rv_on, rv_type; float rv_pre, rv_er, rv_time, rv_hf, rv_level;   /* rv_hf: Hz, 0 = bypass */
    float balance;                                             /* 0: dry / FX A only .. 1: FX B only */
} fx_params_t;

typedef struct fx fx_t;
fx_t *fx_new(float sample_rate);
void fx_free(fx_t *f);
void fx_set_rate(fx_t *f, float sample_rate);   /* (clears) */
void fx_clear(fx_t *f);
void fx_process(fx_t *f, const fx_params_t *p, float *l, float *r, int n);   /* in place */

#ifdef __cplusplus
}
#endif
