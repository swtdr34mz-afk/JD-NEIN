/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (JD-NEIN) */
/* The parameters: names, kinds and defaults (the INIT patch: tone A alone, a saw, the TVF open, the TVA an organ-like
 * gate, the effects off but the chorus and the reverb a little). Tables only; the functions are in params.c. */
#include "jdn.h"

const float JN_KF[JN_NPKF] = { -100, -50, -20, -10, -5, 0, 10, 20, 30, 40, 50, 70, 100, 120, 150, 200 };

static const char *const C_WAVE[] = {
    "SAW", "SQUARE", "PULSE 25", "PULSE 12", "TRIANGLE", "SINE", "SYN SAW", "FAT SAW", "FEEDBACK",
    "SPECTRUM 1", "SPECTRUM 2", "SPECTRUM 3", "WIRE STR", "SYN BASS", "ORGAN", "ORGAN 2", "E.PIANO", "CLAV",
    "BELL", "METAL", "GLASS", "AAH", "OOH", "BRASS", "STRINGS", "DIGI 1", "DIGI 2",
    "NOISE", "PINK NOISE", "BREATH", "PICK", "HAMMER", "CHIFF" };
static const char *const C_KF[] = { "-100", "-50", "-20", "-10", "-5", "0", "+10", "+20", "+30", "+40", "+50", "+70",
                                    "+100", "+120", "+150", "+200" };
static const char *const C_FMODE[] = { "LPF", "BPF", "HPF" };
static const char *const C_LSEL[] = { "LFO 1", "LFO 2" };
static const char *const C_BDIR[] = { "LOWER", "UPPER", "LOWER&UPPER" };
static const char *const C_LWAVE[] = { "TRI", "SAW", "SQU", "S/H", "RND" };
static const char *const C_LOFS[] = { "+", "0", "-" };
static const char *const C_CSRC[] = { "OFF", "MOD WHEEL", "AFTERTOUCH", "EXPRESSION", "VELOCITY" };
static const char *const C_CDST[] = { "PITCH", "CUTOFF", "RESONANCE", "LEVEL", "PITCH LFO 1", "PITCH LFO 2", "TVF LFO", "TVA LFO" };
static const char *const C_OCT[] = { "-2", "-1", "0", "+1", "+2" };
static const char *const C_KEYM[] = { "POLY", "SOLO" };
static const char *const C_BDN[] = { "0", "-1", "-2", "-3", "-4", "-5", "-7", "-12", "-24", "-36", "-48" };
static const char *const C_BUP[] = { "0", "+1", "+2", "+3", "+4", "+5", "+7", "+12" };
static const char *const C_STRUCT[] = { "MIX", "SYNC", "RING", "SYNC+RING", "X-MOD" };
static const char *const C_EQLF[] = { "200 Hz", "400 Hz" };
static const char *const C_EQQ[] = { "0.5", "1.0", "2.0", "4.0", "8.0" };
static const char *const C_EQHF[] = { "4 kHz", "8 kHz" };
static const char *const C_SEQ[] = { "DS-PH-SP-EH", "DS-SP-PH-EH", "PH-DS-SP-EH", "PH-SP-DS-EH", "SP-DS-PH-EH",
                                     "SP-PH-DS-EH", "EH-DS-PH-SP", "DS-EH-PH-SP" };
static const char *const C_DS[] = { "MELLOW DRIVE", "OVERDRIVE", "CRY DRIVE", "MELLOW DIST", "LIGHT DIST", "FAT DIST", "FUZZ DIST" };
static const char *const C_RV[] = { "ROOM 1", "ROOM 2", "HALL 1", "HALL 2", "HALL 3", "HALL 4", "GATE", "REVERSE",
                                    "FLYING 1", "FLYING 2" };
static const char *const C_TONE[] = { "A", "B", "C", "D" };

#define S(n, d) { n, PK_SLIDER, 0, d, 0 }
#define B(n, d) { n, PK_BIPOLAR, 0, d, 0 }
#define W(n, d) { n, PK_SWITCH, 2, d, 0 }
#define C(n, c, d) { n, PK_CHOICE, sizeof c / sizeof c[0], d, c }

