/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (JD-NEIN) */
/* JD-NEIN: a 24-voice linear synthesizer after the Roland JD-990 "Super JD".
 *
 *   a patch     four tones A, B, C, D, each its own synth, layered (each a key range of its own); the pairs A&B and
 *               C&D joined by their STRUCTURE (MIX, SYNC, RING, SYNC+RING, X-MOD)
 *   WG          the wave generator: 33 waves (the classic analogue shapes, the JD's synthesized and "sampled" timbres,
 *               noises and one-shot attacks), COARSE +-48, FINE, RANDOM PITCH, KEY FOLLOW, the bender, LFO 1 / LFO 2,
 *               the pitch envelope (L0 T1 L1 T2 T3 L3 and its velocity)
 *   TVF         LPF / BPF / HPF (12 dB, resonant), CUTOFF, RESONANCE, KEY FOLLOW, an LFO, the TVF envelope
 *               (T1 L1 T2 L2 T3 SUS T4 L4, its depth, velocity and time key follow)
 *   TVA         LEVEL, VELOCITY, BIAS, PAN and PAN KEY FOLLOW, an LFO, the TVA envelope (T1 L1 T2 L2 T3 SUS T4)
 *   LFO 1, 2    per tone: TRI, SAW, SQU, S/H, RND; RATE, DELAY, FADE, OFFSET, KEY TRIGGER
 *   control     two slots per tone: MOD WHEEL, AFTERTOUCH, EXPRESSION, VELOCITY to eight destinations
 *   common      LEVEL, PAN, OCTAVE, POLY / SOLO (legato), PORTAMENTO, the bender's ranges, AFTERTOUCH BEND, ANALOG
 *               FEEL, a three-band EQ
 *   EFX A       DISTORTION (seven types), PHASER, SPECTRUM (eight bands), ENHANCER in one of eight orders
 *   EFX B       CHORUS, DELAY (three taps), REVERB (ten types)
 *
 * One jn_t is one instance: no globals but the wave tables (built once, only read). Parameters are floats in their
 * own units (a slider 0..1, a choice its index). All calls from one thread (the audio thread). */
#pragma once
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* ---------------------------------------------------------------------- a tone's parameters --- */
enum {
    TP_ON,
    /* WG */
    TP_WAVE, TP_COARSE, TP_FINE, TP_RANDOM, TP_PKF, TP_BENDER, TP_P_LFO1, TP_P_LFO2,
    /* the pitch envelope */
    TP_PE_DEPTH, TP_PE_VELO, TP_PE_L0, TP_PE_T1, TP_PE_L1, TP_PE_T2, TP_PE_T3, TP_PE_L3,
    /* TVF */
    TP_F_MODE, TP_CUTOFF, TP_RES, TP_F_KF, TP_F_LFOSEL, TP_F_LFO, TP_F_ENV, TP_F_VELO,
    /* the TVF envelope */
    TP_FE_T1, TP_FE_L1, TP_FE_T2, TP_FE_L2, TP_FE_T3, TP_FE_SUS, TP_FE_T4, TP_FE_L4, TP_FE_TKF,
    /* TVA */
    TP_LEVEL, TP_VELO, TP_BIAS_DIR, TP_BIAS_PT, TP_BIAS_LVL, TP_PAN, TP_PAN_KF, TP_A_LFOSEL, TP_A_LFO,
    /* the TVA envelope */
    TP_AE_T1, TP_AE_L1, TP_AE_T2, TP_AE_L2, TP_AE_T3, TP_AE_SUS, TP_AE_T4, TP_AE_TKF,
    /* LFO 1, LFO 2 */
    TP_L1_WAVE, TP_L1_RATE, TP_L1_DELAY, TP_L1_FADE, TP_L1_OFS, TP_L1_KEY,
    TP_L2_WAVE, TP_L2_RATE, TP_L2_DELAY, TP_L2_FADE, TP_L2_OFS, TP_L2_KEY,
    /* control: two slots of source, destination, amount */
    TP_C1_SRC, TP_C1_DST, TP_C1_AMT, TP_C2_SRC, TP_C2_DST, TP_C2_AMT,
    /* the key range */
    TP_KEY_LO, TP_KEY_HI,
    TP_COUNT
};
#define JN_NTONE 4
#define TP(t, p) ((t) * TP_COUNT + (p))          /* tone t's parameter p (tone A: 0) */

