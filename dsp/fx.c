/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (JD-NEIN) */
#include "fx.h"
#include "jdn.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

#define PI 3.14159265358979f
#define TWO_PI 6.28318530717959f

/* ------------------------------------------------------------------------------ biquads --- */
typedef struct { float b0, b1, b2, a1, a2, z1[2], z2[2]; } bq_t;
enum { BQ_LP, BQ_HP, BQ_BP, BQ_PEAK, BQ_LSHELF, BQ_HSHELF };

static void bq_set(bq_t *q, int type, float f, float Q, float db, float sr)
{
    if (f > sr * 0.45f) f = sr * 0.45f;
    if (f < 10.0f) f = 10.0f;
    float w = TWO_PI * f / sr, cw = cosf(w), sw = sinf(w), al = sw / (2.0f * Q), A = powf(10.0f, db / 40.0f);
    float b0 = 1, b1 = 0, b2 = 0, a0 = 1, a1 = 0, a2 = 0;
    switch (type) {
    case BQ_LP: b0 = (1 - cw) * 0.5f; b1 = 1 - cw; b2 = b0; a0 = 1 + al; a1 = -2 * cw; a2 = 1 - al; break;
    case BQ_HP: b0 = (1 + cw) * 0.5f; b1 = -(1 + cw); b2 = b0; a0 = 1 + al; a1 = -2 * cw; a2 = 1 - al; break;
    case BQ_BP: b0 = al; b1 = 0; b2 = -al; a0 = 1 + al; a1 = -2 * cw; a2 = 1 - al; break;
    case BQ_PEAK: b0 = 1 + al * A; b1 = -2 * cw; b2 = 1 - al * A; a0 = 1 + al / A; a1 = -2 * cw; a2 = 1 - al / A; break;
    case BQ_LSHELF: {
        float s = 2 * sqrtf(A) * al;
        b0 = A * ((A + 1) - (A - 1) * cw + s); b1 = 2 * A * ((A - 1) - (A + 1) * cw); b2 = A * ((A + 1) - (A - 1) * cw - s);
        a0 = (A + 1) + (A - 1) * cw + s; a1 = -2 * ((A - 1) + (A + 1) * cw); a2 = (A + 1) + (A - 1) * cw - s;
        break;
    }
    case BQ_HSHELF: {
        float s = 2 * sqrtf(A) * al;
        b0 = A * ((A + 1) + (A - 1) * cw + s); b1 = -2 * A * ((A - 1) + (A + 1) * cw); b2 = A * ((A + 1) + (A - 1) * cw - s);
        a0 = (A + 1) - (A - 1) * cw + s; a1 = 2 * ((A - 1) - (A + 1) * cw); a2 = (A + 1) - (A - 1) * cw - s;
        break;
    }
    }
    q->b0 = b0 / a0; q->b1 = b1 / a0; q->b2 = b2 / a0; q->a1 = a1 / a0; q->a2 = a2 / a0;
}
static inline float bq_run(bq_t *q, int c, float x)
{
    float y = q->b0 * x + q->z1[c];
    q->z1[c] = q->b1 * x - q->a1 * y + q->z2[c];
    q->z2[c] = q->b2 * x - q->a2 * y;
    return y;
}
static void bq_clear(bq_t *q) { q->z1[0] = q->z1[1] = q->z2[0] = q->z2[1] = 0; }

static inline float frac_read(const float *buf, int len, int w, float delay)
{
    float rp = (float)w - delay;
    while (rp < 0) rp += (float)len;
    int i0 = (int)rp;
    float fr = rp - (float)i0;
    int i1 = i0 + 1; if (i1 >= len) i1 -= len;
    if (i0 >= len) i0 -= len;
    return buf[i0] + (buf[i1] - buf[i0]) * fr;
}

/* --------------------------------------------------------------------------- the reverb --- */
#define RV_N 8
typedef struct {
    float *line[RV_N]; int len[RV_N], cap[RV_N], w[RV_N];
    float lp[RV_N];
    float *pre; int pre_len, pre_w;
    float mph, gate, env;
    /* the input's diffusion: four all-passes smear each sound into a dense wash before the tank */
    float *ap[4]; int ap_len[4], ap_w[4];
} reverb_t;
static const float AP_MS[4] = { 4.77f, 3.59f, 12.73f, 9.31f };

