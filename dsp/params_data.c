/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (JD-NEIN) */
/* The parameters, as the JD-990 manual's parameter lists: names, kinds and defaults (the INIT patch: tone A alone, a
 * saw, the TVF open, the TVA an organ-like gate, the chorus and the reverb a little). Tables only; params.c has the
 * functions. */
#include "jdn.h"

const float JN_PKF[JN_NPKF] = { -100, -50, -20, -10, -5, 0, 5, 10, 20, 50, 98, 99, 100, 101, 102, 150, 200 };
const float JN_EQMID[JN_NEQMID] = { 200, 250, 315, 400, 500, 630, 800, 1000, 1250, 1600, 2000, 2500, 3150, 4000, 5000, 6300, 8000 };

static const char *const C_PKF[] = { "-100", "-50", "-20", "-10", "-5", "0", "+5", "+10", "+20", "+50", "+98", "+99",
                                     "+100", "+101", "+102", "+150", "+200" };
static const char *const C_UOFFON[] = { "OFF", "ON" };
static const char *const C_LOFI[] = { "OFF", "32 kHz", "22 kHz", "11 kHz" };
static const char *const C_UHOLD[] = { "SMOOTH", "HOLD" };
static const char *const C_ULOOP[] = { "FILE", "OFF", "FORWARD", "PING-PONG", "REVERSE" };
static const char *const C_FXM[] = { "1", "2", "3", "4", "5", "6", "7", "8" };
static const char *const C_TD[] = { "NORMAL", "HOLD", "K-OFF N", "K-OFF D", "PLAYMATE" };
static const char *const C_PED[] = { "-12", "-11", "-10", "-9", "-8", "-7", "-6", "-5", "-4", "-3", "-2", "-1", "0", "+1",
                                     "+2", "+3", "+4", "+5", "+6", "+7", "+8", "+9", "+10", "+11", "+12" };
static const char *const C_TKF[] = { "-10", "-9", "-8", "-7", "-6", "-5", "-4", "-3", "-2", "-1", "0", "+1", "+2", "+3",
                                     "+4", "+5", "+6", "+7", "+8", "+9", "+10" };
static const char *const C_FMODE[] = { "LPF", "BPF", "HPF" };
static const char *const C_PANM[] = { "PAN", "RND", "ALT-L", "ALT-R" };
static const char *const C_PANKF[] = { "-100", "-70", "-50", "-40", "-30", "-20", "-10", "0", "+10", "+20", "+30", "+40",
                                       "+50", "+70", "+100" };
static const char *const C_BDIR[] = { "LOWER", "UPPER", "UP&LOW" };
static const char *const C_VC[] = { "1", "2", "3", "4", "5", "6", "7" };
static const char *const C_LW[] = { "TRI", "SIN", "SAW", "SQU", "TRP", "S&H", "RND", "CHS" };
static const char *const C_LOFS[] = { "-", "0", "+" };
static const char *const C_CD[] = { "OFF", "PITCH", "CUTOFF", "RES", "LEVEL", "P-LFO1", "P-LFO2", "F-LFO1", "F-LFO2",
                                    "A-LFO1", "A-LFO2", "LFO1-R", "LFO2-R" };
static const char *const C_VR[] = { "ALL", "LOW", "HIGH" };
static const char *const C_CS[] = { "MOD", "AFTER", "EXP", "BREATH", "P.BEND", "FOOT" };
static const char *const C_VP[] = { "LAST", "LOUDEST" };
static const char *const C_PMODE[] = { "NORMAL", "LEGATO" };
static const char *const C_PTYPE[] = { "TIME", "RATE" };
static const char *const C_SYNCM[] = { "OFF", "TONE A", "TONE B", "TONE C", "TONE D" };
static const char *const C_ST[] = { "TYPE 1", "TYPE 2", "TYPE 3", "TYPE 4", "TYPE 5", "TYPE 6" };
static const char *const C_OCT[] = { "-1", "0", "+1" };
static const char *const C_EQLF[] = { "200 Hz", "400 Hz" };
static const char *const C_EQMF[] = { "200 Hz", "250 Hz", "315 Hz", "400 Hz", "500 Hz", "630 Hz", "800 Hz", "1 kHz",
                                      "1.25 kHz", "1.6 kHz", "2 kHz", "2.5 kHz", "3.15 kHz", "4 kHz", "5 kHz", "6.3 kHz", "8 kHz" };