enum {
    P_TONES = 0,
    /* common */
    P_LEVEL = JN_NTONE * TP_COUNT, P_PAN, P_OCTAVE, P_KEYMODE, P_LEGATO, P_PORTA, P_PORTA_TIME, P_BEND_DN, P_BEND_UP,
    P_AT_BEND, P_ANALOG, P_STRUCT_AB, P_STRUCT_CD,
    P_EQ_LOWF, P_EQ_LOW, P_EQ_MIDF, P_EQ_MIDQ, P_EQ_MID, P_EQ_HIGHF, P_EQ_HIGH,
    /* EFX A */
    P_A_SEQ,
    P_DS_ON, P_DS_TYPE, P_DS_DRIVE, P_DS_LEVEL,
    P_PH_ON, P_PH_MANUAL, P_PH_RATE, P_PH_DEPTH, P_PH_RES, P_PH_MIX,
    P_SP_ON, P_SP_B1, P_SP_B2, P_SP_B3, P_SP_B4, P_SP_B5, P_SP_B6, P_SP_B7, P_SP_B8, P_SP_WIDTH,
    P_EH_ON, P_EH_SENS, P_EH_MIX,
    /* EFX B */
    P_CH_ON, P_CH_RATE, P_CH_DEPTH, P_CH_DELAY, P_CH_FB, P_CH_LEVEL,
    P_DL_ON, P_DL_MID, P_DL_LEFT, P_DL_RIGHT, P_DL_FB, P_DL_LEVEL,
    P_RV_ON, P_RV_TYPE, P_RV_PRE, P_RV_ER, P_RV_TIME, P_RV_HF, P_RV_LEVEL,
    /* the module */
    P_TUNE, P_VOLUME, P_EDIT_TONE,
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
void jn_value_text(int p, float v, char *out, int len);   /* the value as the display shows it: "2.45 kHz" */
const char *jn_param_label(int p);       /* the name without the tone ("TVF CUTOFF") */
int jn_param_tone(int p);                /* 0..3 for a tone's, -1 common */

/* the choices */
enum {
    WV_SAW, WV_SQUARE, WV_PULSE25, WV_PULSE12, WV_TRIANGLE, WV_SINE, WV_SYNSAW, WV_FATSAW, WV_FEEDBACK,
    WV_SPECTRUM1, WV_SPECTRUM2, WV_SPECTRUM3, WV_WIRESTR, WV_SYNBASS, WV_ORGAN, WV_ORGAN2, WV_EPIANO, WV_CLAV,
    WV_BELL, WV_METAL, WV_GLASS, WV_AAH, WV_OOH, WV_BRASS, WV_STRINGS, WV_DIGI1, WV_DIGI2,
    WV_NOISE, WV_PINK, WV_BREATH, WV_PICK, WV_HAMMER, WV_CHIFF,
    NWAVE
};
#define JN_NTABLE WV_NOISE                    /* the waves read from a table (the rest are made as they play) */
enum { FM_LPF, FM_BPF, FM_HPF };
enum { LS_LFO1, LS_LFO2 };
enum { BD_LOWER, BD_UPPER, BD_BOTH };
enum { LW_TRI, LW_SAW, LW_SQU, LW_SH, LW_RND };
enum { LO_PLUS, LO_ZERO, LO_MINUS };
enum { CS_OFF, CS_MOD, CS_AFTER, CS_EXP, CS_VELO };
enum { CD_PITCH, CD_CUTOFF, CD_RES, CD_LEVEL, CD_PLFO1, CD_PLFO2, CD_FLFO, CD_ALFO };
enum { KM_POLY, KM_SOLO };
enum { ST_MIX, ST_SYNC, ST_RING, ST_SYNCRING, ST_XMOD };
enum { DS_MELLOW, DS_OVER, DS_CRY, DS_MDIST, DS_LIGHT, DS_FAT, DS_FUZZ };
enum { RV_ROOM1, RV_ROOM2, RV_HALL1, RV_HALL2, RV_HALL3, RV_HALL4, RV_GATE, RV_REVERSE, RV_FLY1, RV_FLY2, NRV };
#define JN_NSEQ 8                             /* EFX A's orders (fx.c) */
#define JN_NPKF 16                            /* the key follow steps */
extern const float JN_KF[JN_NPKF];           /* -100 .. +200 %, as the JD's */

/* -------------------------------------------------------------------------------- the engine --- */
typedef struct jn jn_t;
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
void jn_brightness(jn_t *u, float v);            /* CC 74, 0..1: moves every tone's cutoff around its slider (0.5: none) */
void jn_all_off(jn_t *u);
void jn_render(jn_t *u, float *l, float *r, int n);

/* for the panel */
#define JN_NVOICE 24
int jn_active(const jn_t *u);                    /* the voices sounding */
float jn_tone_level(const jn_t *u, int tone);    /* a tone's level now (its newest voice's TVA), a meter */
float jn_level(const jn_t *u);                   /* the output level */

/* the wave tables (waves.c): one cycle, 2048 points, a band-limited copy per octave */
#define WT_LEN 2048
#define WT_LEVELS 11
void jn_waves_build(void);
const float *jn_wave(int wave, int level);
int jn_wave_level(float hz, float sr);           /* the copy for a fundamental of hz */

#ifdef __cplusplus
}
#endif
