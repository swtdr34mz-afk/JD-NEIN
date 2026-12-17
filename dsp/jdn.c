/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (JD-NEIN) */
/* The engine (jdn.h says what it is). Every voice plays a note with up to four tones; each tone a WG, a TVF, a TVA,
 * three envelopes and two LFOs; the pairs A&B and C&D joined by their structure. The voices run at twice the sample
 * rate (vsr); what moves slowly (envelopes, LFOs, the pitch, the filter's coefficients) is worked out every CR of
 * their samples and drawn as a line between; the oscillators, the filters and the amplitudes run per sample. A
 * half-band filter brings the voices down to the sample rate; then the patch's level, the effects (fx.c) and the
 * output stage. */
#include "swtd_vcm.h"
#include "jdn.h"
#include "curves.h"
#include "fx.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

#define CR 32                                   /* the control rate: a block of 32 voice samples (16 at the output) */
#define PI 3.14159265358979f
#define TWO_PI 6.28318530717959f
#define KS_MAX 4096                             /* a plucked string's delay line (the lowest note it can hold: vsr / 4096) */
#define NENS 7                                  /* an ensemble's voices, at most */
#define NMP 8                                   /* a modal wave's partials, at most */
#define HB_TAPS 63                              /* the half-band filter */

static float rnd_bi(unsigned *s) { *s ^= *s << 13; *s ^= *s >> 17; *s ^= *s << 5; return (float)(*s >> 8) / 8388608.0f - 1.0f; }
static float clampf(float x, float a, float b) { return x < a ? a : x > b ? b : x; }

/* ------------------------------------------------------------------------------ envelopes --- */
/* the JD's envelopes: from a start level through three timed segments to the sustain level, a fourth when the key is
 * let go; each segment a straight line in its own level (the TVA's curve turns that into decibels) */
enum { ES_SEG1, ES_SEG2, ES_SEG3, ES_SUS, ES_REL, ES_DONE };
typedef struct { int stage; float v, from, to, pos, step; } env_t;

