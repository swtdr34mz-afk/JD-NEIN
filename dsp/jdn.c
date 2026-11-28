/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (JD-NEIN) */
/* The engine (jdn.h says what it is). Every voice plays a note with up to four tones; each tone a WG, a TVF, a TVA,
 * three envelopes and two LFOs. What moves slowly (envelopes, LFOs, the pitch, the filter's coefficients) is worked
 * out every CR samples and drawn as a line between; the oscillators, the filters and the amplitudes run per sample. */
#include "jdn.h"
#include "curves.h"
#include "fx.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

#define CR 16                                   /* the control rate: a block of 16 samples */
#define PI 3.14159265358979f
#define TWO_PI 6.28318530717959f

/* ------------------------------------------------------------------------------ envelopes --- */
/* the JD's envelopes: from a start level through three timed segments to the sustain, a fourth when the key is let
 * go; the level moves on a straight line in each segment */
enum { ES_SEG1, ES_SEG2, ES_SEG3, ES_SUS, ES_REL, ES_DONE };
typedef struct { int stage; float v, from, to, pos, step; } env_t;

static void env_seg(env_t *e, float to, float seconds, float sr)
{
    e->from = e->v; e->to = to; e->pos = 0;
    e->step = seconds <= 0.0f ? 2.0f : 1.0f / (seconds * sr);
}

/* advance n samples; t[0..3] the times, l[0..3] the levels after each segment (l[2] the sustain), l[3] the end */
static float env_run(env_t *e, const float *t, const float *l, int n, float sr)
{
    if (e->stage == ES_SUS) { e->v = l[2]; return e->v; }
    if (e->stage == ES_DONE) return e->v;
    e->pos += e->step * (float)n;
    while (e->pos >= 1.0f && e->stage != ES_SUS && e->stage != ES_DONE) {
        e->v = e->to;
        float over = (e->pos - 1.0f) / e->step;       /* the samples past the segment's end */
        e->stage++;
        if (e->stage == ES_SUS || e->stage == ES_DONE) { e->pos = 0; break; }
        env_seg(e, l[e->stage], t[e->stage], sr);
        e->pos = e->step * over;
    }
    if (e->stage != ES_SUS && e->stage != ES_DONE) e->v = e->from + (e->to - e->from) * (e->pos > 1 ? 1 : e->pos);
    return e->v;
}
static void env_start(env_t *e, float start, const float *t, const float *l, float sr)
{
    e->v = start; e->stage = ES_SEG1;
    env_seg(e, l[0], t[0], sr);
}
static void env_release(env_t *e, const float *t, const float *l, float sr)
{
    if (e->stage == ES_REL || e->stage == ES_DONE) return;
    e->stage = ES_REL;
    env_seg(e, l[3], t[3], sr);
}

/* ------------------------------------------------------------------------------------ LFOs --- */
typedef struct { float ph, sh, from, to, held, age, out; unsigned rng; } lfo_t;

static float rnd_bi(unsigned *s) { *s ^= *s << 13; *s ^= *s >> 17; *s ^= *s << 5; return (float)(*s >> 8) / 8388608.0f - 1.0f; }

/* ------------------------------------------------------------------------------ a tone --- */
typedef struct {
    int on;
    float ph, ph2, ph3;                          /* the wave's phase (FAT SAW, STRINGS: three) */
    float inc0, inc1;                            /* the phase's step: at the block's start and its end */
    float lv0, lv1;                              /* the octave copy (a fraction: two copies mixed) */
    float g0, g1, k;                             /* the filter's coefficients */
    float aL0, aL1, aR0, aR1;                    /* the amplitudes, left and right */
    float ic1, ic2;                              /* the filter's state */
    env_t pe, fe, ae;
    lfo_t lfo[2];
    float rand_ct;                               /* RANDOM PITCH: this note's */
    float drift_ofs;
    /* the noises and the one-shot attacks */
    unsigned rng;
    float pk[7], os_env, os_res1, os_res2, os_ph;
    float xmod_amt;
    float last;                                  /* the wave's last output (for the ring and the X-MOD) */
    float meter;
} tone_t;

typedef struct {
    int note, active, gate, held_by_pedal, steal_note;
    float vel, steal_vel;
    float glide, glide_to;                       /* the note played now (portamento glides), and where it goes */
    unsigned age;
    float fade, fade_step;                       /* (stolen: faded out first) */
    float drift, drift_to, drift_t;
    unsigned rng;
    tone_t t[JN_NTONE];
} voice_t;

struct jn {
    float sr;
    float p[JN_NPARAM];
    voice_t v[JN_NVOICE];
    unsigned age;
    float bend, mod, after, expr, bright;
    int sustain;
    /* SOLO: the keys held, in order */
    int stack[16], nstack;
    float last_note;
    float lfo_free[JN_NTONE][2];                 /* the LFOs' phases when they do not follow the keys */
    fx_t *fx;
    fx_params_t fxp;
    float level, *bufL, *bufR;
    int bufn;
    unsigned rng;
};