/* each type: the lines' lengths (ms, scaled), its size, the early reflections' pattern, its modulation */
typedef struct { float size, er_spread, mod, decay_mul, hf_mul; } rv_type_t;
static const rv_type_t RVT[NRV] = {
    { 0.35f, 0.25f, 0.10f, 0.6f, 1.0f },     /* ROOM 1 */
    { 0.50f, 0.35f, 0.15f, 0.8f, 0.9f },     /* ROOM 2 */
    { 0.80f, 0.55f, 0.25f, 1.0f, 1.0f },     /* HALL 1 */
    { 1.00f, 0.70f, 0.30f, 1.2f, 0.85f },    /* HALL 2 */
    { 1.20f, 0.80f, 0.35f, 1.5f, 0.8f },     /* HALL 3 */
    { 1.45f, 1.00f, 0.40f, 1.8f, 0.7f },     /* HALL 4 */
    { 0.60f, 0.40f, 0.10f, 1.0f, 1.0f },     /* GATE */
    { 0.60f, 0.40f, 0.10f, 1.0f, 1.0f },     /* REVERSE */
    { 1.00f, 0.70f, 1.40f, 1.3f, 0.9f },     /* FLYING 1 */
    { 1.30f, 0.90f, 2.20f, 1.7f, 0.8f },     /* FLYING 2 */
};
static const float RV_MS[RV_N] = { 29.7f, 37.1f, 41.1f, 43.7f, 53.3f, 59.9f, 67.7f, 73.1f };
static const float ER_MS[8] = { 7.1f, 11.3f, 17.9f, 23.3f, 31.7f, 41.9f, 53.1f, 67.3f };
static const float ER_G[8] = { 0.9f, -0.75f, 0.65f, 0.55f, -0.45f, 0.38f, -0.3f, 0.22f };

/* ---------------------------------------------------------------------------- the whole --- */
struct fx {
    float fxg[7];                        /* each effect's fade in and out (A: DS PH SP EH, B: CH DL RV) */
    float sr;
    bq_t eq[3];
    float last_eq[7];
    /* distortion */
    bq_t ds_pre, ds_post, ds_aa_up, ds_aa_dn;
    float ds_prev[2];
    int last_ds_type; float last_ds_drive;
    /* phaser */
    float ph_ap[2][8], ph_fb[2], ph_lfo;
    /* spectrum, enhancer */
    bq_t sp[6]; float last_sp[7];
    bq_t eh_hp, eh_hp2;
    /* chorus */
    float *ch_buf[2]; int ch_len, ch_w; float ch_ph, ch_fbz[2], ch_lp[2];
    /* delay */
    float *dl_buf; int dl_len, dl_w; float dl_t[3], dl_lp, dl_hp;
    float bal_a[2];
    /* reverb */
    reverb_t rv;
    int last_rv_type;
    /* the output stage: after the JD's converters - a little low-mid body, the top rounded */
    bq_t out_body, out_top;
};

static void alloc_all(fx_t *f)
{
    float sr = f->sr;
    f->ch_len = (int)(sr * 0.08f) + 8;
    for (int c = 0; c < 2; c++) f->ch_buf[c] = (float *)calloc((size_t)f->ch_len, sizeof(float));
    f->dl_len = (int)(sr * 3.05f) + 8;
    f->dl_buf = (float *)calloc((size_t)f->dl_len, sizeof(float));
    for (int i = 0; i < RV_N; i++) {
        f->rv.cap[i] = (int)(RV_MS[i] * 0.001f * 1.5f * 1.1f * sr) + 64;
        f->rv.line[i] = (float *)calloc((size_t)f->rv.cap[i], sizeof(float));
    }
    f->rv.pre_len = (int)(sr * 0.9f) + 8;
    f->rv.pre = (float *)calloc((size_t)f->rv.pre_len, sizeof(float));
    for (int i = 0; i < 4; i++) {
        f->rv.ap_len[i] = (int)(AP_MS[i] * 0.001f * sr) + 1;
        f->rv.ap[i] = (float *)calloc((size_t)f->rv.ap_len[i], sizeof(float));
    }
}
static void free_all(fx_t *f)
{
    for (int c = 0; c < 2; c++) { free(f->ch_buf[c]); f->ch_buf[c] = 0; }
    free(f->dl_buf); f->dl_buf = 0;
    for (int i = 0; i < RV_N; i++) { free(f->rv.line[i]); f->rv.line[i] = 0; }
    free(f->rv.pre); f->rv.pre = 0;
    for (int i = 0; i < 4; i++) { free(f->rv.ap[i]); f->rv.ap[i] = 0; }
}

