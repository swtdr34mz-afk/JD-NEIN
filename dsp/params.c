/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (JD-NEIN) */
/* The parameters' functions (the tables: params_data.c): the whole table (the tone's parameters four times, their
 * names with "A" .. "D" in front, then the common ones) and the texts the display shows. */
#include "jdn.h"
#include "curves.h"
#include <stdio.h>
#include <string.h>

static jn_param_t table[JN_NPARAM];
static char names[JN_NTONE][TP_COUNT][40];
static int built = 0;

static void build(void)
{
    if (built) return;
    for (int t = 0; t < JN_NTONE; t++)
        for (int i = 0; i < TP_COUNT; i++) {
            snprintf(names[t][i], sizeof names[t][i], "%c %s", 'A' + t, JN_TONE_PARAMS[i].name);
            table[TP(t, i)] = JN_TONE_PARAMS[i];
            table[TP(t, i)].name = names[t][i];
        }
    for (int i = P_COMMON; i < JN_NPARAM; i++) table[i] = JN_COMMON_PARAMS[i - P_COMMON];
    built = 1;
}

const jn_param_t *jn_param_info(int p)
{
    if (p < 0 || p >= JN_NPARAM) return 0;
    build();
    return &table[p];
}

float jn_param_max(int p)
{
    const jn_param_t *i = jn_param_info(p);
    if (!i) return 1;
    return i->kind == PK_CHOICE ? (float)(i->count - 1) : 1.0f;
}

int jn_param_tone(int p) { return p >= 0 && p < P_COMMON ? p / TP_COUNT : -1; }
const char *jn_param_label(int p)
{
    if (p < 0 || p >= JN_NPARAM) return "?";
    return p < P_COMMON ? JN_TONE_PARAMS[p % TP_COUNT].name : JN_COMMON_PARAMS[p - P_COMMON].name;
}

static void hz_text(float hz, char *out, int len)
{
    if (hz < 10.0f) snprintf(out, (size_t)len, "%.2f Hz", hz);
    else if (hz < 1000.0f) snprintf(out, (size_t)len, "%.0f Hz", hz);
    else snprintf(out, (size_t)len, "%.2f kHz", hz / 1000.0f);
}
static void time_text(float s, char *out, int len)
{
    if (s <= 0.0f) snprintf(out, (size_t)len, "0 ms");
    else if (s < 0.0095f) snprintf(out, (size_t)len, "%.1f ms", s * 1000.0f);
    else if (s < 1.0f) snprintf(out, (size_t)len, "%.0f ms", s * 1000.0f);
    else snprintf(out, (size_t)len, "%.2f s", s);
}
static void note_text(int n, char *out, int len)
{
    static const char *const N[12] = { "C", "C#", "D", "Eb", "E", "F", "F#", "G", "Ab", "A", "Bb", "B" };
    snprintf(out, (size_t)len, "%s%d", N[((n % 12) + 12) % 12], n / 12 - 1);
}
/* a level the way the JD shows its: 0 .. 100 (bipolar: -50 .. +50) */
static void level_text(float v, int bip, char *out, int len)
{
    if (bip) snprintf(out, (size_t)len, "%+.0f", jc_bip(v) * 50.0f);
    else snprintf(out, (size_t)len, "%.0f", v * 100.0f);
}