/* ---------------------------------------------------------------------------------- setup --- */
jn_t *jn_new(float sr)
{
    jn_waves_build();
    jn_t *u = (jn_t *)calloc(1, sizeof(jn_t));
    u->sr = sr > 8000 ? sr : 44100;
    u->fx = fx_new(u->sr);
    u->rng = 0x2545F491u;
    for (int i = 0; i < JN_NPARAM; i++) u->p[i] = jn_param_info(i)->def;
    u->bright = 0.5f;
    u->expr = 1.0f;
    u->last_note = -1;
    for (int i = 0; i < JN_NVOICE; i++) { u->v[i].rng = 0x9E3779B9u * (unsigned)(i + 1); u->v[i].note = -1; }
    return u;
}
void jn_free(jn_t *u) { if (!u) return; fx_free(u->fx); free(u->bufL); free(u->bufR); free(u); }
void jn_set_rate(jn_t *u, float sr)
{
    u->sr = sr > 8000 ? sr : 44100;
    fx_set_rate(u->fx, u->sr);
    jn_all_off(u);
    for (int i = 0; i < JN_NVOICE; i++) u->v[i].active = 0;
}
void jn_param(jn_t *u, int p, float v) { if (p >= 0 && p < JN_NPARAM) u->p[p] = v; }
float jn_get(const jn_t *u, int p) { return p >= 0 && p < JN_NPARAM ? u->p[p] : 0; }
static inline float TPv(const jn_t *u, int t, int p) { return u->p[TP(t, p)]; }
static inline int TPi(const jn_t *u, int t, int p) { return (int)lroundf(u->p[TP(t, p)]); }

/* the envelopes' settings for tone t of a voice playing note n */
static void env_times(const jn_t *u, int t, int which, float note, float *T, float *L)
{
    if (which == 0) {          /* pitch: L0 -> L1 (T1) -> 0 (T2), held at 0; T3 -> L3 */
        T[0] = jc_time(TPv(u, t, TP_PE_T1)); L[0] = jc_bip(TPv(u, t, TP_PE_L1));
        T[1] = jc_time(TPv(u, t, TP_PE_T2)); L[1] = 0;
        T[2] = 0; L[2] = 0;
        T[3] = jc_time(TPv(u, t, TP_PE_T3)); L[3] = jc_bip(TPv(u, t, TP_PE_L3));
        return;
    }
    float kf = which == 1 ? jc_bip(TPv(u, t, TP_FE_TKF)) : jc_bip(TPv(u, t, TP_AE_TKF));
    float scale = powf(2.0f, -kf * (note - 60.0f) / 12.0f);
    if (which == 1) {
        T[0] = jc_time(TPv(u, t, TP_FE_T1)); L[0] = TPv(u, t, TP_FE_L1);
        T[1] = jc_time(TPv(u, t, TP_FE_T2)); L[1] = TPv(u, t, TP_FE_L2);
        T[2] = jc_time(TPv(u, t, TP_FE_T3)); L[2] = TPv(u, t, TP_FE_SUS);
        T[3] = jc_time(TPv(u, t, TP_FE_T4)); L[3] = TPv(u, t, TP_FE_L4);
    } else {
        T[0] = jc_time(TPv(u, t, TP_AE_T1)); L[0] = TPv(u, t, TP_AE_L1);
        T[1] = jc_time(TPv(u, t, TP_AE_T2)); L[1] = TPv(u, t, TP_AE_L2);
        T[2] = jc_time(TPv(u, t, TP_AE_T3)); L[2] = TPv(u, t, TP_AE_SUS);
        T[3] = jc_time(TPv(u, t, TP_AE_T4)) + 0.002f; L[3] = 0;
    }
    for (int i = 0; i < 4; i++) T[i] *= scale;
}

static int tone_plays(const jn_t *u, int t, int note)
{
    if (TPi(u, t, TP_ON) == 0) return 0;
    int lo = jc_note(TPv(u, t, TP_KEY_LO)), hi = jc_note(TPv(u, t, TP_KEY_HI));
    if (lo > hi) { int s = lo; lo = hi; hi = s; }
    return note >= lo && note <= hi;
}

static void tone_start(jn_t *u, voice_t *v, int t, int retrigger)
{
    tone_t *s = &v->t[t];
    float note = (float)v->note;
    float T[4], L[4];
    if (!retrigger && s->on) {
        /* (legato: the envelopes go on; only what follows the key changes) */
        return;
    }
    int was = s->on;
    s->on = tone_plays(u, t, v->note);
    if (!s->on) return;
    env_times(u, t, 0, note, T, L); env_start(&s->pe, jc_bip(TPv(u, t, TP_PE_L0)), T, L, u->sr);
    env_times(u, t, 1, note, T, L); env_start(&s->fe, 0, T, L, u->sr);
    env_times(u, t, 2, note, T, L); env_start(&s->ae, was ? s->ae.v : 0, T, L, u->sr);
    if (!was) {
        s->ph = 0; s->ph2 = 0.33f; s->ph3 = 0.71f;
        s->ic1 = s->ic2 = 0;
        s->aL0 = s->aR0 = s->aL1 = s->aR1 = 0;
        s->inc0 = -1; s->g1 = 0; s->lv1 = -1;
        s->rng = v->rng ^ (0x85EBCA6Bu * (unsigned)(t + 1));
        memset(s->pk, 0, sizeof s->pk);
    }
    float r = rnd_bi(&v->rng);
    s->rand_ct = r * jc_random(TPv(u, t, TP_RANDOM));
    s->drift_ofs = rnd_bi(&v->rng);
    s->os_env = 1.0f; s->os_res1 = s->os_res2 = 0; s->os_ph = 0;
    for (int k = 0; k < 2; k++) {
        lfo_t *o = &s->lfo[k];
        int key = TPi(u, t, k ? TP_L2_KEY : TP_L1_KEY);
        o->ph = key ? 0 : u->lfo_free[t][k];
        o->age = 0;
        o->rng = v->rng ^ (unsigned)(k * 7919 + t * 104729);
        o->sh = rnd_bi(&o->rng); o->from = o->sh; o->to = rnd_bi(&o->rng);
    }
}

