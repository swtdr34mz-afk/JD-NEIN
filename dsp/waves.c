/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (JD-NEIN) */
/* The wave generator's tables: each wave one cycle of 2048 points, built from its spectrum (an inverse FFT), one copy
 * per octave with only the harmonics that octave can play without aliasing. The "sampled" timbres of the JD (the
 * voices, the brass, the piano's bark) keep their formants where they are: each octave's copy weighs its harmonics by
 * where they fall in Hz, so an AAH sung low and high stays an AAH. Built once (the first instance), only read. */
#include "jdn.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

#define PI 3.14159265358979f

static float *tables = 0;                  /* [JN_NTABLE][WT_LEVELS][WT_LEN] */
static int built = 0;

/* the octave copies: copy k plays fundamentals up to 40 Hz * 2^k */
static float level_top(int k) { return 40.0f * (float)(1 << k); }

int jn_wave_level(float hz, float sr)
{
    if (sr < 44100.0f) hz *= 44100.0f / sr;
    int k = 0;
    while (k < WT_LEVELS - 1 && hz > level_top(k)) k++;
    return k;
}

const float *jn_wave(int wave, int level)
{
    if (wave < 0 || wave >= JN_NTABLE) wave = 0;
    if (level < 0) level = 0;
    if (level >= WT_LEVELS) level = WT_LEVELS - 1;
    return tables + ((size_t)wave * WT_LEVELS + (size_t)level) * WT_LEN;
}

/* ------------------------------------------------------------------------------- an FFT --- */
static void fft(float *re, float *im, int n, int inverse)
{
    for (int i = 1, j = 0; i < n; i++) {
        int bit = n >> 1;
        for (; j & bit; bit >>= 1) j ^= bit;
        j ^= bit;
        if (i < j) { float t = re[i]; re[i] = re[j]; re[j] = t; t = im[i]; im[i] = im[j]; im[j] = t; }
    }
    for (int len = 2; len <= n; len <<= 1) {
        double a = 2.0 * 3.14159265358979323846 / len * (inverse ? 1 : -1);
        float wr = (float)cos(a), wi = (float)sin(a);
        for (int i = 0; i < n; i += len) {
            float cr = 1, ci = 0;
            for (int j = 0; j < len / 2; j++) {
                int u = i + j, v = i + j + len / 2;
                float xr = re[v] * cr - im[v] * ci, xi = re[v] * ci + im[v] * cr;
                re[v] = re[u] - xr; im[v] = im[u] - xi;
                re[u] += xr; im[u] += xi;
                float t = cr * wr - ci * wi; ci = cr * wi + ci * wr; cr = t;
            }
        }
    }
}

/* ---------------------------------------------------------------------------- the spectra --- */
static float gauss(float x, float c, float w) { float d = (x - c) / w; return expf(-d * d); }
static float rnd(unsigned *s) { *s = *s * 1664525u + 1013904223u; return (float)(*s >> 8) / 16777216.0f; }

