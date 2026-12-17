/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (JD-NEIN) */
/* JD-NEIN: a 24-voice synthesizer after the Roland JD-990 "Super JD", built to its owner's manual (Reference, 1993):
 *
 *   a patch     four tones A, B, C, D, each its own synth with its key range and velocity range; the pairs A&B and C&D
 *               joined by their STRUCTURE (TYPE 1: apart; 2: the filters doubled; 3, 4: the ring modulator before the
 *               doubled filters; 5, 6: after the filters)
 *   WG          the wave (after the JD's own list: analogue shapes, processed voices, keys, mallets, bells, plucked
 *               strings, winds, noises, one-shot attacks - every one made from spectra, partials and models, no
 *               samples), FXM COLOR / DEPTH, SYNC SLAVE, TONE DELAY (NORMAL, HOLD, K-OFF N, K-OFF D, PLAYMATE),
 *               PITCH COARSE / FINE / RANDOM / KEY FOLLOW, the pitch envelope (L0 T1 L1 T2 Ls T3 L3, its depth
 *               -12..+12, velocity, time velocity, time key follow), the bender
 *   TVF         LPF / BPF / HPF with resonance (it bites, and pushed hard it overdrives), CUTOFF, KEY FOLLOW, the TVF
 *               envelope (T1 L1 T2 L2 T3 Ls T4 L4, depth, velocity, time velocity, time key follow)
 *   TVA         LEVEL, PAN (or RND, ALT-L, ALT-R), PAN KEY FOLLOW, BIAS, the TVA envelope (T1 L1 T2 L2 T3 Ls T4,
 *               velocity, time velocity, time key follow)
 *   LFO 1, 2    TRI, SIN, SAW, SQU, TRP, S&H, RND, CHS; RATE, DELAY, FADE, OFFSET, KEY TRIG; each its depths into
 *               pitch, TVF and TVA
 *   control     VELOCITY CURVE 1-7, HOLD; two control sources (common: MOD, AFTER, EXP, BREATH, P.BEND, FOOT), each to
 *               four destinations with their depths (PITCH, CUTOFF, RES, LEVEL, the LFOs' depths and rates)
 *   common      LEVEL, PAN, ANALOG FEEL, VOICE PRIORITY, BEND RANGE, PORTAMENTO (NORMAL / LEGATO, TIME / RATE), SOLO
 *               (LEGATO, SYNC MASTER), OCTAVE, EQ (low, mid, high)
 *   effects     GROUP A (DISTORTION, PHASER, SPECTRUM, ENHANCER, any order, each on or off), GROUP B (CHORUS, DELAY,
 *               REVERB, any order), BALANCE (dry/FX A : FX B), two effect controls
 *
 * The voices run at twice the sample rate, then a steep half-band filter brings them down; at the end an output
 * stage after the JD's converters. One jn_t is one instance; all calls from one thread (the audio thread). */
#pragma once
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* ---------------------------------------------------------------------- a tone's parameters --- */
enum {
    TP_ON,
    /* WG / Wave */
    TP_WAVE, TP_FXM_COLOR, TP_FXM_DEPTH, TP_SYNC, TP_TD_MODE, TP_TD_TIME,
    /* WG / Pitch */
    TP_COARSE, TP_FINE, TP_RANDOM, TP_PKF, TP_PE_DEPTH, TP_BENDER, TP_PE_VELO, TP_PE_TVELO, TP_PE_TKF,
    /* WG / P-Env */
    TP_PE_T1, TP_PE_T2, TP_PE_T3, TP_PE_L0, TP_PE_L1, TP_PE_LS, TP_PE_L3,
    /* TVF */
    TP_F_MODE, TP_CUTOFF, TP_RES, TP_F_KF, TP_F_ENV, TP_F_VELO, TP_F_TVELO, TP_F_TKF,
    TP_FE_T1, TP_FE_T2, TP_FE_T3, TP_FE_T4, TP_FE_L1, TP_FE_L2, TP_FE_LS, TP_FE_L4,
    /* TVA */
    TP_LEVEL, TP_PAN, TP_PAN_MODE, TP_PAN_KF, TP_VELO, TP_A_TVELO, TP_A_TKF,
    TP_BIAS_DIR, TP_BIAS_PT, TP_BIAS_LVL,
    TP_AE_T1, TP_AE_T2, TP_AE_T3, TP_AE_T4, TP_AE_L1, TP_AE_L2, TP_AE_LS,
    /* LFO & CTL */
    TP_VCURVE, TP_HOLD,
    TP_L1_WAVE, TP_L1_RATE, TP_L1_DELAY, TP_L1_FADE, TP_L1_OFS, TP_L1_KEY, TP_L1_PITCH, TP_L1_TVF, TP_L1_TVA,
    TP_L2_WAVE, TP_L2_RATE, TP_L2_DELAY, TP_L2_FADE, TP_L2_OFS, TP_L2_KEY, TP_L2_PITCH, TP_L2_TVF, TP_L2_TVA,
    TP_C1_D1, TP_C1_A1, TP_C1_D2, TP_C1_A2, TP_C1_D3, TP_C1_A3, TP_C1_D4, TP_C1_A4,
    TP_C2_D1, TP_C2_A1, TP_C2_D2, TP_C2_A2, TP_C2_D3, TP_C2_A3, TP_C2_D4, TP_C2_A4,
    /* key range, velocity range */
    TP_KEY_LO, TP_KEY_HI, TP_VR_MODE, TP_VR_POINT, TP_VR_FADE,
    TP_COUNT
};
#define JN_NTONE 4
#define TP(t, p) ((t) * TP_COUNT + (p))          /* tone t's parameter p (tone A: 0) */
#define TP_LFO(k) ((k) ? TP_L2_WAVE : TP_L1_WAVE) /* (an LFO's first parameter; the rest follow in the order above) */
enum { LF_WAVE, LF_RATE, LF_DELAY, LF_FADE, LF_OFS, LF_KEY, LF_PITCH, LF_TVF, LF_TVA };