/* --------------------------------------------------------------------------------- notes --- */
static voice_t *find_voice(jn_t *u)
{
    voice_t *best = 0;
    for (int i = 0; i < JN_NVOICE; i++) if (!u->v[i].active) return &u->v[i];
    /* none free: the quietest released one, else the oldest */
    float q = 1e9f;
    for (int i = 0; i < JN_NVOICE; i++) {
        voice_t *v = &u->v[i];
        if (v->gate || v->held_by_pedal || v->fade_step > 0) continue;
        float lv = 0;
        for (int t = 0; t < JN_NTONE; t++) if (v->t[t].on) lv += v->t[t].ae.v;
        if (lv < q) { q = lv; best = v; }
    }
    if (best) return best;
    unsigned oldest = 0xffffffffu;
    for (int i = 0; i < JN_NVOICE; i++)
        if (u->v[i].fade_step <= 0 && u->v[i].age < oldest) { oldest = u->v[i].age; best = &u->v[i]; }
    return best ? best : &u->v[0];
}

static void voice_begin(jn_t *u, voice_t *v, int note, float vel, int retrigger)
{
    float from = u->last_note;
    int porta = u->p[P_PORTA] > 0.5f, solo = u->p[P_KEYMODE] > 0.5f;
    v->note = note; v->vel = vel;
    v->glide_to = (float)note;
    if (!porta || from < 0) v->glide = (float)note;
    else if (!(solo && v->active)) v->glide = from;          /* (SOLO, a voice sounding: it glides on from where it is) */
    if (!v->active) {
        for (int t = 0; t < JN_NTONE; t++) v->t[t].on = 0;
        v->drift = rnd_bi(&v->rng); v->drift_to = rnd_bi(&v->rng); v->drift_t = 0;
    }
    v->active = 1; v->gate = 1; v->held_by_pedal = 0;
    v->age = ++u->age;
    v->fade = 1.0f; v->fade_step = 0;
    for (int t = 0; t < JN_NTONE; t++) tone_start(u, v, t, retrigger);
    int any = 0;
    for (int t = 0; t < JN_NTONE; t++) any |= v->t[t].on;
    if (!any) v->active = 0;
    u->last_note = (float)note;
}

static void voice_release(jn_t *u, voice_t *v)
{
    v->gate = 0;
    if (u->sustain) { v->held_by_pedal = 1; return; }
    float T[4], L[4];
    for (int t = 0; t < JN_NTONE; t++) {
        tone_t *s = &v->t[t];
        if (!s->on) continue;
        env_times(u, t, 0, (float)v->note, T, L); env_release(&s->pe, T, L, u->sr);
        env_times(u, t, 1, (float)v->note, T, L); env_release(&s->fe, T, L, u->sr);
        env_times(u, t, 2, (float)v->note, T, L); env_release(&s->ae, T, L, u->sr);
    }
}

static int note_shift(const jn_t *u) { return ((int)lroundf(u->p[P_OCTAVE]) - 2) * 12; }

void jn_note_on(jn_t *u, int note, float vel)
{
    if (vel <= 0.0f) { jn_note_off(u, note); return; }
    note += note_shift(u);
    if (note < 0 || note > 127) return;
    if (u->p[P_KEYMODE] > 0.5f) {
        /* SOLO: one voice, the last key; legato: the envelopes go on while a key is held */
        int legato = u->p[P_LEGATO] > 0.5f && u->nstack > 0;
        if (u->nstack < 16) u->stack[u->nstack++] = note;
        voice_t *v = &u->v[0];
        for (int i = 1; i < JN_NVOICE; i++) if (u->v[i].active) { u->v[i].fade_step = 1.0f / (0.004f * u->sr); u->v[i].steal_note = -1; }
        voice_begin(u, v, note, vel, !(legato && v->active && v->gate));
        return;
    }
    /* the same key again: its voice */
    for (int i = 0; i < JN_NVOICE; i++)
        if (u->v[i].active && u->v[i].note == note && u->v[i].fade_step <= 0) {
            voice_begin(u, &u->v[i], note, vel, 1);
            return;
        }
    voice_t *v = find_voice(u);
    if (v->active) {
        /* stolen: faded out in 3 ms, then the new note */
        v->fade_step = 1.0f / (0.003f * u->sr);
        v->steal_note = note; v->steal_vel = vel;
        return;
    }
    voice_begin(u, v, note, vel, 1);
}