/* wave w's harmonic h (1 ..) for a fundamental of f0 Hz: its amplitude and phase */
static void harmonic(int w, int h, float f0, float *amp, float *ph)
{
    float fh = (float)h, hz = fh * f0, a = 0;
    *ph = 0;
    switch (w) {
    case WV_SAW: case WV_FATSAW: a = 1.0f / fh; break;
    case WV_SQUARE: a = (h & 1) ? 1.0f / fh : 0; break;
    case WV_PULSE25: a = sinf(PI * fh * 0.25f) / fh; *ph = PI * 0.5f; break;
    case WV_PULSE12: a = sinf(PI * fh * 0.125f) / fh; *ph = PI * 0.5f; break;
    case WV_TRIANGLE: a = (h & 1) ? ((h & 2) ? -1.0f : 1.0f) / (fh * fh) : 0; break;
    case WV_SINE: a = h == 1 ? 1.0f : 0; break;
    case WV_SYNSAW: a = (1.0f + 0.45f * sinf(fh * 0.73f)) / fh + (h == 2 ? 0.25f : 0); break;
    case WV_FEEDBACK: a = (1.0f + 1.6f * gauss(fh, 7, 2.5f) + 0.8f * gauss(fh, 15, 4)) / powf(fh, 0.75f); *ph = (h & 1) ? 0 : PI; break;
    case WV_SPECTRUM1: a = ((h & 1) ? 1.0f : 0.35f) / fh * (1.0f + 1.2f * gauss(fh, 4, 1.2f)); break;
    case WV_SPECTRUM2: a = expf(-fh / 14.0f) * (0.4f + gauss(fh, 2.5f, 1.2f) + 0.5f * gauss(fh, 9, 3)); break;
    case WV_SPECTRUM3: a = (h & (h - 1)) == 0 ? 1.0f / sqrtf(fh) : 0.04f / fh; break;      /* the octaves */
    case WV_WIRESTR: a = fabsf(sinf(PI * fh / 7.0f)) / powf(fh, 1.25f) * (1.0f + 0.5f * gauss(hz, 3000, 1500)); break;
    case WV_SYNBASS: a = (h == 2 ? 1.3f : 1.0f) / powf(fh, 1.6f); break;
    case WV_ORGAN: {
        static const float bar[9] = { 0, 1.0f, 0.8f, 0.6f, 0.5f, 0.3f, 0.3f, 0, 0.4f };
        a = h <= 8 ? bar[h] : 0;
        break;
    }
    case WV_ORGAN2: a = h == 1 ? 1.0f : h == 2 ? 0.3f : h == 3 ? 0.9f : h == 4 ? 0.2f : h == 6 ? 0.25f : 0; break;
    case WV_EPIANO: a = (h == 1 ? 1.0f : h == 2 ? 0.22f : h == 3 ? 0.1f : 0.02f / fh) + 0.18f * gauss(hz, 2400, 900) / fh * 4; break;
    case WV_CLAV: a = fabsf(sinf(PI * fh * 0.18f)) / fh * fminf(1.0f, fh / 3.0f) * (1.0f + gauss(hz, 2000, 1200)); break;
    case WV_BELL: {
        static const float p[20] = { 0, 1, 0.6f, 0, 0.5f, 0.2f, 0.35f, 0, 0, 0.25f, 0, 0.2f, 0, 0, 0.15f, 0, 0, 0, 0, 0.1f };
        a = h < 20 ? p[h] : 0;
        break;
    }
    case WV_METAL: {
        static const int k[10] = { 1, 5, 7, 11, 13, 17, 23, 29, 31, 37 };
        static const float v[10] = { 0.4f, 0.7f, 0.6f, 0.8f, 0.5f, 0.6f, 0.5f, 0.4f, 0.3f, 0.3f };
        for (int i = 0; i < 10; i++) if (k[i] == h) a = v[i];
        *ph = (float)h * 1.3f;
        break;
    }
    case WV_GLASS: a = h == 1 ? 1.0f : h == 3 ? 0.2f : h == 4 ? 0.5f : h == 7 ? 0.35f : h == 10 ? 0.3f : h == 13 ? 0.25f : h == 17 ? 0.2f : 0; break;
    case WV_AAH: a = (gauss(hz, 750, 110) + 0.7f * gauss(hz, 1200, 140) + 0.35f * gauss(hz, 2600, 220) + 0.12f * gauss(hz, 3400, 300))
                     / powf(fh, 0.35f) + 0.15f / fh;
        *ph = (float)h * (float)h * 0.7f; break;
    case WV_OOH: a = (gauss(hz, 330, 80) + 0.5f * gauss(hz, 800, 110) + 0.12f * gauss(hz, 2400, 250)) / powf(fh, 0.3f) + 0.12f / fh;
        *ph = (float)h * (float)h * 0.7f; break;
    case WV_BRASS: a = (1.0f + 1.3f * gauss(hz, 1300, 700) + 0.4f * gauss(hz, 3000, 900)) / powf(fh, 0.9f); break;
    case WV_STRINGS: a = (1.0f + 0.6f * gauss(hz, 450, 200) + 0.5f * gauss(hz, 2500, 800)) / powf(fh, 1.05f); *ph = (float)h * 0.9f; break;
    case WV_DIGI1: { unsigned s = 0x9E37u + (unsigned)h * 2654435761u; a = (0.2f + rnd(&s)) / powf(fh, 0.6f); *ph = rnd(&s) * 2 * PI; break; }
    case WV_DIGI2: a = h <= 40 ? ((h % 3 == 0) ? 1.0f : 0.3f) / powf(fh, 0.4f) : 0; break;
    default: a = 0; break;
    }
    *amp = a;
}

void jn_waves_build(void)
{
    if (built) return;
    float *t = (float *)malloc(sizeof(float) * (size_t)JN_NTABLE * WT_LEVELS * WT_LEN);
    float re[WT_LEN], im[WT_LEN];
    for (int w = 0; w < JN_NTABLE; w++) {
        float norm = 0;
        for (int k = 0; k < WT_LEVELS; k++) {
            float top = level_top(k), f0 = top * 0.7071f;
            int H = (int)(19000.0f / top);
            if (H > WT_LEN / 2 - 1) H = WT_LEN / 2 - 1;
            if (H < 1) H = 1;
            memset(re, 0, sizeof re); memset(im, 0, sizeof im);
            for (int h = 1; h <= H; h++) {
                float a, ph;
                harmonic(w, h, f0, &a, &ph);
                /* a sine of phase ph: the real part of a e^{i (ph - pi/2)} */
                re[h] = a * cosf(ph - PI * 0.5f);
                im[h] = a * sinf(ph - PI * 0.5f);
            }
            fft(re, im, WT_LEN, 1);
            float *dst = t + ((size_t)w * WT_LEVELS + (size_t)k) * WT_LEN;
            float dc = 0;
            for (int i = 0; i < WT_LEN; i++) dc += re[i];
            dc /= WT_LEN;
            for (int i = 0; i < WT_LEN; i++) dst[i] = re[i] - dc;
            if (k == 0) for (int i = 0; i < WT_LEN; i++) if (fabsf(dst[i]) > norm) norm = fabsf(dst[i]);
        }
        /* every wave peaks at 1 in its richest copy (the same gain for all its copies) */
        /* (the formant waves: each copy its own gain, or a high AAH, its few harmonics off the formants, would fade) */
        int formant = w == WV_AAH || w == WV_OOH || w == WV_BRASS || w == WV_EPIANO || w == WV_STRINGS || w == WV_CLAV || w == WV_WIRESTR;
        float g = norm > 0 ? 1.0f / norm : 1.0f;
        for (int k = 0; k < WT_LEVELS; k++) {
            float *dst = t + ((size_t)w * WT_LEVELS + (size_t)k) * WT_LEN;
            if (formant) {
                float pk = 0;
                for (int i = 0; i < WT_LEN; i++) if (fabsf(dst[i]) > pk) pk = fabsf(dst[i]);
                g = pk > 0 ? 0.85f / pk : 1.0f;
            }
            for (int i = 0; i < WT_LEN; i++) dst[i] *= g;
        }
    }
    tables = t;
    built = 1;
}