static const char *const C_EQQ[] = { "0.5", "1.0", "2.0", "4.0", "9.0" };
static const char *const C_EQHF[] = { "4 kHz", "8 kHz" };
static const char *const C_FXD[] = { "FX-BAL", "DS-DRV", "PH-MAN", "PH-RAT", "PH-DPT", "PH-RES", "PH-MIX", "EN-MIX",
                                     "CH-RAT", "CH-FDB", "CH-LVL", "DL-FDB", "DL-LVL", "RV-TIM", "RV-LVL" };
/* group A's orders: all 24 (DS PH SP EH) */
static const char *const C_ASEQ[] = { "DS-PH-SP-EH", "DS-PH-EH-SP", "DS-SP-EH-PH", "DS-SP-PH-EH", "DS-EH-SP-PH", "DS-EH-PH-SP", "PH-DS-SP-EH", "PH-DS-EH-SP", "PH-SP-EH-DS", "PH-SP-DS-EH", "PH-EH-DS-SP", "PH-EH-SP-DS", "SP-PH-DS-EH", "SP-PH-EH-DS", "SP-DS-EH-PH", "SP-DS-PH-EH", "SP-EH-PH-DS", "SP-EH-DS-PH", "EH-PH-SP-DS", "EH-PH-DS-SP", "EH-SP-DS-PH", "EH-SP-PH-DS", "EH-DS-PH-SP", "EH-DS-SP-PH" };
/* group A's orders (DS 0, PH 1, SP 2, EH 3), in the JD-990's own order (its MIDI implementation) */
const uint8_t JN_ASEQ[JN_NASEQ][4] = {
    { 0, 1, 2, 3 },
    { 0, 1, 3, 2 },
    { 0, 2, 3, 1 },
    { 0, 2, 1, 3 },
    { 0, 3, 2, 1 },
    { 0, 3, 1, 2 },
    { 1, 0, 2, 3 },
    { 1, 0, 3, 2 },
    { 1, 2, 3, 0 },
    { 1, 2, 0, 3 },
    { 1, 3, 0, 2 },
    { 1, 3, 2, 0 },
    { 2, 1, 0, 3 },
    { 2, 1, 3, 0 },
    { 2, 0, 3, 1 },
    { 2, 0, 1, 3 },
    { 2, 3, 1, 0 },
    { 2, 3, 0, 1 },
    { 3, 1, 2, 0 },
    { 3, 1, 0, 2 },
    { 3, 2, 0, 1 },
    { 3, 2, 1, 0 },
    { 3, 0, 1, 2 },
    { 3, 0, 2, 1 }
};
static const char *const C_BSEQ[] = { "CH-DL-RV", "CH-RV-DL", "DL-CH-RV", "DL-RV-CH", "RV-CH-DL", "RV-DL-CH" };
static const char *const C_DS[] = { "MELLOW DRIVE", "OVERDRIVE", "CRY DRIVE", "MELLOW DIST", "LIGHT DIST", "FAT DIST", "FUZZ DIST" };
static const char *const C_SPW[] = { "1", "2", "3", "4", "5" };
static const char *const C_RV[] = { "ROOM 1", "ROOM 2", "HALL 1", "HALL 2", "HALL 3", "HALL 4", "GATE", "REVERSE",
                                    "FLYING 1", "FLYING 2" };
static const char *const C_HF[] = { "500 Hz", "630 Hz", "800 Hz", "1 kHz", "1.25 kHz", "1.6 kHz", "2 kHz", "2.5 kHz",
                                    "3.15 kHz", "4 kHz", "5 kHz", "6.3 kHz", "8 kHz", "10 kHz", "12.5 kHz", "16 kHz", "BYPASS" };
static const char *const C_TONE[] = { "A", "B", "C", "D" };

#define S(n, d) { n, PK_SLIDER, 0, d, 0 }
#define B(n, d) { n, PK_BIPOLAR, 0, d, 0 }
#define W(n, d) { n, PK_SWITCH, 2, d, 0 }
#define C(n, c, d) { n, PK_CHOICE, sizeof c / sizeof c[0], d, c }
#define T100(x) ((x) / 100.0f)               /* a JD value 0 .. 100 */
#define T50(x) (0.5f + (x) / 100.0f)          /* a JD value -50 .. +50 */