void jn_note_off(jn_t *u, int note)
{
    note += note_shift(u);
    if (u->p[P_KEYMODE] > 0.5f) {
        int k = -1;
        for (int i = 0; i < u->nstack; i++) if (u->stack[i] == note) k = i;
        if (k >= 0) { for (int i = k; i < u->nstack - 1; i++) u->stack[i] = u->stack[i + 1]; u->nstack--; }
        voice_t *v = &u->v[0];
        if (!v->active || v->note != note) return;
        if (u->nstack > 0) {
            /* back to the key still held (legato, or retriggered) */
            int legato = u->p[P_LEGATO] > 0.5f;
            voice_begin(u, v, u->stack[u->nstack - 1], v->vel, !legato);
        } else voice_release(u, v);
        return;
    }
    for (int i = 0; i < JN_NVOICE; i++) {
        voice_t *v = &u->v[i];
        if (v->active && v->gate && v->note == note) voice_release(u, v);
        if (v->fade_step > 0 && v->steal_note == note) v->steal_note = -1;
    }
}

void jn_sustain(jn_t *u, int on)
{
    u->sustain = on;
    if (on) return;
    for (int i = 0; i < JN_NVOICE; i++)
        if (u->v[i].active && u->v[i].held_by_pedal) { u->v[i].held_by_pedal = 0; voice_release(u, &u->v[i]); }
}
void jn_bend(jn_t *u, float v) { u->bend = v; }
void jn_modwheel(jn_t *u, float v) { u->mod = v; }
void jn_pressure(jn_t *u, float v) { u->after = v; }
void jn_expression(jn_t *u, float v) { u->expr = v; }
void jn_brightness(jn_t *u, float v) { u->bright = v; }
void jn_all_off(jn_t *u)
{
    for (int i = 0; i < JN_NVOICE; i++) { u->v[i].active = 0; u->v[i].gate = 0; u->v[i].fade_step = 0; }
    u->nstack = 0;
    u->sustain = 0;
    fx_clear(u->fx);
}

/* ------------------------------------------------------------------------- the control rate --- */
static float lfo_step(jn_t *u, tone_t *s, int t, int k, int n)
{
    lfo_t *o = &s->lfo[k];
    int base = k ? TP_L2_WAVE : TP_L1_WAVE;
    int wave = TPi(u, t, base);
    float rate = jc_lfo(TPv(u, t, base + 1)), delay = jc_lfo_delay(TPv(u, t, base + 2)), fade = jc_lfo_fade(TPv(u, t, base + 3));
    int ofs = TPi(u, t, base + 4);
    float dt = (float)n / u->sr;
    o->age += dt;
    float old = o->ph;
    o->ph += rate * dt;
    int wrapped = 0;
    while (o->ph >= 1.0f) { o->ph -= 1.0f; wrapped = 1; }
    (void)old;
    if (wrapped) { o->from = o->to; o->to = rnd_bi(&o->rng); o->sh = rnd_bi(&o->rng); }
    float p = o->ph, w;
    switch (wave) {
    case LW_TRI: w = p < 0.5f ? p * 4 - 1 : 3 - p * 4; break;
    case LW_SAW: w = p * 2 - 1; break;
    case LW_SQU: w = p < 0.5f ? 1.0f : -1.0f; break;
    case LW_SH: w = o->sh; break;
    default: { float x = p * p * (3 - 2 * p); w = o->from + (o->to - o->from) * x; break; }
    }
    if (ofs == LO_PLUS) w = w * 0.5f + 0.5f;
    else if (ofs == LO_MINUS) w = w * 0.5f - 0.5f;
    /* DELAY, then FADE (in: rises over its time, out: falls) */
    float amt;
    if (o->age < delay) amt = fade < 0 ? 1.0f : 0.0f;
    else {
        float a = o->age - delay;
        if (fade > 0.01f) amt = a >= fade ? 1.0f : a / fade;
        else if (fade < -0.01f) amt = a >= -fade ? 0.0f : 1.0f - a / -fade;
        else amt = 1.0f;
    }
    o->out = w * amt;
    return o->out;
}

static float ctl_src(const jn_t *u, const voice_t *v, int src)
{
    switch (src) {
    case CS_MOD: return u->mod;
    case CS_AFTER: return u->after;
    case CS_EXP: return u->expr;
    case CS_VELO: return v->vel;
    default: return 0;
    }
}

static float vel_scale(float sens, float vel)
{
    if (sens >= 0) return (1.0f - sens) + sens * vel * vel * 1.15f;
    float s = -sens, iv = 1.0f - vel;
    return (1.0f - s) + s * iv * iv * 1.15f;
}