void jn_value_text(int i, float v, char *out, int len)
{
    const jn_param_t *d = jn_param_info(i);
    if (!d) { snprintf(out, (size_t)len, "?"); return; }
    if (d->kind == PK_CHOICE) {
        int k = (int)lroundf(v); k = k < 0 ? 0 : k >= d->count ? d->count - 1 : k;
        snprintf(out, (size_t)len, "%s", d->choice[k]);
        return;
    }
    if (d->kind == PK_SWITCH) { snprintf(out, (size_t)len, "%s", v > 0.5f ? "ON" : "OFF"); return; }
    if (i < P_COMMON) {
        switch (i % TP_COUNT) {
        case TP_CUTOFF: hz_text(jc_cutoff(v), out, len); return;
        case TP_COARSE: snprintf(out, (size_t)len, "%+.0f", jc_coarse(v)); return;
        case TP_FINE: snprintf(out, (size_t)len, "%+.0f ct", jc_fine(v)); return;
        case TP_RANDOM: snprintf(out, (size_t)len, "%.0f ct", jc_random(v)); return;
        case TP_PE_T1: case TP_PE_T2: case TP_PE_T3: case TP_FE_T1: case TP_FE_T2: case TP_FE_T3: case TP_FE_T4:
        case TP_AE_T1: case TP_AE_T2: case TP_AE_T3: case TP_AE_T4: time_text(jc_time(v), out, len); return;
        case TP_L1_RATE: case TP_L2_RATE: hz_text(jc_lfo(v), out, len); return;
        case TP_L1_DELAY: case TP_L2_DELAY: time_text(jc_lfo_delay(v), out, len); return;
        case TP_L1_FADE: case TP_L2_FADE: {
            float s = jc_lfo_fade(v);
            if (fabsf(s) < 0.01f) snprintf(out, (size_t)len, "0");
            else snprintf(out, (size_t)len, "%s %.2f s", s > 0 ? "IN" : "OUT", fabsf(s));
            return;
        }
        case TP_PE_DEPTH: snprintf(out, (size_t)len, "%+.1f st", jc_pe_depth(v)); return;
        case TP_F_ENV: snprintf(out, (size_t)len, "%+.2f oct", jc_fe_depth(v)); return;
        case TP_P_LFO1: case TP_P_LFO2: snprintf(out, (size_t)len, "%+.2f st", jc_plfo(v)); return;
        case TP_F_LFO: snprintf(out, (size_t)len, "%+.2f oct", jc_flfo(v)); return;
        case TP_BIAS_PT: case TP_KEY_LO: case TP_KEY_HI: note_text(jc_note(v), out, len); return;
        case TP_BIAS_LVL: snprintf(out, (size_t)len, "%+.1f dB/oct", jc_bip(v) * 6.0f); return;
        case TP_PAN:
            if (fabsf(v - 0.5f) < 0.005f) snprintf(out, (size_t)len, "C");
            else snprintf(out, (size_t)len, "%s%.0f", v < 0.5f ? "L" : "R", fabsf(jc_bip(v)) * 50.0f);
            return;
        case TP_PE_L0: case TP_PE_L1: case TP_PE_L3: case TP_PE_VELO: case TP_F_VELO: case TP_VELO: case TP_PAN_KF:
        case TP_FE_TKF: case TP_AE_TKF: case TP_A_LFO: case TP_C1_AMT: case TP_C2_AMT:
            level_text(v, 1, out, len); return;
        default: level_text(v, 0, out, len); return;
        }
    }
    switch (i) {
    case P_PAN:
        if (fabsf(v - 0.5f) < 0.005f) snprintf(out, (size_t)len, "C");
        else snprintf(out, (size_t)len, "%s%.0f", v < 0.5f ? "L" : "R", fabsf(jc_bip(v)) * 50.0f);
        return;
    case P_PORTA_TIME: time_text(jc_porta(v), out, len); return;
    case P_AT_BEND: snprintf(out, (size_t)len, "%+.1f st", jc_at_bend(v)); return;
    case P_EQ_MIDF: hz_text(jc_eq_mid(v), out, len); return;
    case P_EQ_LOW: case P_EQ_MID: case P_EQ_HIGH: case P_SP_B1: case P_SP_B2: case P_SP_B3: case P_SP_B4:
    case P_SP_B5: case P_SP_B6: case P_SP_B7: case P_SP_B8: snprintf(out, (size_t)len, "%+.1f dB", jc_db15(v)); return;
    case P_PH_MANUAL: hz_text(jc_ph_manual(v), out, len); return;
    case P_PH_RATE: hz_text(jc_ph_rate(v), out, len); return;
    case P_CH_RATE: hz_text(jc_ch_rate(v), out, len); return;
    case P_CH_DELAY: time_text(jc_ch_delay(v), out, len); return;
    case P_DL_MID: case P_DL_LEFT: case P_DL_RIGHT: time_text(jc_dl_time(v), out, len); return;
    case P_RV_PRE: time_text(jc_rv_pre(v), out, len); return;
    case P_RV_TIME: time_text(jc_rv_time(v), out, len); return;
    case P_CH_FB: case P_DL_FB: snprintf(out, (size_t)len, "%+.0f%%", jc_bip(v) * 98.0f); return;
    case P_TUNE: snprintf(out, (size_t)len, "%.1f Hz", 440.0f * powf(2.0f, jc_tune(v) / 1200.0f)); return;
    case P_VOLUME: snprintf(out, (size_t)len, "%.0f", v * 127.0f); return;
    default: level_text(v, jn_param_info(i)->kind == PK_BIPOLAR, out, len); return;
    }
}