fx_t *fx_new(float sr)
{
    fx_t *f = (fx_t *)calloc(1, sizeof(fx_t));
    f->sr = sr > 8000 ? sr : 44100;
    alloc_all(f);
    fx_clear(f);
    return f;
}
void fx_free(fx_t *f) { if (!f) return; free_all(f); free(f); }
void fx_set_rate(fx_t *f, float sr)
{
    free_all(f);
    f->sr = sr > 8000 ? sr : 44100;
    alloc_all(f);
    fx_clear(f);
}

void fx_clear(fx_t *f)
{
    for (int i = 0; i < 3; i++) bq_clear(&f->eq[i]);
    for (int i = 0; i < 7; i++) f->last_eq[i] = -1e9f;
    bq_clear(&f->ds_pre); bq_clear(&f->ds_post); bq_clear(&f->ds_aa_up); bq_clear(&f->ds_aa_dn);
    f->ds_prev[0] = f->ds_prev[1] = 0; f->last_ds_type = -1; f->last_ds_drive = -1;
    memset(f->ph_ap, 0, sizeof f->ph_ap); f->ph_fb[0] = f->ph_fb[1] = 0; f->ph_lfo = 0;
    for (int i = 0; i < 6; i++) bq_clear(&f->sp[i]);
    for (int i = 0; i < 7; i++) f->last_sp[i] = -1e9f;
    bq_set(&f->eh_hp, BQ_HP, 2500, 0.707f, 0, f->sr); bq_clear(&f->eh_hp);
    bq_set(&f->eh_hp2, BQ_HP, 3500, 0.707f, 0, f->sr); bq_clear(&f->eh_hp2);
    for (int c = 0; c < 2; c++) { memset(f->ch_buf[c], 0, sizeof(float) * (size_t)f->ch_len); f->ch_fbz[c] = 0; f->ch_lp[c] = 0; }
    f->ch_w = 0; f->ch_ph = 0;
    memset(f->dl_buf, 0, sizeof(float) * (size_t)f->dl_len);
    f->dl_w = 0; f->dl_t[0] = f->dl_t[1] = f->dl_t[2] = -1; f->dl_lp = 0; f->dl_hp = 0;
    for (int i = 0; i < RV_N; i++) { memset(f->rv.line[i], 0, sizeof(float) * (size_t)f->rv.cap[i]); f->rv.w[i] = 0; f->rv.lp[i] = 0; }
    memset(f->rv.pre, 0, sizeof(float) * (size_t)f->rv.pre_len);
    f->rv.pre_w = 0; f->rv.mph = 0; f->rv.gate = 0; f->rv.env = 0;
    for (int i = 0; i < 4; i++) { memset(f->rv.ap[i], 0, sizeof(float) * (size_t)f->rv.ap_len[i]); f->rv.ap_w[i] = 0; }
    f->last_rv_type = -1;
    bq_set(&f->out_body, BQ_PEAK, 240.0f, 0.7f, 0.8f, f->sr); bq_clear(&f->out_body);
    bq_set(&f->out_top, BQ_HSHELF, 15000.0f, 0.6f, -1.2f, f->sr); bq_clear(&f->out_top);
}

/* ----------------------------------------------------------------------------- the parts --- */
static const float DS_TONE[7] = { 3200, 6000, 4800, 3000, 7500, 4200, 5200 };
static const float DS_GAIN[7] = { 18, 45, 40, 80, 60, 110, 260 };