/* one tone's values for the next block */
static void tone_control(jn_t *u, voice_t *v, int t, int n)
{
    tone_t *s = &v->t[t];
    float sr = u->sr, note = v->glide;
    float T[4], L[4];
    /* the controls */
    float c_pitch = 0, c_cut = 0, c_res = 0, c_lvl = 1, c_pl1 = 0, c_pl2 = 0, c_fl = 0, c_al = 0;
    for (int c = 0; c < 2; c++) {
        int src = TPi(u, t, c ? TP_C2_SRC : TP_C1_SRC);
        if (src == CS_OFF) continue;
        float x = ctl_src(u, v, src), a = TPv(u, t, c ? TP_C2_AMT : TP_C1_AMT);
        switch (TPi(u, t, c ? TP_C2_DST : TP_C1_DST)) {
        case CD_PITCH: c_pitch += x * jc_bip2(a) * 12.0f; break;
        case CD_CUTOFF: c_cut += x * jc_bip(a) * 4.0f; break;
        case CD_RES: c_res += x * jc_bip(a); break;
        case CD_LEVEL: c_lvl *= 1.0f + x * jc_bip(a); break;
        case CD_PLFO1: c_pl1 += x * jc_bip2(a) * 12.0f; break;
        case CD_PLFO2: c_pl2 += x * jc_bip2(a) * 12.0f; break;
        case CD_FLFO: c_fl += x * jc_bip(a) * 4.0f; break;
        case CD_ALFO: c_al += x * jc_bip(a); break;
        }
    }
    if (c_lvl < 0) c_lvl = 0;
    float l1 = lfo_step(u, s, t, 0, n), l2 = lfo_step(u, s, t, 1, n);
    /* the envelopes */
    env_times(u, t, 0, note, T, L); float pe = env_run(&s->pe, T, L, n, sr);
    env_times(u, t, 1, note, T, L); float fe = env_run(&s->fe, T, L, n, sr);
    env_times(u, t, 2, note, T, L); float ae = env_run(&s->ae, T, L, n, sr);
    if (s->ae.stage == ES_DONE) { s->on = 0; return; }
    /* the pitch */
    float analog = u->p[P_ANALOG];
    float drift = v->drift + (v->drift_to - v->drift) * v->drift_t;
    float kf = JN_KF[TPi(u, t, TP_PKF)] / 100.0f;
    float st = 60.0f + (note - 60.0f) * kf + jc_coarse(TPv(u, t, TP_COARSE)) + jc_fine(TPv(u, t, TP_FINE)) / 100.0f
             + s->rand_ct / 100.0f + jc_tune(u->p[P_TUNE]) / 100.0f;
    if (TPi(u, t, TP_BENDER)) {
        static const float DN[11] = { 0, 1, 2, 3, 4, 5, 7, 12, 24, 36, 48 }, UP[8] = { 0, 1, 2, 3, 4, 5, 7, 12 };
        int dn = (int)lroundf(u->p[P_BEND_DN]), up = (int)lroundf(u->p[P_BEND_UP]);
        st += u->bend >= 0 ? u->bend * UP[up < 0 ? 0 : up > 7 ? 7 : up] : u->bend * DN[dn < 0 ? 0 : dn > 10 ? 10 : dn];
        st += u->after * jc_at_bend(u->p[P_AT_BEND]);
    }
    float pv = jc_bip(TPv(u, t, TP_PE_VELO));
    float pdepth = jc_pe_depth(TPv(u, t, TP_PE_DEPTH)) * vel_scale(pv, v->vel);
    st += pe * pdepth + l1 * (jc_plfo(TPv(u, t, TP_P_LFO1)) + c_pl1) + l2 * (jc_plfo(TPv(u, t, TP_P_LFO2)) + c_pl2) + c_pitch;
    st += analog * (0.14f * drift + 0.05f * s->drift_ofs);
    float hz = 440.0f * powf(2.0f, (st - 69.0f) / 12.0f);
    if (hz > sr * 0.45f) hz = sr * 0.45f;
    if (hz < 1.0f) hz = 1.0f;
    s->inc0 = s->inc0 < 0 ? hz / sr : s->inc1;
    s->inc1 = hz / sr;
    float lf = log2f(hz / 40.0f) + 1.0f;
    if (sr < 44100.0f) lf += log2f(44100.0f / sr);
    lf = lf < 0 ? 0 : lf > (float)(WT_LEVELS - 1) ? (float)(WT_LEVELS - 1) : lf;
    s->lv0 = s->lv1 < 0 ? lf : s->lv1; s->lv1 = lf;
    /* the TVF */
    float fkf = JN_KF[TPi(u, t, TP_F_KF)] / 100.0f;
    float fv = jc_bip(TPv(u, t, TP_F_VELO));
    float oct = (note - 60.0f) / 12.0f * fkf + fe * jc_fe_depth(TPv(u, t, TP_F_ENV)) * vel_scale(fv, v->vel)
              + (TPi(u, t, TP_F_LFOSEL) ? l2 : l1) * (jc_flfo(TPv(u, t, TP_F_LFO)) + c_fl) + c_cut
              + (u->bright - 0.5f) * 4.0f + analog * 0.12f * drift;
    float fc = jc_cutoff(TPv(u, t, TP_CUTOFF)) * powf(2.0f, oct);
    if (fc > sr * 0.46f) fc = sr * 0.46f;
    if (fc < 16.0f) fc = 16.0f;
    float res = TPv(u, t, TP_RES) + c_res;
    res = res < 0 ? 0 : res > 1 ? 1 : res;
    s->g0 = s->g1 > 0 ? s->g1 : tanf(PI * fc / sr);
    s->g1 = tanf(PI * fc / sr);
    s->k = 1.414f * (1.0f - 0.972f * powf(res, 0.85f));
    /* the TVA */
    float lvl = TPv(u, t, TP_LEVEL);
    float amp = lvl * lvl * ae * ae * vel_scale(jc_bip(TPv(u, t, TP_VELO)), v->vel) * c_lvl;
    {
        int dir = TPi(u, t, TP_BIAS_DIR);
        float pt = (float)jc_note(TPv(u, t, TP_BIAS_PT)), bl = jc_bip(TPv(u, t, TP_BIAS_LVL));
        float d = ((float)v->note - pt) / 12.0f;
        float o = dir == BD_UPPER ? (d > 0 ? d : 0) : dir == BD_LOWER ? (d < 0 ? -d : 0) : fabsf(d);
        if (o > 0 && bl != 0) {
            float db = bl * 6.0f * o;
            if (db < -60) db = -60;
            if (db > 12) db = 12;
            amp *= powf(10.0f, db / 20.0f);
        }
    }
    float al = (TPi(u, t, TP_A_LFOSEL) ? l2 : l1) * (jc_bip(TPv(u, t, TP_A_LFO)) + c_al);
    amp *= 1.0f + al * 0.9f < 0 ? 0 : 1.0f + al * 0.9f;
    float pan = jc_bip(TPv(u, t, TP_PAN)) + jc_bip(TPv(u, t, TP_PAN_KF)) * ((float)v->note - 60.0f) / 48.0f + jc_bip(u->p[P_PAN]);
    pan = pan < -1 ? -1 : pan > 1 ? 1 : pan;
    float aL = amp * cosf((pan + 1.0f) * PI * 0.25f) * 1.4142f, aR = amp * sinf((pan + 1.0f) * PI * 0.25f) * 1.4142f;
    s->aL0 = s->aL1; s->aR0 = s->aR1;
    s->aL1 = aL; s->aR1 = aR;
    s->meter = amp;
    /* the X-MOD's index follows the modulating tone's TVA */
    s->xmod_amt = lvl * ae;
}