enum {
    P_TONES = 0,
    /* common: general */
    P_LEVEL = JN_NTONE * TP_COUNT, P_PAN, P_ANALOG, P_PRIORITY, P_BEND_DN, P_BEND_UP, P_CSRC1, P_CSRC2,
    /* key FX */
    P_PORTA, P_PORTA_MODE, P_PORTA_TYPE, P_PORTA_TIME, P_SOLO, P_LEGATO, P_SYNC_MASTER,
    /* structure, octave */
    P_STRUCT_AB, P_STRUCT_CD, P_OCTAVE,
    /* EQ */
    P_EQ_LOWF, P_EQ_LOW, P_EQ_MIDF, P_EQ_MIDQ, P_EQ_MID, P_EQ_HIGHF, P_EQ_HIGH,
    /* effects: balance, control */
    P_FX_BAL, P_FXC1_SRC, P_FXC1_DST, P_FXC1_AMT, P_FXC2_SRC, P_FXC2_DST, P_FXC2_AMT,
    /* group A */
    P_A_SEQ, P_DS_ON, P_PH_ON, P_SP_ON, P_EH_ON,
    P_DS_TYPE, P_DS_DRIVE, P_DS_LEVEL,
    P_PH_MANUAL, P_PH_RATE, P_PH_DEPTH, P_PH_RES, P_PH_MIX,
    P_SP_B1, P_SP_B2, P_SP_B3, P_SP_B4, P_SP_B5, P_SP_B6, P_SP_WIDTH,
    P_EH_SENS, P_EH_MIX,
    /* group B */
    P_B_SEQ, P_CH_ON, P_DL_ON, P_RV_ON,
    P_CH_RATE, P_CH_DEPTH, P_CH_DELAY, P_CH_FB, P_CH_LEVEL,
    P_DL_CTAP, P_DL_CLVL, P_DL_LTAP, P_DL_LLVL, P_DL_RTAP, P_DL_RLVL, P_DL_FB,
    P_RV_TYPE, P_RV_PRE, P_RV_ER, P_RV_HF, P_RV_TIME, P_RV_LEVEL,
    /* the module */
    P_TUNE, P_VOLUME, P_EDIT_TONE,
    /* USER WAVE: each tone may play a wave of the user's own (a WAV or AIFF) instead of its WAVEFORM - added later,
       at the end, so the older parameters keep their order */
    P_USER_A, P_USER_B, P_USER_C, P_USER_D,
    P_LOFI, P_UHOLD,                         /* the voices' rate (OFF, 32k, 22k, 11k); a USER WAVE read without smoothing */
    P_ULOOP_A, P_ULOOP_B, P_ULOOP_C, P_ULOOP_D,   /* a USER WAVE sample's loop: FILE, OFF, FORWARD, PING-PONG, REVERSE */
    P_ULS_A, P_ULS_B, P_ULS_C, P_ULS_D,       /* its loop start, end (0 .. 1 of the sample) */
    P_ULE_A, P_ULE_B, P_ULE_C, P_ULE_D,
    JN_NPARAM
};
#define P_COMMON P_LEVEL