/* one tone's parameters; the host's names get "A", "B" .. in front (params.c) */
const jn_param_t JN_TONE_PARAMS[TP_COUNT] = {
    [TP_ON] = W("TONE SW", 1),
    [TP_WAVE] = C("WAVEFORM", C_WAVE, WV_SAW), [TP_COARSE] = B("PITCH COARSE", 0.5f), [TP_FINE] = B("PITCH FINE", 0.5f),
    [TP_RANDOM] = S("RANDOM PITCH", 0), [TP_PKF] = C("PITCH KF", C_KF, 12), [TP_BENDER] = W("BENDER SW", 1),
    [TP_P_LFO1] = B("PITCH LFO 1", 0.5f), [TP_P_LFO2] = B("PITCH LFO 2", 0.5f),
    [TP_PE_DEPTH] = B("P-ENV DEPTH", 0.5f), [TP_PE_VELO] = B("P-ENV VELO", 0.5f), [TP_PE_L0] = B("P-ENV L0", 0.5f),
    [TP_PE_T1] = S("P-ENV T1", 0.3f), [TP_PE_L1] = B("P-ENV L1", 0.5f), [TP_PE_T2] = S("P-ENV T2", 0.4f),
    [TP_PE_T3] = S("P-ENV T3", 0.4f), [TP_PE_L3] = B("P-ENV L3", 0.5f),
    [TP_F_MODE] = C("TVF MODE", C_FMODE, FM_LPF), [TP_CUTOFF] = S("TVF CUTOFF", 1.0f), [TP_RES] = S("TVF RESONANCE", 0),
    [TP_F_KF] = C("TVF KF", C_KF, 5), [TP_F_LFOSEL] = C("TVF LFO SEL", C_LSEL, LS_LFO1), [TP_F_LFO] = B("TVF LFO DEPTH", 0.5f),
    [TP_F_ENV] = B("TVF ENV DEPTH", 0.5f), [TP_F_VELO] = B("TVF ENV VELO", 0.5f),
    [TP_FE_T1] = S("F-ENV T1", 0), [TP_FE_L1] = S("F-ENV L1", 1), [TP_FE_T2] = S("F-ENV T2", 0.5f), [TP_FE_L2] = S("F-ENV L2", 0.6f),
    [TP_FE_T3] = S("F-ENV T3", 0.5f), [TP_FE_SUS] = S("F-ENV SUS", 0.5f), [TP_FE_T4] = S("F-ENV T4", 0.45f),
    [TP_FE_L4] = S("F-ENV L4", 0), [TP_FE_TKF] = B("F-ENV TIME KF", 0.5f),
    [TP_LEVEL] = S("TVA LEVEL", 0.8f), [TP_VELO] = B("TVA VELO", 0.75f), [TP_BIAS_DIR] = C("BIAS DIRECTION", C_BDIR, BD_UPPER),
    [TP_BIAS_PT] = S("BIAS POINT", 60.0f / 127.0f), [TP_BIAS_LVL] = B("BIAS LEVEL", 0.5f), [TP_PAN] = B("PAN", 0.5f),
    [TP_PAN_KF] = B("PAN KF", 0.5f), [TP_A_LFOSEL] = C("TVA LFO SEL", C_LSEL, LS_LFO2), [TP_A_LFO] = B("TVA LFO DEPTH", 0.5f),
    [TP_AE_T1] = S("A-ENV T1", 0), [TP_AE_L1] = S("A-ENV L1", 1), [TP_AE_T2] = S("A-ENV T2", 0), [TP_AE_L2] = S("A-ENV L2", 1),
    [TP_AE_T3] = S("A-ENV T3", 0), [TP_AE_SUS] = S("A-ENV SUS", 1), [TP_AE_T4] = S("A-ENV T4", 0.4f),
    [TP_AE_TKF] = B("A-ENV TIME KF", 0.5f),
    [TP_L1_WAVE] = C("LFO 1 WAVE", C_LWAVE, LW_TRI), [TP_L1_RATE] = S("LFO 1 RATE", 0.55f), [TP_L1_DELAY] = S("LFO 1 DELAY", 0),
    [TP_L1_FADE] = B("LFO 1 FADE", 0.5f), [TP_L1_OFS] = C("LFO 1 OFFSET", C_LOFS, LO_ZERO), [TP_L1_KEY] = W("LFO 1 KEY TRIG", 1),
    [TP_L2_WAVE] = C("LFO 2 WAVE", C_LWAVE, LW_TRI), [TP_L2_RATE] = S("LFO 2 RATE", 0.45f), [TP_L2_DELAY] = S("LFO 2 DELAY", 0),
    [TP_L2_FADE] = B("LFO 2 FADE", 0.5f), [TP_L2_OFS] = C("LFO 2 OFFSET", C_LOFS, LO_ZERO), [TP_L2_KEY] = W("LFO 2 KEY TRIG", 0),
    [TP_C1_SRC] = C("CONTROL 1 SRC", C_CSRC, CS_OFF), [TP_C1_DST] = C("CONTROL 1 DEST", C_CDST, CD_PLFO1),
    [TP_C1_AMT] = B("CONTROL 1 DEPTH", 0.5f),
    [TP_C2_SRC] = C("CONTROL 2 SRC", C_CSRC, CS_OFF), [TP_C2_DST] = C("CONTROL 2 DEST", C_CDST, CD_CUTOFF),
    [TP_C2_AMT] = B("CONTROL 2 DEPTH", 0.5f),
    [TP_KEY_LO] = S("KEY RANGE LOW", 0), [TP_KEY_HI] = S("KEY RANGE HIGH", 1),
};