/* --------------------------------------------------------------------------- the samples --- */
static inline float table_read(const float *tb, float ph)
{
    float x = ph * (float)WT_LEN;
    int i = (int)x;
    float f = x - (float)i;
    i &= WT_LEN - 1;
    return tb[i] + (tb[(i + 1) & (WT_LEN - 1)] - tb[i]) * f;
}

/* one sample of tone s's wave at phase step inc (phase offset pm for the X-MOD) */
static float wave_sample(tone_t *s, int wave, float inc, float lv, float pm, int *wrapped)
{
    float y;
    s->ph += inc;
    *wrapped = 0;
    if (s->ph >= 1.0f) { s->ph -= 1.0f; *wrapped = 1; }
    if (wave < JN_NTABLE) {
        int k = (int)lv;
        float f = lv - (float)k;
        float ph = s->ph + pm;
        ph -= floorf(ph);
        const float *a = jn_wave(wave, k);
        y = table_read(a, ph);
        if (f > 0.001f && k + 1 < WT_LEVELS) y += (table_read(jn_wave(wave, k + 1), ph) - y) * f;
        if (wave == WV_FATSAW || wave == WV_STRINGS) {
            /* three detuned copies (the JD's fat and ensemble waves) */
            float d = wave == WV_FATSAW ? 0.0085f : 0.0045f;
            s->ph2 += inc * (1.0f + d); if (s->ph2 >= 1) s->ph2 -= 1;
            s->ph3 += inc * (1.0f - d * 0.93f); if (s->ph3 >= 1) s->ph3 -= 1;
            float p2 = s->ph2 + pm, p3 = s->ph3 + pm;
            p2 -= floorf(p2); p3 -= floorf(p3);
            y = 0.5f * y + 0.38f * table_read(a, p2) + 0.38f * table_read(a, p3);
        }
        return y;
    }
    float w = rnd_bi(&s->rng);
    switch (wave) {
    case WV_NOISE: return w * 0.7f;
    case WV_PINK: {
        float *b = s->pk;
        b[0] = 0.99886f * b[0] + w * 0.0555179f; b[1] = 0.99332f * b[1] + w * 0.0750759f;
        b[2] = 0.96900f * b[2] + w * 0.1538520f; b[3] = 0.86650f * b[3] + w * 0.3104856f;
        b[4] = 0.55000f * b[4] + w * 0.5329522f; b[5] = -0.7616f * b[5] - w * 0.0168980f;
        float p = b[0] + b[1] + b[2] + b[3] + b[4] + b[5] + b[6] + w * 0.5362f;
        b[6] = w * 0.115926f;
        return p * 0.18f;
    }
    case WV_BREATH: {
        /* noise through a resonator at the note, and a little of the note itself */
        float g = tanf(PI * (inc < 0.45f ? inc : 0.45f)), k = 0.25f;
        float v1 = (s->os_res1 + g * (w - s->os_res2 - k * s->os_res1)) / (1 + g * (g + k));
        float v2 = s->os_res2 + g * v1;
        s->os_res1 = 2 * v1 - s->os_res1; s->os_res2 = 2 * v2 - s->os_res2;
        return v1 * 0.6f + 0.25f * sinf(TWO_PI * s->ph);
    }
    case WV_PICK: {
        s->os_env *= 0.9975f;
        float hp = w - s->os_res1; s->os_res1 = w;
        return (hp * 0.6f + (s->ph < 0.5f ? 0.4f : -0.4f)) * s->os_env * s->os_env;
    }
    case WV_HAMMER: {
        s->os_env *= 0.9992f;
        s->os_res1 += (w - s->os_res1) * 0.08f;
        return (sinf(TWO_PI * s->ph) * 0.8f + s->os_res1 * 2.0f) * s->os_env * s->os_env;
    }
    default: {                                   /* CHIFF: breath at twice the note, a short puff */
        s->os_env *= 0.9988f;
        float g = tanf(PI * (inc * 2 < 0.45f ? inc * 2 : 0.45f)), k = 0.5f;
        float v1 = (s->os_res1 + g * (w - s->os_res2 - k * s->os_res1)) / (1 + g * (g + k));
        float v2 = s->os_res2 + g * v1;
        s->os_res1 = 2 * v1 - s->os_res1; s->os_res2 = 2 * v2 - s->os_res2;
        return v1 * 1.2f * s->os_env;
    }
    }
}