enum { PK_SLIDER, PK_BIPOLAR, PK_CHOICE, PK_SWITCH };
typedef struct {
    const char *name;                    /* "A TVF CUTOFF" */
    uint8_t kind;
    uint8_t count;                       /* PK_CHOICE: the choices */
    float def;                           /* the default (INIT) */
    const char *const *choice;           /* PK_CHOICE: their names */
} jn_param_t;
extern const jn_param_t JN_TONE_PARAMS[TP_COUNT];
extern const jn_param_t JN_COMMON_PARAMS[JN_NPARAM - P_COMMON];
const jn_param_t *jn_param_info(int p);
float jn_param_max(int p);               /* 1 for a slider or a switch, count - 1 for a choice */
void jn_value_text(int p, float v, char *out, int len);   /* the value as the JD's display shows it */
const char *jn_param_label(int p);       /* the name without the tone ("TVF CUTOFF") */
int jn_param_tone(int p);                /* 0..3 for a tone's, -1 common */

/* the choices */
enum { FM_LPF, FM_BPF, FM_HPF };
enum { TD_NORMAL, TD_HOLD, TD_KOFFN, TD_KOFFD, TD_PLAYMATE };
enum { PM_PAN, PM_RND, PM_ALTL, PM_ALTR };
enum { BD_LOWER, BD_UPPER, BD_BOTH };
enum { LW_TRI, LW_SIN, LW_SAW, LW_SQU, LW_TRP, LW_SH, LW_RND, LW_CHS };
enum { LO_MINUS, LO_ZERO, LO_PLUS };
enum { CS_MOD, CS_AFTER, CS_EXP, CS_BREATH, CS_PBEND, CS_FOOT };
enum { CD_OFF, CD_PITCH, CD_CUTOFF, CD_RES, CD_LEVEL, CD_PLFO1, CD_PLFO2, CD_FLFO1, CD_FLFO2, CD_ALFO1, CD_ALFO2,
       CD_LFO1R, CD_LFO2R, NCD };
enum { VR_ALL, VR_LOW, VR_HIGH };
enum { VP_LAST, VP_LOUDEST };
enum { ST_TYPE1, ST_TYPE2, ST_TYPE3, ST_TYPE4, ST_TYPE5, ST_TYPE6 };
enum { DS_MELLOW, DS_OVER, DS_CRY, DS_MDIST, DS_LIGHT, DS_FAT, DS_FUZZ };
enum { RV_ROOM1, RV_ROOM2, RV_HALL1, RV_HALL2, RV_HALL3, RV_HALL4, RV_GATE, RV_REVERSE, RV_FLY1, RV_FLY2, NRV };
enum { FXD_BAL, FXD_DSDRV, FXD_PHMAN, FXD_PHRAT, FXD_PHDPT, FXD_PHRES, FXD_PHMIX, FXD_ENMIX, FXD_CHRAT, FXD_CHFDB,
       FXD_CHLVL, FXD_DLFDB, FXD_DLLVL, FXD_RVTIM, FXD_RVLVL, NFXD };
#define JN_NASEQ 24                           /* group A's orders (all of them) */
extern const uint8_t JN_ASEQ[JN_NASEQ][4];
#define JN_NBSEQ 6
#define JN_NPKF 17                            /* the pitch key follow steps, as the JD's */
extern const float JN_PKF[JN_NPKF];
#define JN_NEQMID 17
extern const float JN_EQMID[JN_NEQMID];

/* --------------------------------------------------------------------------------- the waves --- */
/* each wave a recipe (waves.c): a band-limited table built from a spectrum (with formants that stay put, an
   ensemble of detuned voices, breath under it, an attack), a set of decaying partials (mallets, bells, cans), a
   plucked string, an FM pair, a band of noise, or an analogue oscillator */