static inline float shape(int type, float x)
{
    switch (type) {
    case DS_MELLOW: return tanhf(x);
    case DS_OVER: return tanhf(x + 0.25f) - 0.2449f;                         /* (asymmetric: even harmonics) */
    case DS_CRY: return tanhf(1.3f * x) * 0.9f;
    case DS_MDIST: return x / (1.0f + fabsf(x));
    case DS_LIGHT: { float y = x / sqrtf(1.0f + x * x); return y; }
    case DS_FAT: return tanhf(x + 0.1f * x * x);
    default: {                                                                  /* FUZZ: hard, a little rectified */
        float y = x > 1 ? 1 : x < -1 ? -1 : x;
        return 0.8f * y + 0.25f * fabsf(y) - 0.1f;
    }
    }
}

static void distortion(fx_t *f, const fx_params_t *p, float *x, int c)
{
    float in = bq_run(&f->ds_pre, c, *x);
    float g = 1.0f + p->ds_drive * p->ds_drive * DS_GAIN[p->ds_type];
    /* two times oversampled: the halfway point, both shaped, the anti-alias filter, every second one kept */
    float a = 0.5f * (in + f->ds_prev[c]);
    f->ds_prev[c] = in;
    float y0 = bq_run(&f->ds_aa_up, c, shape(p->ds_type, a * g));
    float y1 = bq_run(&f->ds_aa_up, c, shape(p->ds_type, in * g));
    (void)y0;
    float y = bq_run(&f->ds_post, c, y1);
    float comp = 0.7f / (0.6f + 0.4f * tanhf(g * 0.05f));
    *x = y * p->ds_level * comp;
}

static void phaser_tick(fx_t *f, const fx_params_t *p, float *l, float *r)
{
    float inc = p->ph_rate / f->sr;
    f->ph_lfo += inc; if (f->ph_lfo >= 1) f->ph_lfo -= 1;
    float *io[2] = { l, r };
    for (int c = 0; c < 2; c++) {
        float ph = f->ph_lfo + (c ? 0.25f : 0.0f);
        float lfo = sinf(TWO_PI * ph);
        float fc = p->ph_manual * powf(2.0f, p->ph_depth * 2.5f * lfo);
        if (fc > f->sr * 0.45f) fc = f->sr * 0.45f;
        float t = tanf(PI * fc / f->sr), a = (t - 1) / (t + 1);
        float x = *io[c] + f->ph_fb[c] * p->ph_res * 0.85f, y = x;
        for (int s = 0; s < 8; s++) {
            float z = f->ph_ap[c][s];
            float o = a * y + z;
            f->ph_ap[c][s] = y - a * o;
            y = o;
        }
        f->ph_fb[c] = y;
        *io[c] = (*io[c] + p->ph_mix * y) / (1.0f + 0.5f * p->ph_mix);
    }
}

static const float SP_F[6] = { 250, 500, 1000, 2000, 4000, 8000 };
static const float SP_Q[5] = { 6.0f, 3.5f, 2.0f, 1.2f, 0.7f };      /* WIDTH 1 (narrow) .. 5 (wide) */

static void effect_a(fx_t *f, const fx_params_t *p, int which, float *l, float *r)
{
    switch (which) {
    case 0: if (p->ds_on) { distortion(f, p, l, 0); distortion(f, p, r, 1); } break;
    case 1: if (p->ph_on) phaser_tick(f, p, l, r); break;
    case 2:
        if (p->sp_on)
            for (int b = 0; b < 6; b++) { *l = bq_run(&f->sp[b], 0, *l); *r = bq_run(&f->sp[b], 1, *r); }
        break;
    case 3:
        if (p->eh_on) {
            float drive = 1.0f + p->eh_sens * 8.0f;
            float hl = bq_run(&f->eh_hp2, 0, tanhf(bq_run(&f->eh_hp, 0, *l) * drive));
            float hr = bq_run(&f->eh_hp2, 1, tanhf(bq_run(&f->eh_hp, 1, *r) * drive));
            *l += hl * p->eh_mix * 0.7f; *r += hr * p->eh_mix * 0.7f;
        }
        break;
    }
}
/* group A's orders: JN_ASEQ (params_data.c, in the JD-990's own order) */
/* group B's (CH 0, DL 1, RV 2) */
static const int BSEQ[JN_NBSEQ][3] = { { 0, 1, 2 }, { 0, 2, 1 }, { 1, 0, 2 }, { 1, 2, 0 }, { 2, 0, 1 }, { 2, 1, 0 } };