static void env_seg(env_t *e, float to, float seconds, float sr)
{
    e->from = e->v; e->to = to; e->pos = 0;
    e->step = seconds <= 0.0f ? 2.0f : 1.0f / (seconds * sr);
}
static float env_run(env_t *e, const float *t, const float *l, int n, float sr)
{
    if (e->stage == ES_SUS) { e->v = l[2]; return e->v; }
    if (e->stage == ES_DONE) return e->v;
    e->pos += e->step * (float)n;
    while (e->pos >= 1.0f && e->stage != ES_SUS && e->stage != ES_DONE) {
        e->v = e->to;
        float over = (e->pos - 1.0f) / e->step;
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
typedef struct { float ph, sh, from, to, age, out, chaos; unsigned rng; } lfo_t;

/* -------------------------------------------------------------------- the waves' attacks --- */
/* what a sample of the real instrument carries at its start and the single cycle cannot: the bow's scrape, the
 * breath before the voice, the hammer, the brass's blat and the pitch settling into the note. Noise through a band
 * at hz (or at ratio x the note), for a time; the pitch from scoop semitones to the note over scoop_t. */
typedef struct { float noise, hz, ratio, q, decay, scoop, scoop_t; } attack_t;
static const attack_t ATTACKS[NAT] = {
    [AT_NONE] = { 0, 0, 0, 1, 0, 0, 0 },
    [AT_BOW] = { 0.10f, 3200, 0, 0.9f, 0.14f, -0.12f, 0.09f },
    [AT_VOICE] = { 0.10f, 2400, 0, 0.8f, 0.22f, -0.18f, 0.12f },
    [AT_HAMMER] = { 0.30f, 0, 5.0f, 1.0f, 0.010f, 0, 0 },
    [AT_TINE] = { 0.22f, 4200, 0, 1.0f, 0.012f, 0, 0 },
    [AT_CLICK] = { 0.16f, 6000, 0, 0.6f, 0.004f, 0, 0 },
    [AT_BLAT] = { 0.16f, 1100, 0, 1.6f, 0.06f, -0.55f, 0.07f },
    [AT_PICK] = { 0.30f, 5200, 0, 0.9f, 0.006f, 0, 0 },
    [AT_CHIFF] = { 0.22f, 0, 3.0f, 1.5f, 0.05f, -0.25f, 0.05f },
    [AT_REED] = { 0.12f, 1800, 0, 1.2f, 0.04f, -0.2f, 0.05f },
    [AT_STRIKE] = { 0.20f, 7000, 0, 0.8f, 0.004f, 0, 0 },
};

/* ------------------------------------------------------------------------------ a tone --- */
typedef struct {
    int on;
    int pending;                                 /* waiting for its TONE DELAY (or, K-OFF, for the key to go up) */
    int auto_rel;                                /* it started with the key already up: it lets go at its sustain */
    float wait;                                  /* (the samples still to wait) */
    float dgain;                                 /* K-OFF D: the level the time the key was held left it */
    float ph, ph2, ph3;                          /* the wave's phase; FM: the modulator's, a second partial's */
    float inc0, inc1;                            /* the phase's step: at the block's start and its end */
    float lv0, lv1;                              /* the octave copy (a fraction: two copies mixed) */
    float g0, g1, k;                             /* the filter's coefficients */
    float a0, a1;                                /* the TVA (mono) */
    float pl, pr;                                /* the pan's gains */
    float ic1, ic2, jc1, jc2;                    /* the filter's state (jc: its first stage) */
    env_t pe, fe, ae;
    lfo_t lfo[2];
    float rand_ct, drift_ofs, vgain, vel;
    float pan_note;                              /* RND / ALT: the pan this note was given */
    unsigned rng;
    float pk[7], os_env, os_res1, os_res2, wind;  /* the noises and the one-shot attacks */
    float fm1, fm2;                              /* FM: the indexes' envelopes */
    float atk_env, atk1, atk2, atk_g, scoop;     /* the wave's attack: its level, its band's state and tuning, the pitch */
    float br1, br2, br_g;                        /* the breath under the tone */
    float ana_drift, ana_to, ana_t, ana_lp;      /* the analogue oscillators' wander */
    float ens_ph[NENS], ens_lfo[NENS], ens_rate[NENS], ens_det[NENS];
    float mp[NMP], me[NMP], md[NMP], mr[NMP], ma[NMP];   /* MODAL: the partials' phases, levels, decays, ratios, levels */
    int nmp;
    float ks_lp, ks_hp, ks_gl, ks_damp;          /* the plucked string: its loss filter */
    int ks_w;
    float last;                                  /* the last sample (FXM) */
    int wcur;                                    /* the wave it plays (a new WAVEFORM: faded over to, not jumped to) */
    float wgain;                                 /* (that fade: down, the switch, up again) */
    float hr, ihr;                               /* the filter's headroom: a loud wave in at hr, out at 1/hr */
    float mnorm;                                 /* MODAL: its partials' sum brought to the other waves' level */
    float meter;
    float ks[KS_MAX];
    double upos;                                 /* USER WAVE (a sample): where it plays */
    int udir, ufresh;                            /* (its direction: PING-PONG, REVERSE; a note just begun) */
} tone_t;

typedef struct {
    int note, active, gate, held_by_pedal, steal_note;
    float vel, steal_vel;
    float glide, glide_to, glide_rate;
    unsigned age;
    float held;                                  /* the time since the key went down */
    float fade, fade_step;
    float drift, drift_to, drift_t, adrift, adrift_to;
    unsigned rng;
    tone_t t[JN_NTONE];
    int ch;                              /* MPE: its channel; its own bend, pressure, slide (around 0) */
    float mbend, mpress, mslide;
} voice_t;

struct jn {
    float sr, vsr;                               /* the output's rate, the voices' (twice it) */
    jn_user_t *user[JN_NTONE];                   /* USER WAVE: each tone's own wave (0: none) */
    float p[JN_NPARAM];
    voice_t v[JN_NVOICE];
    unsigned age;
    float bend, mod, after, expr, breath, foot, bright;
    int mpe, note_ch;                    /* MPE on; the channel of the note being started */
    float ch_bend[17], ch_press[17], ch_slide[17];   /* MPE: each channel's last (slide: around 0) */
    float ps[JN_NPARAM];                         /* the sliders as the sound follows them: a knob turned glides (no steps) */
    float bright_s, g_last, out_last;           /* (CC 74 and the levels, glided the same way) */
    int sustain;
    int stack[16], nstack;
    unsigned char down[128];             /* the keys held, as they came in (before OCTAVE): the last one up ends every voice */
    int ndown;
    float last_note;
    int alt[JN_NTONE];                           /* ALT-L / ALT-R: the side the next note goes to */
    float lfo_free[JN_NTONE][2];
    fx_t *fx;
    fx_params_t fxp;
    float level;
    float vb[2][2 * 512];                        /* the voices' samples, before the half-band filter */
    float lb[2][2 * 512 + 4];                    /* LO-FI: the voices at their lower rate */
    double lf_pos; float lf_cur[2];
    float hb[2][HB_TAPS * 2];                    /* its history (twice, so a window is always contiguous) */
    int hbw;
    unsigned rng;
    unsigned char kcount[128];   /* how often a key is down: a DAW may start a note again before ending it */
    unsigned kagain[128];   /* when it came again (the old note-off follows at once, in a DAW) */
    unsigned keyclock;
    swtd_vcm_card_t vcm[JN_NVOICE * JN_NTONE];   /* VCM: each voice's four tones their own small, fixed character */
    float vcm_amt, vk_env;                       /* (its amount; the envelope factor of the tone being worked on) */
};

static float HB[HB_TAPS];
static int hb_ready = 0;
static void hb_design(void)
{
    /* a half-band low-pass (cut at a quarter of the voices' rate), Kaiser window: flat to 20 kHz, 90 dB below */
    if (hb_ready) return;
    const int M = HB_TAPS - 1;
    const double beta = 8.6;
    double i0b = 0;
    for (int k = 0; k < 40; k++) { double t = pow(beta / 2, k) / tgamma(k + 1); i0b += t * t; }
    double sum = 0;
    for (int n = 0; n < HB_TAPS; n++) {
        double m = n - M / 2.0;
        double sinc = m == 0 ? 0.5 : sin(3.14159265358979 * 0.5 * m) / (3.14159265358979 * m);
        double r = 2.0 * n / M - 1.0, x = beta * sqrt(1 - r * r), i0 = 0;
        for (int k = 0; k < 40; k++) { double t = pow(x / 2, k) / tgamma(k + 1); i0 += t * t; }
        HB[n] = (float)(sinc * i0 / i0b);
        sum += HB[n];
    }
    for (int n = 0; n < HB_TAPS; n++) HB[n] = (float)(HB[n] / sum);
    hb_ready = 1;
}

static void wave_peaks(void);
static signed char glides[JN_NPARAM];          /* (the sliders that glide: params_glide) */
static void glides_build(void);
/* ---------------------------------------------------------------------------------- setup --- */
jn_t *jn_new(float sr)
{
    jn_waves_build();
    wave_peaks();
    glides_build();
    hb_design();
    jn_t *u = (jn_t *)calloc(1, sizeof(jn_t));
    u->sr = sr > 8000 ? sr : 44100;
    u->vsr = u->sr * 2.0f;
    u->fx = fx_new(u->sr);
    u->rng = 0x2545F491u;
    for (int i = 0; i < JN_NPARAM; i++) u->p[i] = u->ps[i] = jn_param_info(i)->def;
    u->bright = u->bright_s = 0.5f;
    u->g_last = u->out_last = -1;
    u->expr = 1.0f;
    u->last_note = -1;
    for (int i = 0; i < JN_NVOICE; i++) { u->v[i].rng = 0x9E3779B9u * (unsigned)(i + 1); u->v[i].note = -1; }
    u->vk_env = 1.0f;
    swtd_vcm_make(u->vcm, JN_NVOICE, JN_NTONE, swtd_vcm_seed("jein"), 0.0f);
    return u;
}
void jn_free(jn_t *u) { if (!u) return; for (int t = 0; t < JN_NTONE; t++) jn_user_free(u->user[t]); fx_free(u->fx); free(u); }
void jn_set_rate(jn_t *u, float sr)
{
    u->sr = sr > 8000 ? sr : 44100;
    u->vsr = u->sr * 2.0f;
    fx_set_rate(u->fx, u->sr);
    jn_all_off(u);
    memset(u->hb, 0, sizeof u->hb);
}
void jn_param(jn_t *u, int p, float v) { if (p >= 0 && p < JN_NPARAM) { u->p[p] = v; if (!glides[p]) u->ps[p] = v; } }
float jn_get(const jn_t *u, int p) { return p >= 0 && p < JN_NPARAM ? u->p[p] : 0; }
static inline float TPv(const jn_t *u, int t, int p) { return u->ps[TP(t, p)]; }

/* the sound's sliders (cutoff, resonance, level, pan, FXM, fine tune) glide to a new value in about 15 ms: a knob or a controller (7 bits, once per host block) moved the
 * cutoff, the level, the pan in steps - heard as a zipper and a crackle, louder through the effects. The choices and
 * switches change at once. */
static void params_glide(jn_t *u, float dt)
{
    float a = 1.0f - expf(-dt / 0.015f);
    for (int i = 0; i < JN_NPARAM; i++)
        if (glides[i]) u->ps[i] += (u->p[i] - u->ps[i]) * a;
    u->bright_s += (u->bright - u->bright_s) * a;
}
static void glides_build(void)
{
    for (int i = 0; i < JN_NPARAM; i++) {
            int t = jn_param_tone(i), q = t < 0 ? i : i - TP(t, 0);
            int k = jn_param_info(i)->kind;
            glides[i] = t < 0 ? (i == P_PAN || i == P_TUNE || i == P_ANALOG
                               || ((k == PK_SLIDER || k == PK_BIPOLAR) && i >= P_EQ_LOWF && i <= P_RV_LEVEL))
                              : (q == TP_CUTOFF || q == TP_RES || q == TP_LEVEL || q == TP_PAN || q == TP_FXM_DEPTH
                                 || q == TP_FINE);
    }
}
static inline int TPi(const jn_t *u, int t, int p) { return (int)lroundf(u->p[TP(t, p)]); }
static inline int Pi(const jn_t *u, int p) { return (int)lroundf(u->p[p]); }
static int wave_index(const jn_t *u, int t)
{
    int w = TPi(u, t, TP_WAVE);
    return w < 0 ? 0 : w >= JN_NWAVE ? JN_NWAVE - 1 : w;
}
static const jn_wave_t *wave_of(const jn_t *u, int t) { return &JN_WAVES[wave_index(u, t)]; }
static inline const jn_wave_t *wave_cur(const tone_t *s) { return &JN_WAVES[s->wcur]; }

/* the waves' loudest: a table's peak (an ensemble's voices adding up), so the filter is not overdriven by the wave
 * alone - a bell, an organ or a fat ensemble came in far over 1 and the TVF's clip turned them into a crackle */
#define WMAX 128
static float WPEAK[WMAX];
static void wave_peaks(void)
{
    for (int i = 0; i < JN_NWAVE && i < WMAX; i++) {
        const jn_wave_t *w = &JN_WAVES[i];
        float pk = 1.0f;
        if (w->kind == WK_TABLE) {
            pk = 0;
            for (int l = 0; l < WT_LEVELS; l++) {
                const float *tb = jn_table(w->spec, l);
                for (int j = 0; j < WT_LEN; j++) if (fabsf(tb[j]) > pk) pk = fabsf(tb[j]);
            }
            if (w->voices > 1) pk *= 0.85f * sqrtf((float)(w->voices > NENS ? NENS : w->voices)) * 1.1f;
            pk += w->breath * 0.6f;
        }
        WPEAK[i] = pk;
    }
}
/* the tone's headroom for its wave (MODAL: its partials, as struck); the filter's state kept at the same level */
static void tone_headroom(tone_t *s)
{
    const jn_wave_t *w = wave_cur(s);
    float pk = s->wcur < WMAX ? WPEAK[s->wcur] : 1.0f;
    if (w->kind == WK_MODAL) {
        float sum = 0;
        for (int k = 0; k < s->nmp; k++) sum += s->ma[k];
        float m = sum * 0.8f * 0.9f;
        s->mnorm = m > 1.25f ? 1.25f / m : 1.0f;
        pk = m * s->mnorm;
    }
    float hr = pk > 0.95f ? 0.95f / pk : 1.0f, old = s->hr > 0 ? s->hr : 1.0f;
    float r = hr / old;
    s->ic1 *= r; s->ic2 *= r; s->jc1 *= r; s->jc2 *= r;
    s->hr = hr; s->ihr = 1.0f / hr;
}

/* the velocity curves 1 .. 7 (from soft to hard; 4 straight) */
static float vcurve(int k, float v)
{
    switch (k) {
    case 0: return powf(v, 2.6f);
    case 1: return powf(v, 1.8f);
    case 2: return powf(v, 1.3f);
    case 3: return v;
    case 4: return powf(v, 0.7f);
    case 5: return v * v * (3 - 2 * v);
    default: return powf(v, 0.45f);
    }
}
/* a velocity sensitivity (-50 .. +50): the share of the level velocity takes away */
static float vel_scale(float sens, float vc)
{
    if (sens >= 0) return (1.0f - sens) + sens * vc * 1.1f;
    return (1.0f + sens) + -sens * (1.0f - vc);
}

/* an envelope's times and levels for this note: which 0 pitch, 1 TVF, 2 TVA */
static const swtd_vcm_card_t *vcard(const jn_t *u, const voice_t *v, int t) { return &u->vcm[(int)(v - u->v) * JN_NTONE + t]; }

static void env_times(const jn_t *u, int t, int which, float note, float vc, float *T, float *L)
{
    static const int TV[3] = { TP_PE_TVELO, TP_F_TVELO, TP_A_TVELO }, TK[3] = { TP_PE_TKF, TP_F_TKF, TP_A_TKF };
    float tv = jc_bip(TPv(u, t, TV[which]));
    float kf = (float)(TPi(u, t, TK[which]) - 10) / 10.0f;
    float t1 = powf(2.0f, -tv * (vc - 0.5f) * 4.0f);               /* T1: faster struck hard (sens > 0) */
    float tk = powf(2.0f, -kf * (note - 60.0f) / 12.0f);           /* T2 .. T4: by the key */
    if (which == 0) {
        T[0] = jc_time(TPv(u, t, TP_PE_T1)) * t1; L[0] = jc_bip(TPv(u, t, TP_PE_L1));
        T[1] = jc_time(TPv(u, t, TP_PE_T2)) * tk; L[1] = jc_bip(TPv(u, t, TP_PE_LS));
        T[2] = 0; L[2] = L[1];
        T[3] = jc_time(TPv(u, t, TP_PE_T3)) * tk; L[3] = jc_bip(TPv(u, t, TP_PE_L3));
    } else if (which == 1) {
        T[0] = jc_time(TPv(u, t, TP_FE_T1)) * t1; L[0] = TPv(u, t, TP_FE_L1);
        T[1] = jc_time(TPv(u, t, TP_FE_T2)) * tk; L[1] = TPv(u, t, TP_FE_L2);
        T[2] = jc_time(TPv(u, t, TP_FE_T3)) * tk; L[2] = TPv(u, t, TP_FE_LS);
        T[3] = jc_time(TPv(u, t, TP_FE_T4)) * tk; L[3] = TPv(u, t, TP_FE_L4);
    } else {
        T[0] = jc_time(TPv(u, t, TP_AE_T1)) * t1; L[0] = TPv(u, t, TP_AE_L1);
        T[1] = jc_time(TPv(u, t, TP_AE_T2)) * tk; L[1] = TPv(u, t, TP_AE_L2);
        T[2] = jc_time(TPv(u, t, TP_AE_T3)) * tk; L[2] = TPv(u, t, TP_AE_LS);
        T[3] = jc_time(TPv(u, t, TP_AE_T4)) * tk + 0.002f; L[3] = 0;
    }
    for (int k = 0; k < 4; k++) T[k] *= u->vk_env;   /* (VCM: this tone's envelopes a shade quicker or slower) */
}

/* does tone t play this key at this velocity - and how loud (the velocity range's fade) */
static float tone_plays(const jn_t *u, int t, int note, float vel)
{
    if (TPi(u, t, TP_ON) == 0) return 0;
    int lo = jc_note(TPv(u, t, TP_KEY_LO)), hi = jc_note(TPv(u, t, TP_KEY_HI));
    if (lo > hi) { int s = lo; lo = hi; hi = s; }
    if (note < lo || note > hi) return 0;
    int mode = TPi(u, t, TP_VR_MODE);
    if (mode == VR_ALL) return 1;
    float v = vel * 127.0f, pt = TPv(u, t, TP_VR_POINT) * 127.0f, fw = TPv(u, t, TP_VR_FADE) * 127.0f;
    float d = mode == VR_LOW ? v - pt : pt - v;                       /* (how far it lies on the wrong side) */
    if (d < 0) return 1;
    if (fw <= 0.5f) return 0;
    return d >= fw ? 0 : 1.0f - d / fw;
}

/* --------------------------------------------------------------------------- a tone's start --- */
static void ks_excite(tone_t *s, const jn_wave_t *w, float hz, float vsr, float vel)
{
    int L = (int)(vsr / (hz > 20.0f ? hz : 20.0f));
    if (L > KS_MAX - 2) L = KS_MAX - 2;
    if (L < 2) L = 2;
    float lp = 0, bright = clampf(w->a * (0.55f + 0.6f * vel), 0.05f, 1.0f);
    for (int i = 0; i < KS_MAX; i++) s->ks[i] = 0;
    for (int i = 0; i < L; i++) {
        float n = rnd_bi(&s->rng);
        lp += (n - lp) * bright;
        s->ks[i] = lp;
    }
    int off = L / 7;                                                  /* (plucked a seventh of the way along) */
    for (int i = L - 1; i >= off; i--) s->ks[i] -= 0.5f * s->ks[i - off];
    s->ks_w = L; s->ks_lp = 0; s->ks_hp = 0;            /* (the next write after the pluck: it is read from now) */
    /* the loss per round trip: the higher notes die sooner, as a shorter string's */
    float t60 = w->b * powf(220.0f / (hz > 30 ? hz : 30), 0.4f);
    s->ks_gl = powf(10.0f, -3.0f / (t60 * hz > 0.5f ? t60 * hz : 0.5f));
    s->ks_damp = clampf(0.25f + 0.55f * w->a, 0.1f, 0.95f);
}

/* the wave's own beginning: its attack, its partials, its string */
static void wave_start(jn_t *u, voice_t *v, int t, tone_t *s, float note)
{
    s->wcur = wave_index(u, t);
    s->wgain = 1.0f;
    const jn_wave_t *w = wave_cur(s);
    const attack_t *a = &ATTACKS[w->attack < NAT ? w->attack : 0];
    s->os_env = 1.0f; s->os_res1 = s->os_res2 = 0;
    s->fm1 = 1.0f; s->fm2 = 1.0f;
    s->atk_env = a->noise > 0 ? 1.0f : 0.0f; s->atk1 = s->atk2 = 0;
    s->scoop = a->scoop;
    float hz = 440.0f * powf(2.0f, (note + jc_coarse(TPv(u, t, TP_COARSE)) - 69.0f) / 12.0f);
    if (w->kind == WK_PLUCK) ks_excite(s, w, hz, u->vsr, v->vel);
    if (w->kind == WK_MODAL) {
        int n;
        const jn_partial_t *p = jn_partials(w->spec, &n);
        s->nmp = n > NMP ? NMP : n;
        float bright = 0.45f + 0.75f * v->vel;                        /* (struck harder, the upper partials louder) */
        for (int k = 0; k < s->nmp; k++) {
            s->mp[k] = 0.25f * (float)k;
            s->mr[k] = p[k].r;
            float up = p[k].r > 1.5f ? powf(bright, 1.0f + 0.25f * p[k].r) : 1.0f;
            s->ma[k] = p[k].a * up;
            s->me[k] = 1.0f;
            /* its decay: the higher the note, the sooner it dies */
            float d = p[k].d * w->a * powf(261.6f / (hz > 30 ? hz : 30), 0.55f);
            s->md[k] = expf(-1.0f / ((d > 0.003f ? d : 0.003f) * u->vsr));
        }
    }
    tone_headroom(s);
}

/* a new WAVEFORM while the tone sounds: at the bottom of its fade the wave changes (a struck or plucked wave struck
 * again, as it must be to sound at all; the others go on from where they are) */
static void wave_switch(jn_t *u, voice_t *v, int t, tone_t *s)
{
    const jn_wave_t *w = wave_of(u, t);
    if (w->kind == WK_MODAL || w->kind == WK_PLUCK) wave_start(u, v, t, s, (float)v->note);
    else { s->wcur = wave_index(u, t); tone_headroom(s); }
    s->wgain = 0;
}

static void tone_fire(jn_t *u, voice_t *v, int t, int was)
{
    u->vk_env = vcard(u, v, t)->env;
    tone_t *s = &v->t[t];
    s->upos = 0; s->udir = 1; s->ufresh = 1;     /* (a USER WAVE sample starts from its beginning, every note) */
    float note = (float)v->note, vc = vcurve(TPi(u, t, TP_VCURVE), v->vel);
    float T[4], L[4];
    env_times(u, t, 0, note, vc, T, L); env_start(&s->pe, jc_bip(TPv(u, t, TP_PE_L0)), T, L, u->vsr);
    env_times(u, t, 1, note, vc, T, L); env_start(&s->fe, 0, T, L, u->vsr);
    env_times(u, t, 2, note, vc, T, L); env_start(&s->ae, was ? s->ae.v : 0, T, L, u->vsr);
    wave_start(u, v, t, s, note);
    for (int k = 0; k < 2; k++) {
        lfo_t *o = &s->lfo[k];
        int key = TPi(u, t, TP_LFO(k) + LF_KEY);
        o->ph = key ? 0 : u->lfo_free[t][k];
        o->age = 0;
        o->rng = v->rng ^ (unsigned)(k * 7919 + t * 104729);
        o->sh = rnd_bi(&o->rng); o->from = o->sh; o->to = rnd_bi(&o->rng);
        o->chaos = 0.37f + 0.2f * (0.5f + 0.5f * rnd_bi(&o->rng));
    }
}

static void tone_start(jn_t *u, voice_t *v, int t, int retrigger)
{
    tone_t *s = &v->t[t];
    if (!retrigger && s->on) return;          /* (legato: the envelopes go on) */
    int was = s->on && !s->pending;
    float g = tone_plays(u, t, v->note, v->vel);
    s->on = g > 0;
    if (!s->on) return;
    s->vgain = g;
    s->vel = v->vel;
    s->dgain = 1.0f;
    s->auto_rel = 0;
    if (!was) {
        s->ph = 0; s->ph2 = 0.33f; s->ph3 = 0.71f; s->upos = 0;
        s->ic1 = s->ic2 = s->jc1 = s->jc2 = 0;
        s->a0 = s->a1 = 0;
        s->inc0 = -1; s->g1 = 0; s->lv1 = -1;
        s->rng = v->rng ^ (0x85EBCA6Bu * (unsigned)(t + 1));
        memset(s->pk, 0, sizeof s->pk);
        s->br1 = s->br2 = 0; s->wind = 0; s->last = 0;
        for (int k = 0; k < NENS; k++) {
            s->ens_ph[k] = 0.5f + 0.5f * rnd_bi(&s->rng);
            s->ens_lfo[k] = 0.5f + 0.5f * rnd_bi(&s->rng);
            s->ens_rate[k] = 3.8f + 2.4f * (0.5f + 0.5f * rnd_bi(&s->rng));
            s->ens_det[k] = rnd_bi(&s->rng);
        }
        s->ana_drift = rnd_bi(&s->rng); s->ana_to = rnd_bi(&s->rng); s->ana_t = 0; s->ana_lp = 0;
    }
    s->rand_ct = rnd_bi(&v->rng) * jc_random(TPv(u, t, TP_RANDOM));
    s->drift_ofs = rnd_bi(&v->rng);
    /* the pan this note gets: RND anywhere, ALT-L / ALT-R from side to side */
    int pm = TPi(u, t, TP_PAN_MODE);
    if (pm == PM_RND) s->pan_note = rnd_bi(&v->rng);
    else if (pm == PM_ALTL || pm == PM_ALTR) {
        float side = (u->alt[t] ? 1.0f : -1.0f) * (pm == PM_ALTL ? 1.0f : -1.0f);
        s->pan_note = side * fabsf(jc_bip(TPv(u, t, TP_PAN)) > 0.02f ? fabsf(jc_bip(TPv(u, t, TP_PAN))) : 1.0f);
        u->alt[t] ^= 1;
    } else s->pan_note = 0;
    /* TONE DELAY */
    int mode = TPi(u, t, TP_TD_MODE);
    float delay = jc_tdelay(TPv(u, t, TP_TD_TIME));
    if (mode == TD_KOFFN || mode == TD_KOFFD) {
        s->pending = 2;                       /* (until the key goes up) */
        s->wait = delay * u->vsr;
        s->ae.v = 0; s->ae.stage = ES_DONE;
        return;
    }
    s->pending = delay > 0.0005f && !was;
    s->wait = s->pending ? delay * u->vsr : 0;
    if (!s->pending) tone_fire(u, v, t, was);
}

/* --------------------------------------------------------------------------------- notes --- */
static float voice_loudness(const voice_t *v)
{
    float lv = 0;
    for (int t = 0; t < JN_NTONE; t++) if (v->t[t].on) lv += v->t[t].meter;
    return lv;
}
static voice_t *find_voice(jn_t *u)
{
    for (int i = 0; i < JN_NVOICE; i++) if (!u->v[i].active) return &u->v[i];
    voice_t *best = 0;
    /* first the voices whose keys are up: the quietest of them */
    float q = 1e9f;
    for (int i = 0; i < JN_NVOICE; i++) {
        voice_t *v = &u->v[i];
        if (v->gate || v->held_by_pedal || v->fade_step > 0) continue;
        float lv = voice_loudness(v);
        if (lv < q) { q = lv; best = v; }
    }
    if (best) return best;
    /* then, as VOICE PRIORITY says: LAST (the oldest goes) or LOUDEST (the quietest goes) */
    if (Pi(u, P_PRIORITY) == VP_LOUDEST) {
        for (int i = 0; i < JN_NVOICE; i++)
            if (u->v[i].fade_step <= 0) { float lv = voice_loudness(&u->v[i]); if (lv < q) { q = lv; best = &u->v[i]; } }
    } else {
        unsigned oldest = 0xffffffffu;
        for (int i = 0; i < JN_NVOICE; i++)
            if (u->v[i].fade_step <= 0 && u->v[i].age < oldest) { oldest = u->v[i].age; best = &u->v[i]; }
    }
    return best ? best : &u->v[0];
}

static void voice_begin(jn_t *u, voice_t *v, int note, float vel, int retrigger, int held_before)
{
    float from = u->last_note;
    int porta = u->p[P_PORTA] > 0.5f, solo = u->p[P_SOLO] > 0.5f;
    int legato_only = Pi(u, P_PORTA_MODE) == 1;
    v->note = note; v->vel = vel;
    {   /* MPE: a note on its own channel starts with that channel's bend, pressure and slide */
        const int c_ = u->note_ch, own_ = u->mpe && c_ >= 2 && c_ <= 16;
        v->ch = c_;
        v->mbend = own_ ? u->ch_bend[c_] : 0.0f;
        v->mpress = own_ ? u->ch_press[c_] : 0.0f;
        v->mslide = own_ ? u->ch_slide[c_] : 0.0f;
    }
    v->glide_to = (float)note;
    int glide = porta && from >= 0 && (!legato_only || held_before);
    if (!glide) v->glide = (float)note;
    else if (!(solo && v->active)) v->glide = from;
    /* TIME: every glide takes the same time; RATE: the same speed (semitones a second) */
    float pt = jc_porta(u->p[P_PORTA_TIME]);
    float dist = fabsf(v->glide_to - v->glide);
    v->glide_rate = Pi(u, P_PORTA_TYPE) == 0 ? (dist > 0.01f ? dist / pt : 1e6f) : 12.0f / pt;
    if (!v->active) {
        for (int t = 0; t < JN_NTONE; t++) v->t[t].on = 0;
        v->drift = rnd_bi(&v->rng); v->drift_to = rnd_bi(&v->rng); v->drift_t = 0;
        v->adrift = rnd_bi(&v->rng); v->adrift_to = rnd_bi(&v->rng);
    }
    v->active = 1; v->gate = 1; v->held_by_pedal = 0;
    v->age = ++u->age;
    if (retrigger) v->held = 0;
    v->fade = 1.0f; v->fade_step = 0;
    for (int t = 0; t < JN_NTONE; t++) tone_start(u, v, t, retrigger);
    int any = 0;
    for (int t = 0; t < JN_NTONE; t++) any |= v->t[t].on;
    if (!any) v->active = 0;
    u->last_note = (float)note;
}

static void tone_release(jn_t *u, voice_t *v, int t)
{
    u->vk_env = vcard(u, v, t)->env;
    tone_t *s = &v->t[t];
    if (!s->on) return;
    int mode = TPi(u, t, TP_TD_MODE);
    if (s->pending == 2) {
        /* K-OFF: now it begins (after its delay); K-OFF D: as loud as the time held leaves it */
        s->pending = s->wait > 0.5f ? 1 : 0;
        s->auto_rel = 1;
        if (mode == TD_KOFFD) s->dgain = expf(-v->held / 1.2f);
        if (!s->pending) tone_fire(u, v, t, 0);
        return;
    }
    if (s->pending) {
        if (mode == TD_HOLD) { s->on = 0; return; }                    /* (let go too soon: it never sounds) */
        if (mode == TD_PLAYMATE) { s->pending = 0; s->auto_rel = 1; tone_fire(u, v, t, 0); return; }
        s->auto_rel = 1;                                                /* NORMAL: it still comes, then lets go */
        return;
    }
    float T[4], L[4], note = (float)v->note, vc = vcurve(TPi(u, t, TP_VCURVE), v->vel);
    env_times(u, t, 0, note, vc, T, L); env_release(&s->pe, T, L, u->vsr);
    env_times(u, t, 1, note, vc, T, L); env_release(&s->fe, T, L, u->vsr);
    env_times(u, t, 2, note, vc, T, L); env_release(&s->ae, T, L, u->vsr);
}

static void voice_release(jn_t *u, voice_t *v)
{
    v->gate = 0;
    if (u->sustain) {
        /* the pedal holds the tones whose HOLD CONTROL is on; the others go */
        v->held_by_pedal = 1;
        for (int t = 0; t < JN_NTONE; t++) if (!TPi(u, t, TP_HOLD)) tone_release(u, v, t);
        return;
    }
    for (int t = 0; t < JN_NTONE; t++) tone_release(u, v, t);
}

static int note_shift(const jn_t *u) { return (Pi(u, P_OCTAVE) - 1) * 12; }

static void jn_note_off_k(jn_t *u, int note);
static void jn_note_on_k(jn_t *u, int note, float vel)
{
    if (vel <= 0.0f) { jn_note_off_k(u, note); return; }
    if (note >= 0 && note < 128 && !u->down[note]) { u->down[note] = 1; u->ndown++; }
    note += note_shift(u);
    if (note < 0 || note > 127) return;
    if (u->p[P_SOLO] > 0.5f) {
        int held = u->nstack > 0;
        int legato = u->p[P_LEGATO] > 0.5f && held;
        if (u->nstack < 16) u->stack[u->nstack++] = note;
        voice_t *v = &u->v[0];
        for (int i = 1; i < JN_NVOICE; i++) if (u->v[i].active) { u->v[i].fade_step = 1.0f / (0.004f * u->vsr); u->v[i].steal_note = -1; }
        voice_begin(u, v, note, vel, !(legato && v->active && v->gate), held);
        return;
    }
    int held = 0;
    for (int i = 0; i < JN_NVOICE; i++) held |= u->v[i].active && u->v[i].gate;
    for (int i = 0; i < JN_NVOICE; i++)
        if (u->v[i].active && u->v[i].note == note && u->v[i].gate && u->v[i].fade_step <= 0)
            voice_release(u, &u->v[i]);   /* (the same key again: the old note lets go, a new voice plays - as a sampler does) */
    voice_t *v = find_voice(u);
    if (v->active) {
        v->fade_step = 1.0f / (0.003f * u->vsr);
        v->steal_note = note; v->steal_vel = vel;
        return;
    }
    voice_begin(u, v, note, vel, 1, held);
}

static void note_off_inner(jn_t *u, int note);
static void jn_note_off_k(jn_t *u, int note)
{
    if (note >= 0 && note < 128 && u->down[note]) { u->down[note] = 0; u->ndown--; }
    note_off_inner(u, note);
    /* the last key up: every voice still gated ends - also one a key started under the patch before a patch change
       (another OCTAVE, poly <-> SOLO), which the new patch's key-up no longer finds */
    if (u->ndown == 0 && !u->sustain)
        for (int i = 0; i < JN_NVOICE; i++)
            if (u->v[i].active && u->v[i].gate && !u->v[i].held_by_pedal) voice_release(u, &u->v[i]);
}
static void note_off_inner(jn_t *u, int note)
{
    note += note_shift(u);
    if (u->p[P_SOLO] > 0.5f) {
        int k = -1;
        for (int i = 0; i < u->nstack; i++) if (u->stack[i] == note) k = i;
        if (k >= 0) { for (int i = k; i < u->nstack - 1; i++) u->stack[i] = u->stack[i + 1]; u->nstack--; }
        voice_t *v = &u->v[0];
        if (!v->active || v->note != note) return;
        if (u->nstack > 0) {
            int legato = u->p[P_LEGATO] > 0.5f;
            voice_begin(u, v, u->stack[u->nstack - 1], v->vel, !legato, 1);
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
        if (u->v[i].active && u->v[i].held_by_pedal) {
            u->v[i].held_by_pedal = 0;
            for (int t = 0; t < JN_NTONE; t++) if (TPi(u, t, TP_HOLD)) tone_release(u, &u->v[i], t);
        }
}
void jn_bend(jn_t *u, float v) { u->bend = v; }
void jn_modwheel(jn_t *u, float v) { u->mod = v; }
void jn_pressure(jn_t *u, float v) { u->after = v; }
void jn_expression(jn_t *u, float v) { u->expr = v; }
void jn_breath(jn_t *u, float v) { u->breath = v; }
void jn_foot(jn_t *u, float v) { u->foot = v; }
void jn_brightness(jn_t *u, float v) { u->bright = v; }
void jn_all_off(jn_t *u)
{
    memset(u->kcount, 0, sizeof u->kcount);
    for (int i = 0; i < JN_NVOICE; i++) { u->v[i].active = 0; u->v[i].gate = 0; u->v[i].fade_step = 0; }
    u->nstack = 0;
    u->sustain = 0;
    fx_clear(u->fx);
}

/* ------------------------------------------------------------------------- the control rate --- */
static float lfo_step(jn_t *u, tone_t *s, int t, int k, int n, float rate_mul)
{
    lfo_t *o = &s->lfo[k];
    int base = TP_LFO(k);
    int wave = TPi(u, t, base + LF_WAVE);
    float rate = jc_lfo(TPv(u, t, base + LF_RATE)) * rate_mul, delay = jc_lfo_delay(TPv(u, t, base + LF_DELAY));
    float fade = jc_lfo_fade(TPv(u, t, base + LF_FADE));
    int ofs = TPi(u, t, base + LF_OFS);
    float dt = (float)n / u->vsr;
    o->age += dt;
    int half = o->ph < 0.5f;
    o->ph += rate * dt;
    int wrapped = 0;
    while (o->ph >= 1.0f) { o->ph -= 1.0f; wrapped = 1; }
    if (wrapped || (half && o->ph >= 0.5f)) o->chaos = 3.91f * o->chaos * (1.0f - o->chaos);   /* CHS: a logistic map */
    if (wrapped) { o->from = o->to; o->to = rnd_bi(&o->rng); o->sh = rnd_bi(&o->rng); }
    float p = o->ph, w;
    switch (wave) {
    case LW_TRI: w = p < 0.5f ? p * 4 - 1 : 3 - p * 4; break;
    case LW_SIN: w = sinf(TWO_PI * p); break;
    case LW_SAW: w = p * 2 - 1; break;
    case LW_SQU: w = p < 0.5f ? 1.0f : -1.0f; break;
    case LW_TRP: { float tr = p < 0.5f ? p * 4 - 1 : 3 - p * 4; w = clampf(tr * 1.8f, -1, 1); break; }
    case LW_SH: w = o->sh; break;
    case LW_CHS: o->out += (o->chaos * 2.0f - 1.0f - o->out) * 0.25f; w = o->out; break;
    default: { float x = p * p * (3 - 2 * p); w = o->from + (o->to - o->from) * x; break; }   /* RND: smooth */
    }
    if (ofs == LO_PLUS) w = w * 0.5f + 0.5f;
    else if (ofs == LO_MINUS) w = w * 0.5f - 0.5f;
    /* DELAY, then FADE: in (> 0) or out (< 0) */
    float amt;
    if (o->age < delay) amt = fade < 0 ? 1.0f : 0.0f;
    else {
        float a = o->age - delay;
        if (fade > 0.01f) amt = a >= fade ? 1.0f : a / fade;
        else if (fade < -0.01f) amt = a >= -fade ? 0.0f : 1.0f - a / -fade;
        else amt = 1.0f;
    }
    return w * amt;
}

static float ctl_src(const jn_t *u, int src)
{
    switch (src) {
    case CS_MOD: return u->mod;
    case CS_AFTER: return u->after;
    case CS_EXP: return u->expr;
    case CS_BREATH: return u->breath;
    case CS_PBEND: return u->bend;
    case CS_FOOT: return u->foot;
    default: return 0;
    }
}

static void tone_control(jn_t *u, voice_t *v, int t, int n)
{
    u->vk_env = vcard(u, v, t)->env;
    const swtd_vcm_card_t *vk = vcard(u, v, t);
    tone_t *s = &v->t[t];
    float sr = u->vsr, note = v->glide;
    float T[4], L[4];
    const jn_wave_t *wv = wave_cur(s);
    float vc = vcurve(TPi(u, t, TP_VCURVE), v->vel);
    if (s->pending) {
        s->a0 = s->a1 = 0;
        s->meter = 0;
        if (s->pending == 2) return;                                 /* (K-OFF: waiting for the key) */
        s->wait -= (float)n;
        if (s->wait > 0) return;
        s->pending = 0;
        tone_fire(u, v, t, 0);
    }
    /* the control matrix: two sources, each to four destinations */
    float c_pitch = 0, c_cut = 0, c_res = 0, c_lvl = 1, c_pl[2] = { 0, 0 }, c_fl[2] = { 0, 0 }, c_al[2] = { 0, 0 };
    float c_rate[2] = { 1, 1 };
    for (int c = 0; c < 2; c++) {
        float x = ctl_src(u, Pi(u, c ? P_CSRC2 : P_CSRC1));
        int base = c ? TP_C2_D1 : TP_C1_D1;
        for (int d = 0; d < 4; d++) {
            int dst = TPi(u, t, base + 2 * d);
            if (dst == CD_OFF) continue;
            float a = jc_bip(TPv(u, t, base + 2 * d + 1)), ax = a * x;
            switch (dst) {
            case CD_PITCH: c_pitch += jc_bip2(TPv(u, t, base + 2 * d + 1)) * x * 12.0f; break;
            case CD_CUTOFF: c_cut += ax * 50.0f; break;
            case CD_RES: c_res += ax; break;
            case CD_LEVEL: c_lvl *= 1.0f + ax; break;
            case CD_PLFO1: c_pl[0] += ax; break;
            case CD_PLFO2: c_pl[1] += ax; break;
            case CD_FLFO1: c_fl[0] += ax; break;
            case CD_FLFO2: c_fl[1] += ax; break;
            case CD_ALFO1: c_al[0] += ax; break;
            case CD_ALFO2: c_al[1] += ax; break;
            case CD_LFO1R: c_rate[0] *= powf(2.0f, ax * 3.0f); break;
            case CD_LFO2R: c_rate[1] *= powf(2.0f, ax * 3.0f); break;
            }
        }
    }
    if (c_lvl < 0) c_lvl = 0;
    float lf[2] = { lfo_step(u, s, t, 0, n, c_rate[0]), lfo_step(u, s, t, 1, n, c_rate[1]) };
    env_times(u, t, 0, note, vc, T, L); float pe = env_run(&s->pe, T, L, n, sr);
    env_times(u, t, 1, note, vc, T, L); float fe = env_run(&s->fe, T, L, n, sr);
    env_times(u, t, 2, note, vc, T, L); float ae = env_run(&s->ae, T, L, n, sr);
    if (s->auto_rel && s->ae.stage == ES_SUS) {
        /* (started with the key up: it lets go as soon as it reaches its sustain) */
        s->auto_rel = 0;
        env_times(u, t, 0, note, vc, T, L); env_release(&s->pe, T, L, sr);
        env_times(u, t, 1, note, vc, T, L); env_release(&s->fe, T, L, sr);
        env_times(u, t, 2, note, vc, T, L); env_release(&s->ae, T, L, sr);
    }
    if (s->ae.stage == ES_DONE) { s->on = 0; return; }
    float dt = (float)n / sr;
    /* the wave's attack: its noise fades, its pitch settles */
    const attack_t *a = &ATTACKS[wv->attack < NAT ? wv->attack : 0];
    if (a->noise > 0) s->atk_env *= expf(-dt / (a->decay > 0.001f ? a->decay : 0.001f));
    if (a->scoop_t > 0) s->scoop *= expf(-dt / a->scoop_t);
    /* the analogue oscillators wander */
    s->ana_t += dt * 0.9f;
    if (s->ana_t >= 1.0f) { s->ana_t -= 1.0f; s->ana_drift = s->ana_to; s->ana_to = rnd_bi(&s->rng); }
    float ana = s->ana_drift + (s->ana_to - s->ana_drift) * s->ana_t * s->ana_t * (3 - 2 * s->ana_t);
    /* the pitch */
    float analog = u->ps[P_ANALOG];
    float drift = v->drift + (v->drift_to - v->drift) * v->drift_t;
    int pk = TPi(u, t, TP_PKF);
    float kf = JN_PKF[pk < 0 ? 0 : pk >= JN_NPKF ? JN_NPKF - 1 : pk] / 100.0f;
    float st = 60.0f + (note - 60.0f) * kf + jc_coarse(TPv(u, t, TP_COARSE)) + jc_fine(TPv(u, t, TP_FINE)) / 100.0f
             + s->rand_ct / 100.0f + jc_tune(u->ps[P_TUNE]) / 100.0f + s->scoop;
    if (wv->kind == WK_ANALOG) st += ana * 0.035f;
    if (TPi(u, t, TP_BENDER)) st += u->bend >= 0 ? u->bend * lroundf(u->p[P_BEND_UP] * 12.0f) : u->bend * lroundf(u->p[P_BEND_DN] * 48.0f);
    if (u->mpe && v->ch >= 2) st += v->mbend * 48.0f;   /* (MPE: the note's own bend) */
    float pdepth = (float)(TPi(u, t, TP_PE_DEPTH) - 12) / 12.0f * vel_scale(jc_bip(TPv(u, t, TP_PE_VELO)), vc);
    st += jc_pitch_level(pe) * pdepth + c_pitch;
    for (int k = 0; k < 2; k++) st += lf[k] * (jc_lfo_pitch(TPv(u, t, TP_LFO(k) + LF_PITCH)) + c_pl[k] * 2.0f);
    st += analog * (0.14f * drift + 0.05f * s->drift_ofs);
    st += swtd_vcm_cents(vk, st) * 0.01f;   /* (VCM) */
    float hz = 440.0f * powf(2.0f, (st - 69.0f) / 12.0f);
    hz = clampf(hz, 1.0f, sr * 0.45f);
    s->inc0 = s->inc0 < 0 ? hz / sr : s->inc1;
    s->inc1 = hz / sr;
    /* the octave copy for this pitch (made for the output's rate: the voices' doubled one plays it with the same
       headroom, the half-band filter takes away what lies above) */
    float lv = log2f(hz / 40.0f) + 1.0f;
    if (u->sr < 44100.0f) lv += log2f(44100.0f / u->sr);
    lv = clampf(lv, 0, (float)(WT_LEVELS - 1));
    s->lv0 = s->lv1 < 0 ? lv : s->lv1; s->lv1 = lv;
    /* FM: the indexes fall away */
    if (wv->kind == WK_FM) {
        float d = wv->c > 0.01f ? wv->c : 0.01f;
        s->fm1 *= expf(-dt / d); s->fm2 *= expf(-dt / (d * 0.05f + 0.01f));
    }
    /* the TVF, in the cutoff's units (10 a an octave) */
    float units = TPv(u, t, TP_CUTOFF) * 100.0f
                + jc_kf_cut(TPv(u, t, TP_F_KF)) * (note - 60.0f) / 12.0f * 10.0f
                + fe * jc_bip(TPv(u, t, TP_F_ENV)) * 100.0f * vel_scale(jc_bip(TPv(u, t, TP_F_VELO)), vc)
                + c_cut + (u->bright_s - 0.5f) * 50.0f + analog * 1.2f * drift + vk->cutoff * 10.0f
                + (u->mpe && v->ch >= 2 ? v->mslide * 80.0f + v->mpress * 30.0f : 0.0f);   /* (MPE: slide, pressure) */
    for (int k = 0; k < 2; k++) units += lf[k] * (jc_bip(TPv(u, t, TP_LFO(k) + LF_TVF)) + c_fl[k]) * 30.0f;
    float fc = clampf(jc_cutoff_hz(units), 16.0f, fminf(21000.0f, sr * 0.45f));   /* (LO-FI: below its own rate's half) */
    float res = clampf(TPv(u, t, TP_RES) + c_res + vk->reso, 0, 1);
    s->g0 = s->g1 > 0 ? s->g1 : tanf(PI * fc / sr);
    s->g1 = tanf(PI * fc / sr);
    s->k = 1.414f * (1.0f - 0.975f * powf(res, 0.8f));
    /* the TVA */
    float lvl = TPv(u, t, TP_LEVEL);
    float amp = lvl * lvl * jc_tva_level(ae) * vel_scale(jc_bip(TPv(u, t, TP_VELO)), vc) * c_lvl * s->vgain * s->dgain;
    {
        int dir = TPi(u, t, TP_BIAS_DIR);
        float pt = (float)jc_note(TPv(u, t, TP_BIAS_PT)), bl = (float)(TPi(u, t, TP_BIAS_LVL) - 10);
        float d = ((float)v->note - pt) / 12.0f;
        float o = dir == BD_UPPER ? (d > 0 ? d : 0) : dir == BD_LOWER ? (d < 0 ? -d : 0) : fabsf(d);
        if (o > 0 && fabsf(bl) > 0.5f) amp *= powf(10.0f, clampf(bl * 1.5f * o, -60, 12) / 20.0f);
    }
    for (int k = 0; k < 2; k++) {
        float al = lf[k] * (jc_bip(TPv(u, t, TP_LFO(k) + LF_TVA)) + c_al[k]);
        float m = 1.0f + al * 0.9f;
        amp *= m < 0 ? 0 : m;
    }
    float adr = v->adrift + (v->adrift_to - v->adrift) * v->drift_t;   /* (ANALOG FEEL moves the level too) */
    amp *= 1.0f + analog * 0.13f * adr;
    amp *= vk->level;   /* (VCM) */
    /* the pan */
    int pm = TPi(u, t, TP_PAN_MODE), pkf = TPi(u, t, TP_PAN_KF);
    static const float PKF[15] = { -100, -70, -50, -40, -30, -20, -10, 0, 10, 20, 30, 40, 50, 70, 100 };
    float pan = (pm == PM_PAN ? jc_bip(TPv(u, t, TP_PAN)) : s->pan_note)
              + PKF[pkf < 0 ? 0 : pkf > 14 ? 14 : pkf] / 100.0f * ((float)v->note - 64.0f) / 32.0f + jc_bip(u->ps[P_PAN]);
    pan = clampf(pan, -1, 1);
    s->pl = cosf((pan + 1.0f) * PI * 0.25f) * 1.4142f;
    s->pr = sinf((pan + 1.0f) * PI * 0.25f) * 1.4142f;
    s->a0 = s->a1; s->a1 = amp;
    s->meter = amp;
    if (a->noise > 0) {
        float fh = a->hz > 0 ? a->hz : a->ratio * hz;
        s->atk_g = tanf(PI * clampf(fh, 40.0f, sr * 0.4f) / sr);
    }
    if (wv->breath > 0 || wv->kind == WK_NOISE) {
        float bh = wv->kind == WK_NOISE ? hz : 2600.0f;
        if (wv->kind == WK_NOISE && wv->spec == 6) {
            s->wind += dt * 0.15f;
            bh = 300.0f * powf(12.0f, 0.5f + 0.5f * sinf(TWO_PI * s->wind) * sinf(TWO_PI * s->wind * 0.37f + 1.0f));
        }
        s->br_g = tanf(PI * clampf(bh, 30.0f, sr * 0.4f) / sr);
    }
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
static inline float table2(int spec, float lv, float ph)
{
    int k = (int)lv;
    float f = lv - (float)k;
    float y = table_read(jn_table(spec, k), ph);
    if (f > 0.001f && k + 1 < WT_LEVELS) y += (table_read(jn_table(spec, k + 1), ph) - y) * f;
    return y;
}
static inline float wrap1(float p) { return p - floorf(p); }
static inline float blep(float t, float dt)
{
    if (t < dt) { t /= dt; return t + t - t * t - 1.0f; }
    if (t > 1.0f - dt) { t = (t - 1.0f) / dt; return t * t + t + t + 1.0f; }
    return 0.0f;
}
/* a band-pass of noise (the state-variable filter's band output) */
static inline float band(float *c1, float *c2, float g, float k, float x)
{
    float v1 = (*c1 + g * (x - *c2)) / (1 + g * (g + k));          /* (the state-variable form: stable at any g - the
                                                                    * old '- k * c1' made it ring up near the top and turn to NaN) */
    float v2 = *c2 + g * v1;
    *c1 = 2 * v1 - *c1; *c2 = 2 * v2 - *c2;
    return v1;
}

/* USER WAVE: a single cycle as a table at the key's pitch, or a sample at its own rate (C4 as recorded) */
/* USER WAVE: a single cycle as a table at the key's pitch, or a sample at its own rate (C4 as recorded); its loop as
   the file has it or as LOOP says (OFF, FORWARD, PING-PONG, REVERSE between LOOP START and END); HOLD: each value held
   until the next (no smoothing between them - the grit of the old samplers) */
static float user_sample(const jn_user_t *w, tone_t *s, float inc, float lv, float pm, int *wrapped, int mode, float lsf,
                         float lef, int hold)
{
    if (w->cycle) {
        s->ph += inc;
        *wrapped = 0;
        if (s->ph >= 1.0f) { s->ph -= 1.0f; *wrapped = 1; }
        int k = (int)lv; float f = lv - (float)k;
        if (k < 0) { k = 0; f = 0; }
        if (k >= WT_LEVELS - 1) { k = WT_LEVELS - 1; f = 0; }
        float ph = wrap1(s->ph + pm);
        if (hold) { const float *tb = w->tab + (size_t)k * WT_LEN; return tb[(int)(ph * (float)WT_LEN) & (WT_LEN - 1)]; }
        float y = table_read(w->tab + (size_t)k * WT_LEN, ph);
        if (f > 0.001f) y += (table_read(w->tab + (size_t)(k + 1) * WT_LEN, ph) - y) * f;
        return y;
    }
    *wrapped = 0;
    const double len = (double)w->len, step = (double)inc * (double)w->sr / 261.6256;
    double ls, le;
    if (mode == UL_FILE) { ls = w->loop_start; le = w->loop_end > w->loop_start ? w->loop_end : 0; }
    else {
        ls = floor((double)lsf * (len - 1)); le = floor((double)lef * (len - 1));
        if (le < ls) { double t = ls; ls = le; le = t; }
        if (le - ls < 2) le = ls + 2 < len - 1 ? ls + 2 : len - 1;
        if (mode == UL_OFF) le = 0;
    }
    if (s->ufresh) {
        s->ufresh = 0;
        if (mode == UL_REVERSE) { s->upos = le > 0 ? le : len - 1; s->udir = -1; }
    }
    double p = s->upos;
    if (le > 0) {
        if (mode == UL_PINGPONG) {
            if (s->udir > 0 && p >= le) { p = le - (p - le); s->udir = -1; *wrapped = 1; }
            else if (s->udir < 0 && p <= ls) { p = ls + (ls - p); s->udir = 1; *wrapped = 1; }
        } else if (mode == UL_REVERSE) {
            if (p < ls) { p = le - fmod(ls - p, le - ls); *wrapped = 1; }
        } else if (p >= le) { p = ls + fmod(p - ls, le - ls); *wrapped = 1; }
    }
    if (p < 0 || p >= len) return 0.0f;     /* (no loop: once) */
    int i = (int)p; float f = (float)(p - (double)i);
    float y = hold ? w->smp[i] : w->smp[i] + (w->smp[i + 1] - w->smp[i]) * f;
    s->upos = p + step * (double)(s->udir < 0 ? -1 : 1);
    return y;
}

static float wave_sample(tone_t *s, const jn_wave_t *w, float inc, float lv, float pm, int *wrapped, float vsr)
{
    s->ph += inc;
    *wrapped = 0;
    if (s->ph >= 1.0f) { s->ph -= 1.0f; *wrapped = 1; }
    switch (w->kind) {
    case WK_TABLE: {
        float y;
        if (w->voices <= 1) y = table2(w->spec, lv, wrap1(s->ph + pm));
        else {
            /* an ensemble: each voice its own detune and its own slow vibrato - the section, the choir */
            int nv = w->voices > NENS ? NENS : w->voices;
            float cents = w->spread, sum = 0;
            for (int k = 0; k < nv; k++) {
                s->ens_lfo[k] += s->ens_rate[k] / vsr; if (s->ens_lfo[k] >= 1) s->ens_lfo[k] -= 1;
                float det = (k == 0 ? 0.0f : ((float)((k + 1) / 2) / (float)((nv - 1) / 2 + 1)) * ((k & 1) ? 1.0f : -1.0f)
                             + 0.15f * s->ens_det[k]) * cents;
                float vib = 0.0022f * sinf(TWO_PI * s->ens_lfo[k]);
                s->ens_ph[k] += inc * (1.0f + det * 0.000578f + vib); s->ens_ph[k] -= floorf(s->ens_ph[k]);
                sum += table2(w->spec, lv, wrap1(s->ens_ph[k] + pm));
            }
            y = sum / sqrtf((float)nv) * 0.85f;
        }
        if (w->breath > 0) {
            float n = rnd_bi(&s->rng);
            y += band(&s->br1, &s->br2, s->br_g, 1.2f, n) * w->breath * 2.0f;
        }
        return y;
    }
    case WK_ANALOG: {
        float t = s->ph, o;
        if (w->spec == 0) o = 2.0f * t - 1.0f - blep(t, inc);
        else {
            float duty = w->spec == 1 ? 0.5f : 0.25f;
            o = (t < duty ? 1.0f : -1.0f) + blep(t, inc) - blep(wrap1(t + 1.0f - duty), inc);
            o *= 0.8f;
        }
        s->ana_lp += (o - s->ana_lp) * 0.62f;                       /* (the circuit rounds the edge a little) */
        return s->ana_lp;
    }
    case WK_MODAL: {
        float y = 0;
        for (int k = 0; k < s->nmp; k++) {
            float r = inc * s->mr[k];
            if (r >= 0.24f) continue;                                /* (above the voices' band) */
            s->mp[k] += r; s->mp[k] -= floorf(s->mp[k]);
            s->me[k] *= s->md[k];
            y += sinf(TWO_PI * (s->mp[k] + pm)) * s->ma[k] * s->me[k];
        }
        return y * 0.8f * s->mnorm;
    }
    case WK_PLUCK: {
        float len = 1.0f / (inc > 1e-5f ? inc : 1e-5f);
        if (len > KS_MAX - 3) len = KS_MAX - 3;
        float rp = (float)s->ks_w - len;
        while (rp < 0) rp += KS_MAX;
        int i0 = (int)rp;
        float f = rp - (float)i0;
        i0 %= KS_MAX;
        int i1 = (i0 + 1) % KS_MAX;
        float x = s->ks[i0] + (s->ks[i1] - s->ks[i0]) * f;
        s->ks_lp += (x - s->ks_lp) * s->ks_damp;
        s->ks[s->ks_w] = s->ks_lp * s->ks_gl;
        if (++s->ks_w >= KS_MAX) s->ks_w = 0;
        s->ks_hp += (x - s->ks_hp) * 0.002f;
        return (x - s->ks_hp) * w->c;
    }
    case WK_FM: {
        float vv = 0.35f + 0.65f * s->vel;
        if (w->spec == 1) {
            /* the FM tine piano: a 1:1 pair (its index falling slowly), a 1:14 tine (gone in a moment); struck hard, it barks */
            float body = sinf(TWO_PI * (s->ph + pm) + (0.25f + w->b * s->fm1 * vv) * sinf(TWO_PI * s->ph));
            s->ph2 += inc * 14.0f; s->ph2 -= floorf(s->ph2);
            float tine = sinf(TWO_PI * s->ph + 2.6f * s->fm2 * vv * sinf(TWO_PI * s->ph2)) * s->fm2;
            return 0.75f * body + 0.45f * tine * vv;
        }
        s->ph2 += inc * w->a; s->ph2 -= floorf(s->ph2);
        float y = sinf(TWO_PI * (s->ph + pm) + w->b * s->fm1 * vv * sinf(TWO_PI * s->ph2));
        if (w->spec == 2) {                                         /* a bell: a second, inharmonic partial */
            s->ph3 += inc * 2.76f; s->ph3 -= floorf(s->ph3);
            y = 0.7f * y + 0.3f * sinf(TWO_PI * s->ph3) * s->fm2;
        } else if (w->spec == 3) {                                  /* glass: a 1:3 shimmer at the start */
            s->ph3 += inc * 3.0f; s->ph3 -= floorf(s->ph3);
            y = 0.8f * y + 0.25f * sinf(TWO_PI * s->ph + 1.5f * s->fm2 * sinf(TWO_PI * s->ph3));
        }
        return y;
    }
    case WK_NOISE: {
        float n = rnd_bi(&s->rng);
        switch (w->spec) {
        case 0: return n * 0.7f;
        case 1: {
            float *b = s->pk;
            b[0] = 0.99886f * b[0] + n * 0.0555179f; b[1] = 0.99332f * b[1] + n * 0.0750759f;
            b[2] = 0.96900f * b[2] + n * 0.1538520f; b[3] = 0.86650f * b[3] + n * 0.3104856f;
            b[4] = 0.55000f * b[4] + n * 0.5329522f; b[5] = -0.7616f * b[5] - n * 0.0168980f;
            float p = b[0] + b[1] + b[2] + b[3] + b[4] + b[5] + b[6] + n * 0.5362f;
            b[6] = n * 0.115926f;
            return p * 0.18f;
        }
        case 2: return band(&s->br1, &s->br2, s->br_g, w->breath, n) * 0.9f + 0.2f * sinf(TWO_PI * s->ph);
        case 6: return band(&s->br1, &s->br2, s->br_g, w->breath, n) * 1.1f;
        case 7: {                                                   /* metal: square waves at odd ratios, as a cymbal's */
            static const float R[6] = { 1.0f, 1.342f, 1.2312f, 1.6532f, 1.9523f, 2.1523f };
            float y = 0;
            for (int k = 0; k < 6; k++) { s->ens_ph[k] += inc * R[k] * 8.0f; s->ens_ph[k] -= floorf(s->ens_ph[k]); y += s->ens_ph[k] < 0.5f ? 1 : -1; }
            float hp = y - s->os_res1; s->os_res1 = y;
            return hp * 0.15f + n * 0.08f;
        }
        case 3: { s->os_env *= 0.99875f; float hp = n - s->os_res1; s->os_res1 = n;
            return (hp * 0.6f + (s->ph < 0.5f ? 0.4f : -0.4f)) * s->os_env * s->os_env; }
        case 4: { s->os_env *= 0.9996f; s->os_res1 += (n - s->os_res1) * 0.04f;
            return (sinf(TWO_PI * s->ph) * 0.8f + s->os_res1 * 2.0f) * s->os_env * s->os_env; }
        case 5: { s->os_env *= 0.9994f;
            float g = tanf(PI * (inc * 2 < 0.45f ? inc * 2 : 0.45f));
            return band(&s->os_res1, &s->os_res2, g, w->breath, n) * 1.2f * s->os_env; }
        case 8: { s->os_env *= 0.99985f;
            float g = tanf(PI * (inc * 6 < 0.45f ? inc * 6 : 0.45f));
            return band(&s->os_res1, &s->os_res2, g, w->breath, n) * s->os_env * (0.6f + 0.4f * sinf(TWO_PI * s->ph)); }
        default: {                                                  /* a clap: three quick bursts, a tail */
            s->os_env += 1.0f / vsr;
            float t = s->os_env - 1.0f, e = 0;
            for (int k = 0; k < 3; k++) { float d = t - 0.011f * (float)k; if (d >= 0) e += expf(-d / 0.004f); }
            if (t > 0.03f) e += 0.6f * expf(-(t - 0.03f) / 0.09f);
            float g = tanf(PI * 1100.0f / vsr);
            return band(&s->os_res1, &s->os_res2, g, 0.6f, n) * e * 1.4f;
        }
        }
    }
    }
    return 0;
}

/* the TVF: a state-variable filter, its resonance as the JD's: a clean peak that sings, and pushed hard on a loud
 * wave or a chord the digital filter runs out of headroom and breaks up - it bites (the JD-990's resonance clips
 * above about 40 with chords). LPF and HPF a second stage before it (24 dB), BPF one (12 dB). */
static inline float svf(float *c1, float *c2, float g, float k, float x, float *bp)
{
    float a1 = 1.0f / (1.0f + g * (g + k)), a2 = g * a1, a3 = g * a2;
    float v3 = x - *c2;
    float v1 = a1 * *c1 + a2 * v3;
    float v2 = *c2 + a2 * *c1 + a3 * v3;
    *c1 = 2.0f * v1 - *c1;
    *c2 = 2.0f * v2 - *c2;
    *bp = v1;
    return v2;
}
static inline float jd_clip(float x)
{
    float a = fabsf(x);
    if (a < 1.1f) return x;
    /* a round knee: the bite stays, but no hard corner at 1.6 - that corner crackled when a resonant filter was swept */
    float y = 1.1f + 0.5f * tanhf((a - 1.1f) * 2.0f);
    return x < 0 ? -y : y;
}
static inline float tvf(tone_t *s, int mode, float g, float x)
{
    float k = s->k, bp, y;
    x *= s->hr;
    if (mode != FM_BPF) {
        float b1, lp1 = svf(&s->jc1, &s->jc2, g, 1.414f, x, &b1);
        float in2 = mode == FM_LPF ? lp1 : x - 1.414f * b1 - lp1;
        float lp = svf(&s->ic1, &s->ic2, g, k, in2, &bp);
        y = mode == FM_LPF ? lp : in2 - k * bp - lp;
    } else {
        svf(&s->ic1, &s->ic2, g, k, x, &bp);
        y = bp * (k < 0.5f ? 1.0f : k * 2.0f);
    }
    s->ic1 = clampf(s->ic1, -6.0f, 6.0f);
    return jd_clip(y) * s->ihr;
}

static const float FXM_R[8] = { 1.0f, 2.0f, 3.0f, 4.0f, 1.5f, 2.5f, 5.5f, 7.9f };

static void voice_render(jn_t *u, voice_t *v, float *L, float *R, int n)
{
    int st_pair[2] = { Pi(u, P_STRUCT_AB), Pi(u, P_STRUCT_CD) };
    const jn_wave_t *wv[JN_NTONE];
    int mode[JN_NTONE], slave[JN_NTONE], want[JN_NTONE];
    float fxd[JN_NTONE], fxr[JN_NTONE], atk[JN_NTONE];
    int master = u->p[P_SOLO] > 0.5f ? Pi(u, P_SYNC_MASTER) - 1 : -1;
    for (int t = 0; t < JN_NTONE; t++) {
        wv[t] = wave_cur(&v->t[t]); want[t] = wave_index(u, t); mode[t] = TPi(u, t, TP_F_MODE);
        float d = TPv(u, t, TP_FXM_DEPTH);
        fxd[t] = d * d * 0.45f;
        int c = TPi(u, t, TP_FXM_COLOR);
        fxr[t] = FXM_R[c < 0 ? 0 : c > 7 ? 7 : c];
        atk[t] = ATTACKS[wv[t]->attack < NAT ? wv[t]->attack : 0].noise;
        slave[t] = master >= 0 && t != master && TPi(u, t, TP_SYNC);
    }
    float inv = 1.0f / (float)n, vsr = u->vsr;
    float wstep = 1.0f / (0.004f * vsr);                            /* (a new wave: 4 ms down, 4 ms up) */
    for (int i = 0; i < n; i++) {
        float x = (float)i * inv;
        float fade = v->fade;
        if (v->fade_step > 0) { v->fade -= v->fade_step; if (v->fade < 0) v->fade = 0; }
        float w[JN_NTONE] = { 0, 0, 0, 0 };
        int on[JN_NTONE];
        /* the WGs (the sync master first, so its slaves can follow it this very sample) */
        int order[JN_NTONE] = { 0, 1, 2, 3 };
        if (master > 0) { order[0] = master; order[master] = 0; }
        int mwrap = 0;
        float mph = 0, minc = 1;
        for (int q = 0; q < JN_NTONE; q++) {
            int t = order[q];
            tone_t *s = &v->t[t];
            on[t] = s->on && !s->pending;
            if (!on[t]) continue;
            if (want[t] != s->wcur) {
                s->wgain -= wstep;
                if (s->wgain <= 0) {
                    wave_switch(u, v, t, s);
                    wv[t] = wave_cur(s);
                    atk[t] = ATTACKS[wv[t]->attack < NAT ? wv[t]->attack : 0].noise;
                }
            } else if (s->wgain < 1.0f) { s->wgain += wstep; if (s->wgain > 1.0f) s->wgain = 1.0f; }
            float inc = s->inc0 + (s->inc1 - s->inc0) * x;
            if (slave[t] && mwrap) s->ph = minc > 0 ? mph * inc / minc : 0;
            /* FXM: the wave's frequency moved by itself, at its colour's ratio */
            float pm = fxd[t] > 0 ? fxd[t] * (0.6f * s->last + 0.4f * (wrap1(s->ph * fxr[t]) < 0.5f ? 1.0f : -1.0f)) : 0;
            int wr;
            const jn_user_t *uw = u->user[t] && u->p[P_USER_A + t] > 0.5f ? u->user[t] : 0;
            float y = uw ? user_sample(uw, s, inc, s->lv0 + (s->lv1 - s->lv0) * x, pm, &wr, (int)lroundf(u->p[P_ULOOP_A + t]),
                                       u->p[P_ULS_A + t], u->p[P_ULE_A + t], u->p[P_UHOLD] > 0.5f)
                         : wave_sample(s, wv[t], inc, s->lv0 + (s->lv1 - s->lv0) * x, pm, &wr, vsr);
            if (atk[t] > 0 && s->atk_env > 0.0005f) {
                float nz = rnd_bi(&s->rng);
                y += band(&s->atk1, &s->atk2, s->atk_g, 1.0f, nz) * atk[t] * 2.2f * s->atk_env;
            }
            y *= s->wgain;
            s->last = y;
            w[t] = y;
            if (t == master) { mwrap = wr; mph = s->ph; minc = inc; }
        }
        float outL = 0, outR = 0;
        for (int pr = 0; pr < 2; pr++) {
            int ta = pr * 2, tb = ta + 1;
            tone_t *A = &v->t[ta], *B = &v->t[tb];
            float ampA = A->a0 + (A->a1 - A->a0) * x, ampB = B->a0 + (B->a1 - B->a0) * x;
            float gA = A->g0 + (A->g1 - A->g0) * x, gB = B->g0 + (B->g1 - B->g0) * x;
            int st = on[ta] && on[tb] ? st_pair[pr] : ST_TYPE1;      /* (one of the pair off: the other alone) */
            float y;
            switch (st) {
            case ST_TYPE2:                                           /* A + B into both filters, B's TVA */
                y = tvf(B, mode[tb], gB, tvf(A, mode[ta], gA, w[ta] * ampA + w[tb])) * ampB;
                break;
            case ST_TYPE3:                                           /* the ring before the filters */
                y = tvf(B, mode[tb], gB, tvf(A, mode[ta], gA, w[ta] * ampA * w[tb] * 1.6f)) * ampB;
                break;
            case ST_TYPE4:                                           /* the ring and B */
                y = tvf(B, mode[tb], gB, tvf(A, mode[ta], gA, w[ta] * ampA * w[tb] * 1.6f + w[tb])) * ampB * 0.75f;
                break;
            case ST_TYPE5: case ST_TYPE6: {                          /* the ring after the filters */
                float fa = tvf(A, mode[ta], gA, w[ta]) * ampA, fb = tvf(B, mode[tb], gB, w[tb]);
                y = (fa * fb * 1.6f + (st == ST_TYPE6 ? fb : 0)) * ampB;
                break;
            }
            default: {
                if (on[ta]) { float ya = tvf(A, mode[ta], gA, w[ta]) * ampA; outL += ya * A->pl; outR += ya * A->pr; }
                if (on[tb]) { float yb = tvf(B, mode[tb], gB, w[tb]) * ampB; outL += yb * B->pl; outR += yb * B->pr; }
                continue;
            }
            }
            outL += y * B->pl; outR += y * B->pr;                    /* (the pair leaves through B's TVA, B's pan) */
        }
        L[i] += outL * fade;
        R[i] += outR * fade;
    }
}

/* the voices (n samples at the voices' rate) */
static void render_voices(jn_t *u, float *l, float *r, int n)
{
    memset(l, 0, sizeof(float) * (size_t)n);
    memset(r, 0, sizeof(float) * (size_t)n);
    int pos = 0;
    while (pos < n) {
        int m = n - pos < CR ? n - pos : CR;
        float dt = (float)m / u->vsr;
        params_glide(u, dt);
        for (int t = 0; t < JN_NTONE; t++)
            for (int k = 0; k < 2; k++) {
                float rate = jc_lfo(TPv(u, t, TP_LFO(k) + LF_RATE));
                u->lfo_free[t][k] += rate * dt;
                u->lfo_free[t][k] -= floorf(u->lfo_free[t][k]);
            }
        for (int i = 0; i < JN_NVOICE; i++) {
            voice_t *v = &u->v[i];
            if (!v->active) continue;
            float gstep = v->glide_rate * dt;
            if (v->glide < v->glide_to) { v->glide += gstep; if (v->glide > v->glide_to) v->glide = v->glide_to; }
            else if (v->glide > v->glide_to) { v->glide -= gstep; if (v->glide < v->glide_to) v->glide = v->glide_to; }
            v->held += dt;
            v->drift_t += dt * 0.7f;
            if (v->drift_t >= 1.0f) {
                v->drift_t -= 1.0f; v->drift = v->drift_to; v->drift_to = rnd_bi(&v->rng);
                v->adrift = v->adrift_to; v->adrift_to = rnd_bi(&v->rng);
            }
            int any = 0;
            for (int t = 0; t < JN_NTONE; t++)
                if (v->t[t].on) { tone_control(u, v, t, m); any |= v->t[t].on; }
            if (!any) { v->active = 0; continue; }
            voice_render(u, v, l + pos, r + pos, m);
            if (v->fade_step > 0 && v->fade <= 0) {
                int note = v->steal_note;
                v->active = 0; v->fade_step = 0; v->fade = 1;
                for (int t = 0; t < JN_NTONE; t++) v->t[t].on = 0;
                if (note >= 0) voice_begin(u, v, note, v->steal_vel, 1, 1);
            }
        }
        pos += m;
    }
}

/* the effects' parameters, the two FX CTRLs moving theirs */
static void fx_setup(jn_t *u)
{
    fx_params_t *p = &u->fxp;
    float P[JN_NPARAM];
    memcpy(P, u->ps, sizeof P);                                   /* (the sliders as they glide) */
    static const int DST[NFXD] = { P_FX_BAL, P_DS_DRIVE, P_PH_MANUAL, P_PH_RATE, P_PH_DEPTH, P_PH_RES, P_PH_MIX,
                                   P_EH_MIX, P_CH_RATE, P_CH_FB, P_CH_LEVEL, P_DL_FB, P_DL_CLVL, P_RV_TIME, P_RV_LEVEL };
    for (int c = 0; c < 2; c++) {
        int src = Pi(u, c ? P_FXC2_SRC : P_FXC1_SRC), dst = Pi(u, c ? P_FXC2_DST : P_FXC1_DST);
        float a = jc_bip(u->ps[c ? P_FXC2_AMT : P_FXC1_AMT]);
        if (dst < 0 || dst >= NFXD || fabsf(a) < 0.01f) continue;
        int q = DST[dst];
        P[q] = clampf(P[q] + a * ctl_src(u, src), 0, 1);
        if (dst == FXD_DLLVL) { P[P_DL_LLVL] = clampf(P[P_DL_LLVL] + a * ctl_src(u, src), 0, 1); P[P_DL_RLVL] = clampf(P[P_DL_RLVL] + a * ctl_src(u, src), 0, 1); }
    }
#define I(x) ((int)lroundf(P[x]))
    static const float LOWF[2] = { 200, 400 }, HIGHF[2] = { 4000, 8000 }, MQ[5] = { 0.5f, 1, 2, 4, 9 };
    static const float HF[16] = { 500, 630, 800, 1000, 1250, 1600, 2000, 2500, 3150, 4000, 5000, 6300, 8000, 10000, 12500, 16000 };
    p->eq_lowf = LOWF[I(P_EQ_LOWF) & 1]; p->eq_low = jc_db15(P[P_EQ_LOW]);
    { int m = I(P_EQ_MIDF); p->eq_midf = JN_EQMID[m < 0 ? 0 : m >= JN_NEQMID ? JN_NEQMID - 1 : m]; }
    { int q = I(P_EQ_MIDQ); p->eq_midq = MQ[q < 0 ? 0 : q > 4 ? 4 : q]; }
    p->eq_mid = jc_db15(P[P_EQ_MID]);
    p->eq_highf = HIGHF[I(P_EQ_HIGHF) & 1]; p->eq_high = jc_db15(P[P_EQ_HIGH]);
    p->a_seq = I(P_A_SEQ);
    p->ds_on = P[P_DS_ON] > 0.5f; { int t = I(P_DS_TYPE); p->ds_type = t < 0 ? 0 : t > 6 ? 6 : t; }
    p->ds_drive = P[P_DS_DRIVE]; p->ds_level = P[P_DS_LEVEL];
    p->ph_on = P[P_PH_ON] > 0.5f; p->ph_manual = jc_ph_manual(P[P_PH_MANUAL]); p->ph_rate = jc_rate10(P[P_PH_RATE]);
    p->ph_depth = P[P_PH_DEPTH]; p->ph_res = P[P_PH_RES]; p->ph_mix = P[P_PH_MIX];
    p->sp_on = P[P_SP_ON] > 0.5f;
    for (int b = 0; b < 6; b++) p->sp_band[b] = jc_db15(P[P_SP_B1 + b]);
    p->sp_width = I(P_SP_WIDTH);
    p->eh_on = P[P_EH_ON] > 0.5f; p->eh_sens = P[P_EH_SENS]; p->eh_mix = P[P_EH_MIX];
    p->b_seq = I(P_B_SEQ);
    p->ch_on = P[P_CH_ON] > 0.5f; p->ch_rate = jc_rate10(P[P_CH_RATE]); p->ch_depth = P[P_CH_DEPTH];
    p->ch_delay = jc_ch_delay(P[P_CH_DELAY]); p->ch_fb = jc_bip(P[P_CH_FB]) * 0.98f; p->ch_level = P[P_CH_LEVEL];
    p->dl_on = P[P_DL_ON] > 0.5f;
    p->dl_tap[0] = jc_dl_tap(P[P_DL_CTAP]); p->dl_tap[1] = jc_dl_tap(P[P_DL_LTAP]); p->dl_tap[2] = jc_dl_tap(P[P_DL_RTAP]);
    p->dl_lvl[0] = P[P_DL_CLVL]; p->dl_lvl[1] = P[P_DL_LLVL]; p->dl_lvl[2] = P[P_DL_RLVL];
    p->dl_fb = jc_bip(P[P_DL_FB]) * 0.98f;
    p->rv_on = P[P_RV_ON] > 0.5f; { int t = I(P_RV_TYPE); p->rv_type = t < 0 ? 0 : t >= NRV ? NRV - 1 : t; }
    p->rv_pre = jc_rv_pre(P[P_RV_PRE]); p->rv_er = P[P_RV_ER];
    p->rv_time = jc_rv_time(P[P_RV_TIME], p->rv_type >= RV_GATE);
    { int h = I(P_RV_HF); p->rv_hf = h >= 16 ? 0.0f : HF[h < 0 ? 0 : h]; }
    p->rv_level = P[P_RV_LEVEL];
    p->balance = P[P_FX_BAL];
#undef I
}

void jn_render(jn_t *u, float *l, float *r, int n)
{
    u->keyclock += (unsigned)n;
    int done = 0;
    while (done < n) {
        int m = n - done < 512 ? n - done : 512;
        int lofi = (int)lroundf(u->p[P_LOFI]);
        static const float LR[4] = { 0, 32000.0f, 22050.0f, 11025.0f };
        const float full = u->sr * 2.0f;
        if (lofi > 0 && lofi < 4 && LR[lofi] < full) {
            /* LO-FI: the voices worked out at the lower rate (fewer samples: less work), each held until the next - the
               steps and their mirror images are the old samplers' grit */
            const double ratio = (double)LR[lofi] / (double)full;
            int need = (int)floor(u->lf_pos + 2.0 * m * ratio);
            u->vsr = LR[lofi];
            if (need > 0) render_voices(u, u->lb[0], u->lb[1], need);
            u->vsr = full;
            int k = 0;
            for (int i = 0; i < 2 * m; i++) {
                u->lf_pos += ratio;
                while (u->lf_pos >= 1.0 && k < need) { u->lf_pos -= 1.0; u->lf_cur[0] = u->lb[0][k]; u->lf_cur[1] = u->lb[1][k]; k++; }
                u->vb[0][i] = u->lf_cur[0]; u->vb[1][i] = u->lf_cur[1];
            }
        } else render_voices(u, u->vb[0], u->vb[1], 2 * m);
        /* down to the output's rate: the half-band filter, every second sample */
        for (int c = 0; c < 2; c++) {
            float *out = c ? r + done : l + done;
            float *in = u->vb[c], *h = u->hb[c];
            int w = u->hbw;
            for (int i = 0; i < m; i++) {
                for (int k = 0; k < 2; k++) {
                    h[w] = h[w + HB_TAPS] = in[2 * i + k];
                    if (++w >= HB_TAPS) w = 0;
                }
                const float *x = h + w;
                float acc = 0;
                for (int j = 0; j < HB_TAPS; j++) acc += HB[j] * x[j];
                out[i] = acc;
            }
            if (c) u->hbw = w;
        }
        done += m;
    }
    float lv = u->p[P_LEVEL];
    float g = 0.32f * lv * lv * 1.5625f * 0.7f, g0 = u->g_last >= 0 ? u->g_last : g, inv = n > 0 ? 1.0f / (float)n : 0;
    for (int i = 0; i < n; i++) { float gi = g0 + (g - g0) * (float)(i + 1) * inv; l[i] *= gi; r[i] *= gi; }
    u->g_last = g;
    fx_setup(u);
    fx_process(u->fx, &u->fxp, l, r, n);
    float vol = u->p[P_VOLUME];
    float out = vol * vol * 1.8f, pk = 0, o0 = u->out_last >= 0 ? u->out_last : out;
    for (int i = 0; i < n; i++) {
        float oi = o0 + (out - o0) * (float)(i + 1) * inv;
        l[i] *= oi; r[i] *= oi;
        float a = fabsf(l[i]) > fabsf(r[i]) ? fabsf(l[i]) : fabsf(r[i]);
        if (a > pk) pk = a;
    }
    u->level = pk > u->level ? pk : u->level * 0.9f;
    u->out_last = out;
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

/* the same note again before its end (a DAW's next chord sharing a note, its note-on before the old note-off): the key
   counts twice, and the old note-off does not cut the new note (in the arpeggio or a voice) */
void jn_note_on(jn_t *u, int note, float vel)
{
    if (vel <= 0.0f) { jn_note_off(u, note); return; }
    if (note < 0 || note > 127) { jn_note_on_k(u, note, vel); return; }
    int k_ = (note);
    if (u->kcount[k_] > 0) u->kagain[k_] = u->keyclock;
    if (u->kcount[k_] < 255) u->kcount[k_]++;
    jn_note_on_k(u, note, vel);
}
void jn_note_off(jn_t *u, int note)
{
    if (note < 0 || note > 127) { jn_note_off_k(u, note); return; }
    int k_ = (note);
    if (u->kcount[k_] > 1 && u->keyclock - u->kagain[k_] < 1024u) { u->kcount[k_]--; return; }
    u->kcount[k_] = 0;
    jn_note_off_k(u, note);
}

jn_user_t *jn_user_set(jn_t *u, int tone, jn_user_t *w)
{
    if (tone < 0 || tone >= JN_NTONE) return w;
    jn_user_t *old = u->user[tone];
    u->user[tone] = w;
    return old;
}

/* ------------------------------------------------------------------------------------ MPE --- */
void jn_mpe(jn_t *u, int on) { u->mpe = on ? 1 : 0; }
void jn_note_on_ch(jn_t *u, int note, float vel, int ch)
{
    u->note_ch = ch >= 0 && ch <= 16 ? ch : 0;
    jn_note_on(u, note, vel);
    u->note_ch = 0;                      /* (what the arp starts later is nobody's channel) */
}
void jn_bend_ch(jn_t *u, float x, int ch)
{
    if (!u->mpe || ch < 2 || ch > 16) { jn_bend(u, x); return; }
    u->ch_bend[ch] = x < -1 ? -1 : x > 1 ? 1 : x;
    for (int k = 0; k < JN_NVOICE; k++) if (u->v[k].ch == ch) u->v[k].mbend = u->ch_bend[ch];
}
void jn_pressure_ch(jn_t *u, float x, int ch)
{
    if (!u->mpe || ch < 2 || ch > 16) { jn_pressure(u, x); return; }
    u->ch_press[ch] = x < 0 ? 0 : x > 1 ? 1 : x;
    for (int k = 0; k < JN_NVOICE; k++) if (u->v[k].ch == ch) u->v[k].mpress = u->ch_press[ch];
}
void jn_slide(jn_t *u, int ch, float x)
{
    if (!u->mpe || ch < 2 || ch > 16) return;
    u->ch_slide[ch] = (x < 0 ? 0 : x > 1 ? 1 : x) - 0.5f;
    for (int k = 0; k < JN_NVOICE; k++) if (u->v[k].ch == ch) u->v[k].mslide = u->ch_slide[ch];
}

/* VCM: 0..1 (0: every voice alike, as before) */
void jn_vcm(jn_t *u, float amount)
{
    if (amount < 0) amount = 0; else if (amount > 1) amount = 1;
    if (amount == u->vcm_amt) return;
    u->vcm_amt = amount;
    swtd_vcm_make(u->vcm, JN_NVOICE, JN_NTONE, swtd_vcm_seed("jein"), amount);
}
