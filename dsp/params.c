/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (JD-NEIN) */
/* The parameters' functions (the tables: params_data.c): the whole table (the tone's parameters four times, their
 * names with "A" .. "D" in front, then the common ones, the wave list filled in from the waves) and the texts the
 * display shows, in the JD's own units. */
#include "jdn.h"
#include "curves.h"
#include <stdio.h>
#include <string.h>

static jn_param_t table[JN_NPARAM];
static char names[JN_NTONE][TP_COUNT][40];
static const char *wave_names[256];
static int built = 0;

static void build(void)
{
    if (built) return;
    for (int w = 0; w < JN_NWAVE && w < 256; w++) wave_names[w] = JN_WAVES[w].name;
    for (int t = 0; t < JN_NTONE; t++)
        for (int i = 0; i < TP_COUNT; i++) {
            snprintf(names[t][i], sizeof names[t][i], "%c %s", 'A' + t, JN_TONE_PARAMS[i].name);
            table[TP(t, i)] = JN_TONE_PARAMS[i];
            table[TP(t, i)].name = names[t][i];
            if (i == TP_WAVE) {
                table[TP(t, i)].count = (uint8_t)(JN_NWAVE < 255 ? JN_NWAVE : 255);
                table[TP(t, i)].choice = wave_names;
            }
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
static void pan_text(float v, char *out, int len)
{
    int p = (int)lroundf(jc_bip(v) * 50.0f);
    if (p == 0) snprintf(out, (size_t)len, "C");
    else snprintf(out, (size_t)len, "%s%d", p < 0 ? "L" : "R", p < 0 ? -p : p);
}

void jn_value_text(int i, float v, char *out, int len)
{
    const jn_param_t *d = jn_param_info(i);
    if (!d) { snprintf(out, (size_t)len, "?"); return; }
    if (d->kind == PK_CHOICE) {
        int k = (int)lroundf(v); k = k < 0 ? 0 : k >= d->count ? d->count - 1 : k;
        snprintf(out, (size_t)len, "%s", d->count ? d->choice[k] : "-");
        return;
    }
    if (d->kind == PK_SWITCH) { snprintf(out, (size_t)len, "%s", v > 0.5f ? "ON" : "OFF"); return; }
    if (i < P_COMMON) {
        switch (i % TP_COUNT) {
        case TP_COARSE: snprintf(out, (size_t)len, "%+.0f", jc_coarse(v)); return;
        case TP_FINE: snprintf(out, (size_t)len, "%+.0f", jc_fine(v)); return;
        case TP_PE_T1: case TP_PE_T2: case TP_PE_T3: case TP_FE_T1: case TP_FE_T2: case TP_FE_T3: case TP_FE_T4:
        case TP_AE_T1: case TP_AE_T2: case TP_AE_T3: case TP_AE_T4: case TP_L1_DELAY: case TP_L2_DELAY:
            snprintf(out, (size_t)len, "%.0f", v * 100.0f); return;
        case TP_TD_TIME: time_text(jc_tdelay(v), out, len); return;
        case TP_L1_RATE: case TP_L2_RATE: snprintf(out, (size_t)len, "%.0f", v * 100.0f); return;
        case TP_F_KF: snprintf(out, (size_t)len, "%+.0f", jc_kf_cut(v) * 100.0f); return;
        case TP_BIAS_PT: case TP_KEY_LO: case TP_KEY_HI: note_text(jc_note(v), out, len); return;
        case TP_VR_POINT: snprintf(out, (size_t)len, "%d", jc_note(v)); return;
        case TP_PAN: pan_text(v, out, len); return;
        default: break;
        }
    } else switch (i) {
        case P_PAN: pan_text(v, out, len); return;
        case P_BEND_DN: snprintf(out, (size_t)len, "-%d", (int)lroundf(v * 48.0f)); return;
        case P_BEND_UP: snprintf(out, (size_t)len, "+%d", (int)lroundf(v * 12.0f)); return;
        case P_EQ_LOW: case P_EQ_MID: case P_EQ_HIGH: snprintf(out, (size_t)len, "%+.0f dB", jc_db15(v)); return;
        case P_SP_B1: case P_SP_B2: case P_SP_B3: case P_SP_B4: case P_SP_B5: case P_SP_B6:
            snprintf(out, (size_t)len, "%+.0f dB", jc_db15(v)); return;
        case P_FX_BAL: {
            int b = (int)lroundf(v * 100.0f);
            snprintf(out, (size_t)len, "%d:%d", 100 - b, b); return;
        }
        case P_PH_MANUAL: hz_text(jc_ph_manual(v), out, len); return;
        case P_PH_RATE: case P_CH_RATE: hz_text(jc_rate10(v), out, len); return;
        case P_CH_DELAY: time_text(jc_ch_delay(v), out, len); return;
        case P_DL_CTAP: case P_DL_LTAP: case P_DL_RTAP: time_text(jc_dl_tap(v), out, len); return;
        case P_RV_PRE: time_text(jc_rv_pre(v), out, len); return;
        case P_RV_TIME: time_text(jc_rv_time(v, 0), out, len); return;
        case P_CH_FB: case P_DL_FB: snprintf(out, (size_t)len, "%+.0f%%", jc_bip(v) * 98.0f); return;
        case P_TUNE: snprintf(out, (size_t)len, "%.1f Hz", 440.0f * powf(2.0f, jc_tune(v) / 1200.0f)); return;
        case P_VOLUME: snprintf(out, (size_t)len, "%.0f", v * 127.0f); return;
        default: break;
        }
    if (d->kind == PK_BIPOLAR) snprintf(out, (size_t)len, "%+.0f", jc_bip(v) * 50.0f);
    else snprintf(out, (size_t)len, "%.0f", v * 100.0f);
}