enum { WK_TABLE, WK_MODAL, WK_PLUCK, WK_FM, WK_NOISE, WK_ANALOG };
/* the attacks a sample would carry */
enum { AT_NONE, AT_BOW, AT_VOICE, AT_HAMMER, AT_TINE, AT_CLICK, AT_BLAT, AT_PICK, AT_CHIFF, AT_REED, AT_STRIKE, NAT };
typedef struct { float r, a, d; } jn_partial_t;       /* MODAL: a partial's ratio, level, decay (s) */
const jn_partial_t *jn_partials(int set, int *n);
typedef struct {
    const char *name, *remark;
    uint8_t kind;
    uint8_t spec;                        /* TABLE: the spectrum; MODAL: the partials; NOISE: the noise's kind */
    uint8_t voices;                      /* TABLE: how many (1: one; 3, 5, 7: an ensemble) */
    uint8_t attack;                      /* the attack (bow, breath, hammer, blat, pick, chiff, key click ..) */
    float spread;                        /* TABLE: the ensemble's detune (cents) */
    float breath;                        /* TABLE: breath under the tone; NOISE: its band's Q */
    float a, b, c;                       /* MODAL: decay; PLUCK: brightness, decay, body; FM: ratio, index, decay */
    uint8_t oneshot;                     /* the wave ends by itself (an attack, a pluck, a hit) */
} jn_wave_t;
extern const jn_wave_t JN_WAVES[];
extern const int JN_NWAVE;

#define WT_LEN 2048
#define WT_LEVELS 11
void jn_waves_build(void);
const float *jn_table(int spec, int level);

/* the user's own waves: a single cycle (up to 4096 samples: one period, played as a band-limited table at the key's
   pitch) or a sample (longer: played from its start at its own rate, C4 = as recorded; looped between loop_start and
   loop_end when they are set, else once). Built off the audio thread (jn_user_new), handed to a tone with
   jn_user_set (the old one returned, for the caller to free). */
enum { UL_FILE, UL_OFF, UL_FWD, UL_PINGPONG, UL_REVERSE };
enum { LF_OFF, LF_32K, LF_22K, LF_11K };
typedef struct jn_user {
    int cycle;                           /* 1: a single cycle (tab), 0: a sample (smp) */
    float *tab;                          /* [WT_LEVELS][WT_LEN] band-limited, as the built-in tables */
    float *smp;                          /* the sample (+2 guard samples) */
    int len, loop_start, loop_end;       /* (loop_end <= loop_start: no loop) */
    float sr;
} jn_user_t;
jn_user_t *jn_user_new(const float *data, int len, float sample_rate, int loop_start, int loop_end);
void jn_user_free(jn_user_t *w);
int jn_user_is_cycle(const jn_user_t *w);

/* -------------------------------------------------------------------------------- the engine --- */
typedef struct jn jn_t;
jn_user_t *jn_user_set(jn_t *u, int tone, jn_user_t *w);   /* (USER WAVE: at a block's start; returns the old one) */
jn_t *jn_new(float sample_rate);
void jn_free(jn_t *u);
void jn_set_rate(jn_t *u, float sample_rate);   /* (silences) */
void jn_param(jn_t *u, int p, float v);
float jn_get(const jn_t *u, int p);

void jn_note_on(jn_t *u, int note, float vel);   /* a MIDI note, vel 0..1 */
void jn_note_off(jn_t *u, int note);
void jn_sustain(jn_t *u, int on);
void jn_bend(jn_t *u, float v);                  /* -1..1 */
void jn_modwheel(jn_t *u, float v);              /* 0..1 */
void jn_pressure(jn_t *u, float v);              /* 0..1 */
void jn_expression(jn_t *u, float v);            /* CC 11, 0..1 */
void jn_breath(jn_t *u, float v);                /* CC 2 */
void jn_foot(jn_t *u, float v);                  /* CC 4 */
void jn_brightness(jn_t *u, float v);            /* CC 74, 0..1: moves every tone's cutoff around its slider (0.5: none) */
void jn_vcm(jn_t *u, float amount);              /* VCM, 0..1: each voice its own small, fixed character (0: off) */
void jn_all_off(jn_t *u);
void jn_render(jn_t *u, float *l, float *r, int n);

/* for the panel */
#define JN_NVOICE 24
int jn_active(const jn_t *u);
float jn_tone_level(const jn_t *u, int tone);
float jn_level(const jn_t *u);


/* MPE: with it on, channels 2..16 are the notes' own - a note's bend (48 semitones), pressure and slide (CC 74) come
   on its channel; channel 1 stays for everything */
void jn_mpe(jn_t *u, int on);
void jn_note_on_ch(jn_t *u, int note, float vel, int ch);   /* ch: 1..16 (0: none) */
void jn_bend_ch(jn_t *u, float v, int ch);
void jn_pressure_ch(jn_t *u, float v, int ch);
void jn_slide(jn_t *u, int ch, float v);

#ifdef __cplusplus
}
#endif