/* the TVF: a state-variable filter (12 dB), a little saturation at its input */
static inline float tvf(tone_t *s, int mode, float g, float x)
{
    float k = s->k;
    x = x * 0.9f;
    float a1 = 1.0f / (1.0f + g * (g + k)), a2 = g * a1, a3 = g * a2;
    float v3 = x - s->ic2;
    float v1 = a1 * s->ic1 + a2 * v3;
    float v2 = s->ic2 + a2 * s->ic1 + a3 * v3;
    s->ic1 = 2.0f * v1 - s->ic1;
    s->ic2 = 2.0f * v2 - s->ic2;
    s->ic1 = s->ic1 > 4.0f ? 4.0f : s->ic1 < -4.0f ? -4.0f : s->ic1;
    if (mode == FM_LPF) return v2;
    if (mode == FM_BPF) return v1 * (k < 0.5f ? 1.0f : k * 2.0f);
    return x - k * v1 - v2;
}

static void voice_render(jn_t *u, voice_t *v, float *L, float *R, int n)
{
    int st_ab = (int)lroundf(u->p[P_STRUCT_AB]), st_cd = (int)lroundf(u->p[P_STRUCT_CD]);
    int wave[JN_NTONE], mode[JN_NTONE];
    for (int t = 0; t < JN_NTONE; t++) { wave[t] = TPi(u, t, TP_WAVE); mode[t] = TPi(u, t, TP_F_MODE); }
    float inv = 1.0f / (float)n;
    for (int i = 0; i < n; i++) {
        float x = (float)i * inv;
        float fade = v->fade;
        if (v->fade_step > 0) { v->fade -= v->fade_step; if (v->fade < 0) v->fade = 0; }
        for (int pr = 0; pr < 2; pr++) {
            int ta = pr * 2, tb = ta + 1, st = pr ? st_cd : st_ab;
            tone_t *A = &v->t[ta], *B = &v->t[tb];
            float ya = 0, yb = 0;
            int wa = 0, wb;
            if (A->on) ya = wave_sample(A, wave[ta], A->inc0 + (A->inc1 - A->inc0) * x, A->lv0 + (A->lv1 - A->lv0) * x, 0, &wa);
            if (B->on) {
                float pm = 0;
                if (A->on && st == ST_XMOD) pm = ya * A->xmod_amt * 0.6f;
                if (A->on && wa && (st == ST_SYNC || st == ST_SYNCRING)) {
                    float ainc = A->inc0 + (A->inc1 - A->inc0) * x, binc = B->inc0 + (B->inc1 - B->inc0) * x;
                    B->ph = ainc > 0 ? A->ph * binc / ainc : 0;
                }
                yb = wave_sample(B, wave[tb], B->inc0 + (B->inc1 - B->inc0) * x, B->lv0 + (B->lv1 - B->lv0) * x, pm, &wb);
                if (A->on && (st == ST_RING || st == ST_SYNCRING)) yb *= ya * 1.4f;
            }
            float ys[2] = { ya, yb };
            tone_t *ts[2] = { A, B };
            for (int q = 0; q < 2; q++) {
                tone_t *s = ts[q];
                if (!s->on) continue;
                float g = s->g0 + (s->g1 - s->g0) * x;
                float y = tvf(s, mode[ta + q], g, ys[q]);
                float al = s->aL0 + (s->aL1 - s->aL0) * x, ar = s->aR0 + (s->aR1 - s->aR0) * x;
                L[i] += y * al * fade;
                R[i] += y * ar * fade;
            }
        }
    }
}