static void chorus_tick(fx_t *f, const fx_params_t *p, float *l, float *r)
{
    f->ch_ph += p->ch_rate / f->sr; if (f->ch_ph >= 1) f->ch_ph -= 1;
    float base = p->ch_delay * f->sr, range = (0.0005f + 0.0075f * p->ch_depth) * f->sr;
    float in[2] = { *l, *r }, out[2];
    for (int c = 0; c < 2; c++) {
        float ph = f->ch_ph + (c ? 0.5f : 0.0f);
        if (ph >= 1) ph -= 1;
        float tri = ph < 0.5f ? ph * 4 - 1 : 3 - ph * 4;               /* (a triangle, as the BBDs' clocks) */
        float sm = 0.65f * tri + 0.35f * sinf(TWO_PI * ph);
        float d = base + range * (0.5f + 0.5f * sm) + 2.0f;
        if (d > (float)f->ch_len - 4) d = (float)f->ch_len - 4;
        float y = frac_read(f->ch_buf[c], f->ch_len, f->ch_w, d);
        f->ch_lp[c] += (y - f->ch_lp[c]) * 0.55f;                     /* (the delay lines' darker tone) */
        out[c] = f->ch_lp[c];
        f->ch_buf[c][f->ch_w] = in[c] + f->ch_fbz[c] * p->ch_fb * 0.9f;
        f->ch_fbz[c] = out[c];
    }
    if (++f->ch_w >= f->ch_len) f->ch_w = 0;
    *l = in[0] + p->ch_level * (out[0] - 0.3f * out[1]);
    *r = in[1] + p->ch_level * (out[1] - 0.3f * out[0]);
}

static void delay_tick(fx_t *f, const fx_params_t *p, float *l, float *r)
{
    const float *tgt = p->dl_tap;
    for (int k = 0; k < 3; k++) {
        float t = tgt[k] * f->sr;
        if (t < 1) t = 1;
        if (t > (float)f->dl_len - 4) t = (float)f->dl_len - 4;
        if (f->dl_t[k] < 0) f->dl_t[k] = t;
        f->dl_t[k] += (t - f->dl_t[k]) * 0.0007f;                      /* (glides, as a tape's speed) */
    }
    float c = frac_read(f->dl_buf, f->dl_len, f->dl_w, f->dl_t[0]);
    float tl = frac_read(f->dl_buf, f->dl_len, f->dl_w, f->dl_t[1]);
    float tr = frac_read(f->dl_buf, f->dl_len, f->dl_w, f->dl_t[2]);
    f->dl_lp += (c - f->dl_lp) * 0.35f;
    f->dl_hp += (f->dl_lp - f->dl_hp) * 0.004f;
    float fb = (f->dl_lp - f->dl_hp) * p->dl_fb;
    fb = 2.0f * tanhf(fb * 0.5f);                                  /* (round, not cut: a cut corner crackled on every repeat) */
    f->dl_buf[f->dl_w] = 0.5f * (*l + *r) * f->fxg[5] + fb;      /* (switched on: the input fades in - no cut-in heard again later) */
    if (++f->dl_w >= f->dl_len) f->dl_w = 0;
    *l += p->dl_lvl[1] * tl + p->dl_lvl[0] * 0.7071f * c;
    *r += p->dl_lvl[2] * tr + p->dl_lvl[0] * 0.7071f * c;
}