const jn_param_t JN_COMMON_PARAMS[JN_NPARAM - P_COMMON] = {
#define G(p) [(p) - P_COMMON]
    G(P_LEVEL) = S("PATCH LEVEL", 0.8f), G(P_PAN) = B("PATCH PAN", 0.5f), G(P_OCTAVE) = C("OCTAVE", C_OCT, 2),
    G(P_KEYMODE) = C("KEY MODE", C_KEYM, KM_POLY), G(P_LEGATO) = W("SOLO LEGATO", 1), G(P_PORTA) = W("PORTAMENTO SW", 0),
    G(P_PORTA_TIME) = S("PORTAMENTO TIME", 0.35f), G(P_BEND_DN) = C("BEND RANGE DOWN", C_BDN, 2),
    G(P_BEND_UP) = C("BEND RANGE UP", C_BUP, 2), G(P_AT_BEND) = B("AFTERTOUCH BEND", 0.5f), G(P_ANALOG) = S("ANALOG FEEL", 0),
    G(P_STRUCT_AB) = C("STRUCTURE A&B", C_STRUCT, ST_MIX), G(P_STRUCT_CD) = C("STRUCTURE C&D", C_STRUCT, ST_MIX),
    G(P_EQ_LOWF) = C("EQ LOW FREQ", C_EQLF, 0), G(P_EQ_LOW) = B("EQ LOW GAIN", 0.5f), G(P_EQ_MIDF) = S("EQ MID FREQ", 0.5f),
    G(P_EQ_MIDQ) = C("EQ MID Q", C_EQQ, 1), G(P_EQ_MID) = B("EQ MID GAIN", 0.5f), G(P_EQ_HIGHF) = C("EQ HIGH FREQ", C_EQHF, 1),
    G(P_EQ_HIGH) = B("EQ HIGH GAIN", 0.5f),
    G(P_A_SEQ) = C("EFX A SEQUENCE", C_SEQ, 0),
    G(P_DS_ON) = W("DISTORTION SW", 0), G(P_DS_TYPE) = C("DISTORTION TYPE", C_DS, DS_OVER), G(P_DS_DRIVE) = S("DISTORTION DRIVE", 0.5f),
    G(P_DS_LEVEL) = S("DISTORTION LEVEL", 0.6f),
    G(P_PH_ON) = W("PHASER SW", 0), G(P_PH_MANUAL) = S("PHASER MANUAL", 0.5f), G(P_PH_RATE) = S("PHASER RATE", 0.35f),
    G(P_PH_DEPTH) = S("PHASER DEPTH", 0.6f), G(P_PH_RES) = S("PHASER RESONANCE", 0.4f), G(P_PH_MIX) = S("PHASER MIX", 0.5f),
    G(P_SP_ON) = W("SPECTRUM SW", 0), G(P_SP_B1) = B("SPECTRUM 250", 0.5f), G(P_SP_B2) = B("SPECTRUM 500", 0.5f),
    G(P_SP_B3) = B("SPECTRUM 1000", 0.5f), G(P_SP_B4) = B("SPECTRUM 1250", 0.5f), G(P_SP_B5) = B("SPECTRUM 2000", 0.5f),
    G(P_SP_B6) = B("SPECTRUM 3150", 0.5f), G(P_SP_B7) = B("SPECTRUM 4000", 0.5f), G(P_SP_B8) = B("SPECTRUM 8000", 0.5f),
    G(P_SP_WIDTH) = S("SPECTRUM WIDTH", 0.5f),
    G(P_EH_ON) = W("ENHANCER SW", 0), G(P_EH_SENS) = S("ENHANCER SENS", 0.5f), G(P_EH_MIX) = S("ENHANCER MIX", 0.5f),
    G(P_CH_ON) = W("CHORUS SW", 1), G(P_CH_RATE) = S("CHORUS RATE", 0.35f), G(P_CH_DEPTH) = S("CHORUS DEPTH", 0.5f),
    G(P_CH_DELAY) = S("CHORUS DELAY", 0.45f), G(P_CH_FB) = B("CHORUS FEEDBACK", 0.5f), G(P_CH_LEVEL) = S("CHORUS LEVEL", 0.5f),
    G(P_DL_ON) = W("DELAY SW", 0), G(P_DL_MID) = S("DELAY CENTER", 0.3f), G(P_DL_LEFT) = S("DELAY LEFT", 0.15f),
    G(P_DL_RIGHT) = S("DELAY RIGHT", 0.225f), G(P_DL_FB) = B("DELAY FEEDBACK", 0.7f), G(P_DL_LEVEL) = S("DELAY LEVEL", 0.35f),
    G(P_RV_ON) = W("REVERB SW", 1), G(P_RV_TYPE) = C("REVERB TYPE", C_RV, RV_HALL1), G(P_RV_PRE) = S("REVERB PRE DELAY", 0.1f),
    G(P_RV_ER) = S("REVERB EARLY REF", 0.5f), G(P_RV_TIME) = S("REVERB TIME", 0.45f), G(P_RV_HF) = S("REVERB HF DAMP", 0.4f),
    G(P_RV_LEVEL) = S("REVERB LEVEL", 0.3f),
    G(P_TUNE) = B("MASTER TUNE", 0.5f), G(P_VOLUME) = S("VOLUME", 0.75f), G(P_EDIT_TONE) = C("EDIT TONE", C_TONE, 0),
#undef G
};