void jn_render(jn_t *u, float *l, float *r, int n)
{
    memset(l, 0, sizeof(float) * (size_t)n);
    memset(r, 0, sizeof(float) * (size_t)n);
    int pos = 0;
    while (pos < n) {
        int m = n - pos < CR ? n - pos : CR;
        float dt = (float)m / u->sr;
        for (int t = 0; t < JN_NTONE; t++)
            for (int k = 0; k < 2; k++) {
                float rate = jc_lfo(TPv(u, t, k ? TP_L2_RATE : TP_L1_RATE));
                u->lfo_free[t][k] += rate * dt;
                u->lfo_free[t][k] -= floorf(u->lfo_free[t][k]);
            }
        /* portamento */
        float porta = jc_porta(u->p[P_PORTA_TIME]);
        float gstep = 12.0f * dt / (porta > 0.001f ? porta : 0.001f);
        for (int i = 0; i < JN_NVOICE; i++) {
            voice_t *v = &u->v[i];
            if (!v->active) continue;
            if (v->glide < v->glide_to) { v->glide += gstep; if (v->glide > v->glide_to) v->glide = v->glide_to; }
            else if (v->glide > v->glide_to) { v->glide -= gstep; if (v->glide < v->glide_to) v->glide = v->glide_to; }
            /* ANALOG FEEL: a slow wander, for each voice its own */
            v->drift_t += dt * 0.7f;
            if (v->drift_t >= 1.0f) { v->drift_t -= 1.0f; v->drift = v->drift_to; v->drift_to = rnd_bi(&v->rng); }
            int any = 0;
            for (int t = 0; t < JN_NTONE; t++)
                if (v->t[t].on) { tone_control(u, v, t, m); any |= v->t[t].on; }
            if (!any) { v->active = 0; continue; }
            voice_render(u, v, l + pos, r + pos, m);
            if (v->fade_step > 0 && v->fade <= 0) {
                /* the stolen voice: silent now, its new note begins */
                int note = v->steal_note;
                v->active = 0; v->fade_step = 0; v->fade = 1;
                for (int t = 0; t < JN_NTONE; t++) v->t[t].on = 0;
                if (note >= 0) voice_begin(u, v, note, v->steal_vel, 1);
            }
        }
        pos += m;
    }
    /* the common level, then the effects */
    float lv = u->p[P_LEVEL];
    float g = 0.32f * lv * lv * 1.5625f;
    for (int i = 0; i < n; i++) { l[i] *= g; r[i] *= g; }
    fx_params_t *p = &u->fxp;
    const float *P = u->p;
    static const float LOWF[2] = { 200, 400 }, HIGHF[2] = { 4000, 8000 }, MQ[5] = { 0.5f, 1, 2, 4, 8 };
    p->eq_lowf = LOWF[(int)lroundf(P[P_EQ_LOWF]) & 1]; p->eq_low = jc_db15(P[P_EQ_LOW]);
    p->eq_midf = jc_eq_mid(P[P_EQ_MIDF]); { int q = (int)lroundf(P[P_EQ_MIDQ]); p->eq_midq = MQ[q < 0 ? 0 : q > 4 ? 4 : q]; }
    p->eq_mid = jc_db15(P[P_EQ_MID]);
    p->eq_highf = HIGHF[(int)lroundf(P[P_EQ_HIGHF]) & 1]; p->eq_high = jc_db15(P[P_EQ_HIGH]);
    p->seq = (int)lroundf(P[P_A_SEQ]);
    p->ds_on = P[P_DS_ON] > 0.5f; { int t = (int)lroundf(P[P_DS_TYPE]); p->ds_type = t < 0 ? 0 : t > 6 ? 6 : t; }
    p->ds_drive = P[P_DS_DRIVE]; p->ds_level = P[P_DS_LEVEL];
    p->ph_on = P[P_PH_ON] > 0.5f; p->ph_manual = jc_ph_manual(P[P_PH_MANUAL]); p->ph_rate = jc_ph_rate(P[P_PH_RATE]);
    p->ph_depth = P[P_PH_DEPTH]; p->ph_res = P[P_PH_RES]; p->ph_mix = P[P_PH_MIX];
    p->sp_on = P[P_SP_ON] > 0.5f;
    for (int b = 0; b < 8; b++) p->sp_band[b] = jc_db15(P[P_SP_B1 + b]);
    p->sp_width = P[P_SP_WIDTH];
    p->eh_on = P[P_EH_ON] > 0.5f; p->eh_sens = P[P_EH_SENS]; p->eh_mix = P[P_EH_MIX];
    p->ch_on = P[P_CH_ON] > 0.5f; p->ch_rate = jc_ch_rate(P[P_CH_RATE]); p->ch_depth = P[P_CH_DEPTH];
    p->ch_delay = jc_ch_delay(P[P_CH_DELAY]); p->ch_fb = jc_bip(P[P_CH_FB]); p->ch_level = P[P_CH_LEVEL];
    p->dl_on = P[P_DL_ON] > 0.5f; p->dl_mid = jc_dl_time(P[P_DL_MID]); p->dl_left = jc_dl_time(P[P_DL_LEFT]);
    p->dl_right = jc_dl_time(P[P_DL_RIGHT]); p->dl_fb = jc_bip(P[P_DL_FB]) * 0.98f; p->dl_level = P[P_DL_LEVEL];
    p->rv_on = P[P_RV_ON] > 0.5f; { int t = (int)lroundf(P[P_RV_TYPE]); p->rv_type = t < 0 ? 0 : t >= NRV ? NRV - 1 : t; }
    p->rv_pre = jc_rv_pre(P[P_RV_PRE]); p->rv_er = P[P_RV_ER]; p->rv_time = jc_rv_time(P[P_RV_TIME]);
    p->rv_hf = P[P_RV_HF]; p->rv_level = P[P_RV_LEVEL];
    fx_process(u->fx, p, l, r, n);
    float vol = u->p[P_VOLUME];
    float out = vol * vol * 1.8f, pk = 0;
    for (int i = 0; i < n; i++) {
        l[i] *= out; r[i] *= out;
        float a = fabsf(l[i]) > fabsf(r[i]) ? fabsf(l[i]) : fabsf(r[i]);
        if (a > pk) pk = a;
    }
    u->level = pk > u->level ? pk : u->level * 0.9f;
}

/* ------------------------------------------------------------------------------ for the panel --- */
int jn_active(const jn_t *u)
{
    int n = 0;
    for (int i = 0; i < JN_NVOICE; i++) n += u->v[i].active;
    return n;
}
float jn_tone_level(const jn_t *u, int t)
{
    float m = 0;
    for (int i = 0; i < JN_NVOICE; i++)
        if (u->v[i].active && u->v[i].t[t].on && u->v[i].t[t].meter > m) m = u->v[i].t[t].meter;
    return m;
}
float jn_level(const jn_t *u) { return u->level; }