static void reverb_tick(fx_t *f, const fx_params_t *p, float *l, float *r)
{
    reverb_t *v = &f->rv;
    const rv_type_t *T = &RVT[p->rv_type];
    float sr = f->sr;
    float in = 0.5f * (*l + *r);
    v->pre[v->pre_w] = in;
    float pre = p->rv_pre * sr + 1;
    float x = frac_read(v->pre, v->pre_len, v->pre_w, pre);
    for (int a = 0; a < 4; a++) {
        float *b = v->ap[a];
        float d = b[v->ap_w[a]], y = -0.65f * x + d;
        b[v->ap_w[a]] = x + 0.65f * y;
        if (++v->ap_w[a] >= v->ap_len[a]) v->ap_w[a] = 0;
        x = y;
    }
    float erl = 0, err = 0;
    int reverse = p->rv_type == RV_REVERSE;
    int shorttype = p->rv_type >= RV_GATE;
    float window = reverse ? 0.03f + p->rv_time * 0.9f : 0;           /* (REVERSE: its time, 5 .. 500 ms, the swell) */
    for (int k = 0; k < 8; k++) {
        float ms = reverse ? window * 1000.0f * (float)(k + 1) / 8.0f : ER_MS[k] * (0.4f + T->er_spread);
        float g = reverse ? (0.2f + 0.8f * (float)(k + 1) / 8.0f) * ((k & 1) ? -0.6f : 0.6f) : ER_G[k];
        float d = pre + ms * 0.001f * sr;
        if (d > (float)v->pre_len - 4) d = (float)v->pre_len - 4;
        float s = frac_read(v->pre, v->pre_len, v->pre_w, d) * g;
        if (k & 1) err += s; else erl += s;
    }
    if (++v->pre_w >= v->pre_len) v->pre_w = 0;
    float rt = shorttype ? (p->rv_type == RV_GATE ? 1.6f : p->rv_type == RV_REVERSE ? 0.6f : 1.5f + 9.0f * p->rv_time)
                         : p->rv_time * T->decay_mul;
    if (rt < 0.1f) rt = 0.1f;
    /* HF DAMP: the lines' lowpass at its frequency (BYPASS: open) */
    float lpc = p->rv_hf <= 0 ? 1.0f : 1.0f - expf(-TWO_PI * p->rv_hf * T->hf_mul / sr);
    v->mph += 0.37f / sr; if (v->mph >= 1) v->mph -= 1;
    float out[RV_N], sum = 0;
    for (int i = 0; i < RV_N; i++) {
        float len = RV_MS[i] * 0.001f * T->size * sr;
        float mod = T->mod * (i < 4 ? 1.0f : -1.0f) * sinf(TWO_PI * (v->mph * (1.0f + 0.13f * (float)i) + (float)i * 0.17f));
        float d = len + mod * 0.0011f * sr * (1.0f + 0.5f * (float)(i & 1));
        if (d > (float)v->cap[i] - 4) d = (float)v->cap[i] - 4;
        float y = frac_read(v->line[i], v->cap[i], v->w[i], d);
        float g = powf(10.0f, -3.0f * (len / sr) / rt);
        v->lp[i] += (y - v->lp[i]) * lpc;
        out[i] = v->lp[i] * g;
        sum += out[i];
    }
    /* the Householder matrix: each line gets everything, minus twice its own share */
    float hs = sum * (2.0f / RV_N);
    for (int i = 0; i < RV_N; i++) {
        float fbk = out[i] - hs;
        float inj = (x + (i & 1 ? err : erl) * 0.25f) * ((i & 2) ? -0.35f : 0.35f);
        v->line[i][v->w[i]] = reverse ? inj * 0.3f + fbk * 0.2f : fbk + inj;
        if (++v->w[i] >= v->cap[i]) v->w[i] = 0;
    }
    float wl = out[0] - out[2] + out[4] - out[6] + 0.5f * (out[1] - out[7]);
    float wr = out[1] - out[3] + out[5] - out[7] + 0.5f * (out[2] - out[4]);
    if (p->rv_type == RV_FLY1 || p->rv_type == RV_FLY2) {               /* the tail flies across */
        float pan = sinf(TWO_PI * v->mph * 1.7f) * (p->rv_type == RV_FLY2 ? 0.8f : 0.5f);
        float a = wl, b = wr;
        wl = a * (1 - pan) + b * pan * 0.5f; wr = b * (1 + pan) - a * pan * 0.5f;
    }
    if (p->rv_type == RV_GATE) {
        float e = fabsf(in);
        v->env = e > v->env ? e : v->env * (1.0f - 1.0f / (0.03f * sr));
        float open = v->env > 0.01f ? 1.0f : 0.0f;
        float hold = p->rv_time;                                        /* (5 .. 500 ms) */
        v->gate += (open - v->gate) * (open > v->gate ? 0.01f : 1.0f / (hold * sr * 0.2f + 1));
        wl *= v->gate; wr *= v->gate;
    }
    float er = shorttype ? (reverse ? 1.6f : 0.0f) : p->rv_er * 0.8f;   /* (ER LEVEL: rooms and halls only) */
    float tail = reverse ? 0.25f : 0.45f;
    *l += p->rv_level * (wl * tail + erl * er);
    *r += p->rv_level * (wr * tail + err * er);
}