const jn_param_t JN_TONE_PARAMS[TP_COUNT] = {
    [TP_ON] = W("TONE SW", 1),
    [TP_WAVE] = { "WAVEFORM", PK_CHOICE, 0, 0, 0 },           /* (its count and names: params.c, from the waves) */
    [TP_FXM_COLOR] = C("FXM COLOR", C_FXM, 0), [TP_FXM_DEPTH] = S("FXM DEPTH", 0), [TP_SYNC] = W("SYNC SLAVE SW", 0),
    [TP_TD_MODE] = C("TONE DELAY MODE", C_TD, TD_NORMAL), [TP_TD_TIME] = S("TONE DELAY TIME", 0),
    [TP_COARSE] = B("PITCH COARSE", 0.5f), [TP_FINE] = B("PITCH FINE", 0.5f), [TP_RANDOM] = S("PITCH RANDOM", 0),
    [TP_PKF] = C("PITCH KEY FOLLOW", C_PKF, 12), [TP_PE_DEPTH] = C("PITCH ENV DEPTH", C_PED, 24),
    [TP_BENDER] = W("BENDER SWITCH", 1), [TP_PE_VELO] = B("P-ENV VELO SENS", 0.5f), [TP_PE_TVELO] = B("P-ENV TIME VELO", 0.5f),
    [TP_PE_TKF] = C("P-ENV TIME KF", C_TKF, 10),
    [TP_PE_T1] = S("P-ENV T1", T100(30)), [TP_PE_T2] = S("P-ENV T2", T100(40)), [TP_PE_T3] = S("P-ENV T3", T100(40)),
    [TP_PE_L0] = B("P-ENV L0", 0.5f), [TP_PE_L1] = B("P-ENV L1", 0.5f), [TP_PE_LS] = B("P-ENV LS", 0.5f),
    [TP_PE_L3] = B("P-ENV L3", 0.5f),
    [TP_F_MODE] = C("FILTER MODE", C_FMODE, FM_LPF), [TP_CUTOFF] = S("CUTOFF FREQ", 1.0f), [TP_RES] = S("RESONANCE", 0),
    [TP_F_KF] = S("CUTOFF KEY FOLLOW", 0.4f), [TP_F_ENV] = B("TVF ENV DEPTH", 0.5f), [TP_F_VELO] = B("TVF VELO SENS", 0.5f),
    [TP_F_TVELO] = B("TVF TIME VELO", 0.5f), [TP_F_TKF] = C("TVF TIME KF", C_TKF, 10),
    [TP_FE_T1] = S("F-ENV T1", 0), [TP_FE_T2] = S("F-ENV T2", T100(50)), [TP_FE_T3] = S("F-ENV T3", T100(50)),
    [TP_FE_T4] = S("F-ENV T4", T100(45)), [TP_FE_L1] = S("F-ENV L1", 1), [TP_FE_L2] = S("F-ENV L2", T100(70)),
    [TP_FE_LS] = S("F-ENV LS", T100(60)), [TP_FE_L4] = S("F-ENV L4", 0),
    [TP_LEVEL] = S("TVA LEVEL", T100(90)), [TP_PAN] = B("PAN", 0.5f), [TP_PAN_MODE] = C("PAN MODE", C_PANM, PM_PAN),
    [TP_PAN_KF] = C("PAN KEY FOLLOW", C_PANKF, 7), [TP_VELO] = B("TVA VELO SENS", T50(20)), [TP_A_TVELO] = B("TVA TIME VELO", 0.5f),
    [TP_A_TKF] = C("TVA TIME KF", C_TKF, 10),
    [TP_BIAS_DIR] = C("BIAS DIRECTION", C_BDIR, BD_UPPER), [TP_BIAS_PT] = S("BIAS POINT", 60.0f / 127.0f),
    [TP_BIAS_LVL] = C("BIAS LEVEL", C_TKF, 10),
    [TP_AE_T1] = S("A-ENV T1", 0), [TP_AE_T2] = S("A-ENV T2", 0), [TP_AE_T3] = S("A-ENV T3", 0), [TP_AE_T4] = S("A-ENV T4", T100(25)),
    [TP_AE_L1] = S("A-ENV L1", 1), [TP_AE_L2] = S("A-ENV L2", 1), [TP_AE_LS] = S("A-ENV LS", 1),
    [TP_VCURVE] = C("VELOCITY CURVE", C_VC, 2), [TP_HOLD] = W("HOLD CONTROL SW", 1),
#define LFO(k, rate, key)                                                                                           \
    [TP_L##k##_WAVE] = C("LFO" #k " WAVEFORM", C_LW, LW_TRI), [TP_L##k##_RATE] = S("LFO" #k " RATE", rate),      \
    [TP_L##k##_DELAY] = S("LFO" #k " DELAY", 0), [TP_L##k##_FADE] = B("LFO" #k " FADE", 0.5f),                   \
    [TP_L##k##_OFS] = C("LFO" #k " OFFSET", C_LOFS, LO_ZERO), [TP_L##k##_KEY] = W("LFO" #k " KEY TRIG", key),    \
    [TP_L##k##_PITCH] = B("LFO" #k " PITCH DEPTH", 0.5f), [TP_L##k##_TVF] = B("LFO" #k " TVF DEPTH", 0.5f),       \
    [TP_L##k##_TVA] = B("LFO" #k " TVA DEPTH", 0.5f)
    LFO(1, 0.55f, 1), LFO(2, 0.45f, 0),
#undef LFO
#define CTL(s, k) [TP_C##s##_D##k] = C("CTRL" #s " DEST " #k, C_CD, CD_OFF), [TP_C##s##_A##k] = B("CTRL" #s " DEPTH " #k, 0.5f)
    CTL(1, 1), CTL(1, 2), CTL(1, 3), CTL(1, 4), CTL(2, 1), CTL(2, 2), CTL(2, 3), CTL(2, 4),
#undef CTL
    [TP_KEY_LO] = S("KEY RANGE LOW", 0), [TP_KEY_HI] = S("KEY RANGE HIGH", 1),
    [TP_VR_MODE] = C("VELO RANGE", C_VR, VR_ALL), [TP_VR_POINT] = S("VELO POINT", 64.0f / 127.0f), [TP_VR_FADE] = S("VELO FADE", 0),
};

const jn_param_t JN_COMMON_PARAMS[JN_NPARAM - P_COMMON] = {
#define G(p) [(p) - P_COMMON]
    G(P_LEVEL) = S("PATCH LEVEL", T100(80)), G(P_PAN) = B("PATCH PAN", 0.5f), G(P_ANALOG) = S("ANALOG FEEL", 0),
    G(P_PRIORITY) = C("VOICE PRIORITY", C_VP, VP_LAST), G(P_BEND_DN) = S("BEND RANGE DOWN", 2.0f / 48.0f),
    G(P_BEND_UP) = S("BEND RANGE UP", 2.0f / 12.0f), G(P_CSRC1) = C("TONE CTRL SRC1", C_CS, CS_MOD),
    G(P_CSRC2) = C("TONE CTRL SRC2", C_CS, CS_AFTER),
    G(P_PORTA) = W("PORTAMENTO SW", 0), G(P_PORTA_MODE) = C("PORTAMENTO MODE", C_PMODE, 0),
    G(P_PORTA_TYPE) = C("PORTAMENTO TYPE", C_PTYPE, 0), G(P_PORTA_TIME) = S("PORTAMENTO TIME", T100(30)),
    G(P_SOLO) = W("SOLO SW", 0), G(P_LEGATO) = W("SOLO LEGATO", 1), G(P_SYNC_MASTER) = C("SOLO SYNC MASTER", C_SYNCM, 0),
    G(P_STRUCT_AB) = C("STRUCTURE A&B", C_ST, ST_TYPE1), G(P_STRUCT_CD) = C("STRUCTURE C&D", C_ST, ST_TYPE1),
    G(P_OCTAVE) = C("OCTAVE", C_OCT, 1),
    G(P_EQ_LOWF) = C("EQ LOW FREQ", C_EQLF, 0), G(P_EQ_LOW) = B("EQ LOW GAIN", 0.5f), G(P_EQ_MIDF) = C("EQ MID FREQ", C_EQMF, 7),
    G(P_EQ_MIDQ) = C("EQ MID Q", C_EQQ, 1), G(P_EQ_MID) = B("EQ MID GAIN", 0.5f), G(P_EQ_HIGHF) = C("EQ HIGH FREQ", C_EQHF, 1),
    G(P_EQ_HIGH) = B("EQ HIGH GAIN", 0.5f),
    G(P_FX_BAL) = S("DRY/FX A:FX B", 0.5f),
    G(P_FXC1_SRC) = C("FX CTRL1 SOURCE", C_CS, CS_MOD), G(P_FXC1_DST) = C("FX CTRL1 DEST", C_FXD, FXD_BAL),
    G(P_FXC1_AMT) = B("FX CTRL1 DEPTH", 0.5f),
    G(P_FXC2_SRC) = C("FX CTRL2 SOURCE", C_CS, CS_AFTER), G(P_FXC2_DST) = C("FX CTRL2 DEST", C_FXD, FXD_CHLVL),
    G(P_FXC2_AMT) = B("FX CTRL2 DEPTH", 0.5f),
    G(P_A_SEQ) = C("GROUP A SEQUENCE", C_ASEQ, 0), G(P_DS_ON) = W("DISTORTION SW", 0), G(P_PH_ON) = W("PHASER SW", 0),
    G(P_SP_ON) = W("SPECTRUM SW", 0), G(P_EH_ON) = W("ENHANCER SW", 0),
    G(P_DS_TYPE) = C("DIST TYPE", C_DS, DS_MELLOW), G(P_DS_DRIVE) = S("DIST DRIVE", T100(50)), G(P_DS_LEVEL) = S("DIST LEVEL", T100(80)),
    G(P_PH_MANUAL) = S("PHASER MANUAL", 0.5f), G(P_PH_RATE) = S("PHASER RATE", 0.4f), G(P_PH_DEPTH) = S("PHASER DEPTH", T100(45)),
    G(P_PH_RES) = S("PHASER RESONANCE", T100(50)), G(P_PH_MIX) = S("PHASER MIX", T100(75)),
    G(P_SP_B1) = B("SPECTRUM 250 Hz", 0.5f), G(P_SP_B2) = B("SPECTRUM 500 Hz", 0.5f), G(P_SP_B3) = B("SPECTRUM 1 kHz", 0.5f),
    G(P_SP_B4) = B("SPECTRUM 2 kHz", 0.5f), G(P_SP_B5) = B("SPECTRUM 4 kHz", 0.5f), G(P_SP_B6) = B("SPECTRUM 8 kHz", 0.5f),
    G(P_SP_WIDTH) = C("SPECTRUM WIDTH", C_SPW, 3),
    G(P_EH_SENS) = S("ENHANCER SENS", T100(50)), G(P_EH_MIX) = S("ENHANCER MIX", T100(50)),
    G(P_B_SEQ) = C("GROUP B SEQUENCE", C_BSEQ, 0), G(P_CH_ON) = W("CHORUS SW", 1), G(P_DL_ON) = W("DELAY SW", 0),
    G(P_RV_ON) = W("REVERB SW", 1),
    G(P_CH_RATE) = S("CHORUS RATE", 0.3f), G(P_CH_DEPTH) = S("CHORUS DEPTH", T100(49)), G(P_CH_DELAY) = S("CHORUS DELAY", 0.42f),
    G(P_CH_FB) = B("CHORUS FEEDBACK", 0.5f), G(P_CH_LEVEL) = S("CHORUS LEVEL", T100(40)),
    G(P_DL_CTAP) = S("DELAY CENTER TAP", 0.365f), G(P_DL_CLVL) = S("DELAY CENTER LVL", T100(50)),
    G(P_DL_LTAP) = S("DELAY LEFT TAP", 0.258f), G(P_DL_LLVL) = S("DELAY LEFT LVL", 0),
    G(P_DL_RTAP) = S("DELAY RIGHT TAP", 0.4f), G(P_DL_RLVL) = S("DELAY RIGHT LVL", 0), G(P_DL_FB) = B("DELAY FEEDBACK", T50(25)),
    G(P_RV_TYPE) = C("REVERB TYPE", C_RV, RV_HALL1), G(P_RV_PRE) = S("REVERB PRE DELAY", 0.1f), G(P_RV_ER) = S("REVERB EARLY REF", T100(30)),
    G(P_RV_HF) = C("REVERB HF DAMP", C_HF, 12), G(P_RV_TIME) = S("REVERB TIME", 0.45f), G(P_RV_LEVEL) = S("REVERB LEVEL", T100(30)),
    G(P_TUNE) = B("MASTER TUNE", 0.5f), G(P_VOLUME) = S("VOLUME", 0.75f), G(P_EDIT_TONE) = C("EDIT TONE", C_TONE, 0),
    G(P_USER_A) = C("A USER WAVE", C_UOFFON, 0), G(P_USER_B) = C("B USER WAVE", C_UOFFON, 0),
    G(P_USER_C) = C("C USER WAVE", C_UOFFON, 0), G(P_USER_D) = C("D USER WAVE", C_UOFFON, 0),
    G(P_LOFI) = C("LO-FI RATE", C_LOFI, 0), G(P_UHOLD) = C("USER WAVE READ", C_UHOLD, 0),
    G(P_ULOOP_A) = C("A USER LOOP", C_ULOOP, 0), G(P_ULOOP_B) = C("B USER LOOP", C_ULOOP, 0),
    G(P_ULOOP_C) = C("C USER LOOP", C_ULOOP, 0), G(P_ULOOP_D) = C("D USER LOOP", C_ULOOP, 0),
    G(P_ULS_A) = S("A LOOP START", 0), G(P_ULS_B) = S("B LOOP START", 0), G(P_ULS_C) = S("C LOOP START", 0), G(P_ULS_D) = S("D LOOP START", 0),
    G(P_ULE_A) = S("A LOOP END", 1), G(P_ULE_B) = S("B LOOP END", 1), G(P_ULE_C) = S("C LOOP END", 1), G(P_ULE_D) = S("D LOOP END", 1),
#undef G
};