/* an effect faded out: its memory emptied (CH, DL, RV; the others hold next to nothing) */
static void fx_empty(fx_t *f, int e)
{
    if (e == 4) { for (int c = 0; c < 2; c++) { memset(f->ch_buf[c], 0, sizeof(float) * (size_t)f->ch_len); f->ch_fbz[c] = 0; f->ch_lp[c] = 0; } }
    else if (e == 5) { memset(f->dl_buf, 0, sizeof(float) * (size_t)f->dl_len); f->dl_lp = 0; f->dl_hp = 0; }
    else if (e == 6) {
        for (int i = 0; i < RV_N; i++) { memset(f->rv.line[i], 0, sizeof(float) * (size_t)f->rv.cap[i]); f->rv.lp[i] = 0; }
        memset(f->rv.pre, 0, sizeof(float) * (size_t)f->rv.pre_len);
        for (int i = 0; i < 4; i++) memset(f->rv.ap[i], 0, sizeof(float) * (size_t)f->rv.ap_len[i]);
    }
}

void fx_process(fx_t *f, const fx_params_t *p, float *l, float *r, int n)
{
    float sr = f->sr;
    /* the filters' coefficients when their settings move */
    float eqs[7] = { p->eq_lowf, p->eq_low, p->eq_midf, p->eq_midq, p->eq_mid, p->eq_highf, p->eq_high };
    if (memcmp(eqs, f->last_eq, sizeof eqs)) {
        bq_set(&f->eq[0], BQ_LSHELF, p->eq_lowf, 0.707f, p->eq_low, sr);
        bq_set(&f->eq[1], BQ_PEAK, p->eq_midf, p->eq_midq, p->eq_mid, sr);
        bq_set(&f->eq[2], BQ_HSHELF, p->eq_highf, 0.707f, p->eq_high, sr);
        memcpy(f->last_eq, eqs, sizeof eqs);
    }
    int eq_on = fabsf(p->eq_low) > 0.05f || fabsf(p->eq_mid) > 0.05f || fabsf(p->eq_high) > 0.05f;
    if (p->ds_type != f->last_ds_type) {
        int t = p->ds_type;
        if (t == DS_CRY) bq_set(&f->ds_pre, BQ_PEAK, 1100, 1.2f, 10, sr);
        else if (t == DS_FAT) bq_set(&f->ds_pre, BQ_LSHELF, 160, 0.707f, 6, sr);
        else if (t == DS_FUZZ) bq_set(&f->ds_pre, BQ_HP, 120, 0.707f, 0, sr);
        else bq_set(&f->ds_pre, BQ_HP, 40, 0.707f, 0, sr);
        bq_set(&f->ds_post, BQ_LP, DS_TONE[t], 0.75f, 0, sr);
        bq_set(&f->ds_aa_up, BQ_LP, sr * 0.42f, 0.6f, 0, sr * 2.0f);
        f->last_ds_type = t;
    }
    float sps[7];
    for (int b = 0; b < 6; b++) sps[b] = p->sp_band[b];
    sps[6] = (float)p->sp_width;
    if (memcmp(sps, f->last_sp, sizeof sps)) {
        int w = p->sp_width < 0 ? 0 : p->sp_width > 4 ? 4 : p->sp_width;
        for (int b = 0; b < 6; b++) bq_set(&f->sp[b], BQ_PEAK, SP_F[b], SP_Q[w], p->sp_band[b], sr);
        memcpy(f->last_sp, sps, sizeof sps);
    }
    if (p->rv_type != f->last_rv_type) {
        /* a new room: the old tail would sound through the new lines' lengths */
        for (int i = 0; i < RV_N; i++) { memset(f->rv.line[i], 0, sizeof(float) * (size_t)f->rv.cap[i]); f->rv.lp[i] = 0; }
        f->last_rv_type = p->rv_type;
    }
    /* an effect switched on or off fades in 10 ms instead of jumping in or cutting its tail; once faded out its memory
     * is emptied, so switched on again it does not play what it held from before */
    fx_params_t pp = *p;
    int ons[7] = { p->ds_on, p->ph_on, p->sp_on, p->eh_on, p->ch_on, p->dl_on, p->rv_on };
    float gstep = 1.0f / (0.01f * sr);
    {
        int run[7];
        for (int e = 0; e < 7; e++) run[e] = ons[e] || f->fxg[e] > 0;
        pp.ds_on = run[0]; pp.ph_on = run[1]; pp.sp_on = run[2]; pp.eh_on = run[3];
        pp.ch_on = run[4]; pp.dl_on = run[5]; pp.rv_on = run[6];
    }
    p = &pp;
    const uint8_t *seq = JN_ASEQ[p->a_seq < 0 ? 0 : p->a_seq >= JN_NASEQ ? JN_NASEQ - 1 : p->a_seq];
    const int *bseq = BSEQ[p->b_seq < 0 ? 0 : p->b_seq >= JN_NBSEQ ? JN_NBSEQ - 1 : p->b_seq];
    /* the balance: up to the middle each side at full, then the other side gives way */
    float ga = p->balance < 0.5f ? 1.0f : 2.0f * (1.0f - p->balance), gb = p->balance > 0.5f ? 1.0f : 2.0f * p->balance;
    for (int i = 0; i < n; i++) {
        float L = l[i], R = r[i];
        if (eq_on) {
            for (int b = 0; b < 3; b++) { L = bq_run(&f->eq[b], 0, L); R = bq_run(&f->eq[b], 1, R); }
        }
        for (int e = 0; e < 7; e++) {
            if (ons[e]) { if (f->fxg[e] < 1) { f->fxg[e] += gstep; if (f->fxg[e] > 1) f->fxg[e] = 1; } }
            else if (f->fxg[e] > 0) { f->fxg[e] -= gstep; if (f->fxg[e] <= 0) { f->fxg[e] = 0; fx_empty(f, e); } }
        }
        for (int k = 0; k < 4; k++) {
            int e = seq[k];
            float pl = L, pr = R;
            effect_a(f, p, e, &L, &R);
            if (f->fxg[e] < 1) { L = pl + (L - pl) * f->fxg[e]; R = pr + (R - pr) * f->fxg[e]; }
        }
        float AL = L, AR = R;
        for (int k = 0; k < 3; k++)
        {
            int e = 4 + (bseq[k] < 2 ? bseq[k] : 2);
            float pl = L, pr = R;
            switch (bseq[k]) {
            case 0: if (p->ch_on) chorus_tick(f, p, &L, &R); break;
            case 1: if (p->dl_on) delay_tick(f, p, &L, &R); break;
            default: if (p->rv_on) reverb_tick(f, p, &L, &R); break;
            }
            if (f->fxg[e] < 1) { L = pl + (L - pl) * f->fxg[e]; R = pr + (R - pr) * f->fxg[e]; }
        }
        L = AL * ga + (L - AL) * gb;
        R = AR * ga + (R - AR) * gb;
        /* the output stage: the converters' warmth, and their headroom (a soft knee near full scale) */
        L = bq_run(&f->out_top, 0, bq_run(&f->out_body, 0, L));
        R = bq_run(&f->out_top, 1, bq_run(&f->out_body, 1, R));
        if (fabsf(L) > 0.8f) L = L > 0 ? 0.8f + 0.2f * tanhf((L - 0.8f) * 5.0f) : -0.8f - 0.2f * tanhf((-L - 0.8f) * 5.0f);
        if (fabsf(R) > 0.8f) R = R > 0 ? 0.8f + 0.2f * tanhf((R - 0.8f) * 5.0f) : -0.8f - 0.2f * tanhf((-R - 0.8f) * 5.0f);
        l[i] = L; r[i] = R;
    }
}
