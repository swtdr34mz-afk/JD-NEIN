/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (JD-NEIN) */
/* The waves. The JD-990's list holds the analogue shapes, the "processed" spectra, its multisampled instruments
 * (pianos, keys, voices, strings, brass, winds, mallets, bells, plucked strings), loops and one-shot attacks. JD-NEIN
 * makes every one of them from a recipe instead of a sample:
 *
 *   TABLE   one cycle from a spectrum (an inverse FFT), one copy per octave with only the harmonics that octave can
 *           play; the instruments' spectra weigh their harmonics by where they fall in Hz, so the formants stay put
 *           (an AAH sung low and high stays an AAH); several detuned voices for the sections and choirs, breath under
 *           the voices and winds, and the attack the sample would carry (bow, hammer, blat, chiff ..)
 *   MODAL   partials that each decay at their own rate - mallets, bells, the tine, cans
 *   PLUCK   a plucked string (its delay line, its loss)
 *   FM      a pair of sines, its index falling - the crystal keys and bells of the time
 *   NOISE   noises, a breath band at the note, the one-shot attacks
 *   ANALOG  analogue oscillators with band-limited edges
 *
 * Built once (the first instance), only read. */
#include "jdn.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

#define PI 3.14159265358979f

/* -------------------------------------------------------------------------------- the spectra --- */
enum {
    SP_SAW, SP_SQUARE, SP_PULSE25, SP_PULSE12, SP_TRI, SP_SINE, SP_SYNSAW, SP_FEEDBACK, SP_SPEC1, SP_SPEC2, SP_SPEC3,
    SP_SPEC4, SP_WIRE, SP_SYNBASS, SP_ORGAN1, SP_ORGAN2, SP_PIPE, SP_EPIANO, SP_CLAV, SP_PIANO, SP_HARPSI, SP_BELLT,
    SP_METAL, SP_GLASS, SP_AAH, SP_OOH, SP_MMH, SP_BRASS, SP_TRUMPET, SP_HORN, SP_SAX, SP_FLUTE, SP_OBOE, SP_CLARI,
    SP_STRINGS, SP_VIOLIN, SP_CELLO, SP_DIGI1, SP_DIGI2, SP_DIGI3, SP_BOWED, SP_VOXBELL,
    NSPEC
};
/* the instruments: each octave copy its own gain (their few harmonics in a high copy lie off the formants) */
static const uint8_t FORMANT[NSPEC] = {
    [SP_WIRE] = 1, [SP_EPIANO] = 1, [SP_CLAV] = 1, [SP_PIANO] = 1, [SP_HARPSI] = 1, [SP_AAH] = 1, [SP_OOH] = 1,
    [SP_MMH] = 1, [SP_BRASS] = 1, [SP_TRUMPET] = 1, [SP_HORN] = 1, [SP_SAX] = 1, [SP_FLUTE] = 1, [SP_OBOE] = 1,
    [SP_CLARI] = 1, [SP_STRINGS] = 1, [SP_VIOLIN] = 1, [SP_CELLO] = 1, [SP_BOWED] = 1, [SP_VOXBELL] = 1,
};

/* ----------------------------------------------------------------------------- the partials --- */
/* MODAL: ratio, level, decay (seconds at C4; the higher, the shorter) */
static const jn_partial_t PT_MARIMBA[] = { { 1, 1, 0.9f }, { 3.93f, 0.35f, 0.18f }, { 9.2f, 0.12f, 0.05f }, { 16.0f, 0.05f, 0.02f } };
static const jn_partial_t PT_VIBE[] = { { 1, 1, 3.5f }, { 4.0f, 0.42f, 1.0f }, { 10.0f, 0.12f, 0.25f }, { 2.0f, 0.04f, 0.6f } };
static const jn_partial_t PT_XYLO[] = { { 1, 1, 0.35f }, { 3.0f, 0.5f, 0.12f }, { 6.0f, 0.22f, 0.05f }, { 9.6f, 0.1f, 0.02f } };
static const jn_partial_t PT_GLOCK[] = { { 1, 1, 2.8f }, { 2.71f, 0.45f, 1.2f }, { 5.15f, 0.25f, 0.5f }, { 8.43f, 0.12f, 0.2f } };
static const jn_partial_t PT_CELESTA[] = { { 1, 1, 1.6f }, { 2.0f, 0.18f, 0.6f }, { 3.98f, 0.12f, 0.3f }, { 7.1f, 0.06f, 0.1f } };
static const jn_partial_t PT_BELL[] = { { 0.5f, 0.55f, 9.0f }, { 1.0f, 1.0f, 5.0f }, { 1.19f, 0.6f, 3.6f }, { 1.5f, 0.45f, 3.0f },
                                        { 2.0f, 0.4f, 2.2f }, { 2.52f, 0.28f, 1.5f }, { 2.67f, 0.22f, 1.2f }, { 3.37f, 0.15f, 0.7f } };
static const jn_partial_t PT_TUBULAR[] = { { 1.0f, 1, 6.0f }, { 2.76f, 0.6f, 3.5f }, { 5.4f, 0.35f, 1.5f }, { 8.93f, 0.2f, 0.6f },
                                           { 13.3f, 0.1f, 0.25f } };
static const jn_partial_t PT_STEEL[] = { { 1, 1, 1.3f }, { 2.0f, 0.55f, 0.9f }, { 3.0f, 0.25f, 0.4f }, { 4.95f, 0.2f, 0.2f },
                                         { 1.5f, 0.1f, 0.5f } };
static const jn_partial_t PT_KALIMBA[] = { { 1, 1, 1.1f }, { 5.9f, 0.3f, 0.08f }, { 13.0f, 0.12f, 0.03f } };
static const jn_partial_t PT_CAN[] = { { 1, 1, 0.5f }, { 1.47f, 0.8f, 0.35f }, { 2.09f, 0.7f, 0.3f }, { 2.56f, 0.5f, 0.25f },
                                       { 3.39f, 0.4f, 0.18f }, { 4.17f, 0.3f, 0.12f }, { 5.24f, 0.25f, 0.08f } };
static const jn_partial_t PT_TINE[] = { { 1, 1, 3.8f }, { 2.0f, 0.08f, 1.5f }, { 7.0f, 0.3f, 0.12f }, { 14.3f, 0.35f, 0.04f } };
static const jn_partial_t PT_GAMELAN[] = { { 1, 1, 4.5f }, { 1.52f, 0.5f, 3.0f }, { 2.77f, 0.4f, 1.8f }, { 3.92f, 0.3f, 1.0f },
                                           { 5.48f, 0.15f, 0.5f }, { 1.007f, 0.6f, 4.5f } };
static const jn_partial_t PT_CRYSTAL[] = { { 1, 1, 4.0f }, { 3.0f, 0.3f, 2.0f }, { 4.12f, 0.4f, 1.6f }, { 7.0f, 0.3f, 0.9f },
                                           { 10.3f, 0.22f, 0.5f }, { 13.0f, 0.15f, 0.3f } };
#define PSET(x) { x, (int)(sizeof x / sizeof x[0]) }
static const struct { const jn_partial_t *p; int n; } PSETS[] = {
    PSET(PT_MARIMBA), PSET(PT_VIBE), PSET(PT_XYLO), PSET(PT_GLOCK), PSET(PT_CELESTA), PSET(PT_BELL), PSET(PT_TUBULAR),
    PSET(PT_STEEL), PSET(PT_KALIMBA), PSET(PT_CAN), PSET(PT_TINE), PSET(PT_GAMELAN), PSET(PT_CRYSTAL),
};
enum { MD_MARIMBA, MD_VIBE, MD_XYLO, MD_GLOCK, MD_CELESTA, MD_BELL, MD_TUBULAR, MD_STEEL, MD_KALIMBA, MD_CAN, MD_TINE,
       MD_GAMELAN, MD_CRYSTAL, NMD };
const jn_partial_t *jn_partials(int set, int *n)
{
    if (set < 0 || set >= NMD) set = 0;
    *n = PSETS[set].n;
    return PSETS[set].p;
}

/* ---------------------------------------------------------------------------------- the list --- */
#define TB(n, r, s, v, at, sp, br) { n, r, WK_TABLE, s, v, at, sp, br, 0, 0, 0, 0 }
#define MO(n, r, s, at, d) { n, r, WK_MODAL, s, 1, at, 0, 0, d, 0, 0, 1 }
#define PL(n, r, at, br, dc, body) { n, r, WK_PLUCK, 0, 1, at, 0, 0, br, dc, body, 1 }
#define FMW(n, r, s, ra, ix, dc) { n, r, WK_FM, s, 1, AT_NONE, 0, 0, ra, ix, dc, 0 }
#define NZ(n, r, s, q, os) { n, r, WK_NOISE, s, 1, AT_NONE, 0, q, 0, 0, 0, os }
#define AN(n, r, s) { n, r, WK_ANALOG, s, 1, AT_NONE, 0, 0, 0, 0, 0, 0 }

const jn_wave_t JN_WAVES[] = {
    /* the synthesizer's own */
    TB("Syn Saw 1", "the bright digital saw", SP_SAW, 1, AT_NONE, 0, 0),
    TB("Syn Saw 2", "a saw with a hollow middle", SP_SYNSAW, 1, AT_NONE, 0, 0),
    TB("Fat Saw", "three saws, detuned", SP_SAW, 3, AT_NONE, 11, 0),
    TB("Super Saw", "seven saws, wide", SP_SAW, 7, AT_NONE, 19, 0),
    TB("Syn Square", "", SP_SQUARE, 1, AT_NONE, 0, 0),
    TB("Fat Square", "", SP_SQUARE, 3, AT_NONE, 9, 0),
    TB("Syn Pulse 1", "25 % duty", SP_PULSE25, 1, AT_NONE, 0, 0),
    TB("Syn Pulse 2", "12 % duty", SP_PULSE12, 1, AT_NONE, 0, 0),
    TB("Triangle", "", SP_TRI, 1, AT_NONE, 0, 0),
    TB("Sine", "", SP_SINE, 1, AT_NONE, 0, 0),
    AN("Analog Saw", "an analogue oscillator, drifting", 0),
    AN("Analog Square", "", 1),
    AN("Analog Pulse", "", 2),
    TB("Syn Bass", "the low end, round", SP_SYNBASS, 1, AT_NONE, 0, 0),
    TB("Feedback", "an overblown oscillator's buzz", SP_FEEDBACK, 1, AT_NONE, 0, 0),
    TB("Spectrum 1", "odd harmonics and a peak", SP_SPEC1, 1, AT_NONE, 0, 0),
    TB("Spectrum 2", "a soft formant", SP_SPEC2, 1, AT_NONE, 0, 0),
    TB("Spectrum 3", "octaves only", SP_SPEC3, 1, AT_NONE, 0, 0),
    TB("Spectrum 4", "every third harmonic", SP_SPEC4, 1, AT_NONE, 0, 0),
    TB("Wire Str", "a thin metallic string", SP_WIRE, 1, AT_PICK, 0, 0),
    TB("Digi Wave 1", "random harmonics", SP_DIGI1, 1, AT_NONE, 0, 0),
    TB("Digi Wave 2", "a buzz in thirds", SP_DIGI2, 1, AT_NONE, 0, 0),
    TB("Digi Wave 3", "a narrow peak, moving up the octaves", SP_DIGI3, 1, AT_NONE, 0, 0),
    TB("Digi Pad", "a spectrum, three voices", SP_SPEC2, 3, AT_NONE, 7, 0),
    /* voices */
    TB("Voice Aah", "a choir singing aah", SP_AAH, 5, AT_VOICE, 9, 0.05f),
    TB("Voice Ooh", "a choir singing ooh", SP_OOH, 5, AT_VOICE, 8, 0.04f),
    TB("Voice Mmh", "humming", SP_MMH, 5, AT_VOICE, 7, 0.02f),
    TB("Solo Vox", "one voice", SP_AAH, 1, AT_VOICE, 0, 0.06f),
    TB("Choir", "a large choir", SP_AAH, 7, AT_VOICE, 13, 0.06f),
    TB("Breath Vox", "a whispered voice", SP_OOH, 3, AT_VOICE, 6, 0.35f),
    TB("Vox Bell", "a voice and a bell in one", SP_VOXBELL, 3, AT_STRIKE, 6, 0.03f),
    /* strings */
    TB("Strings", "a section", SP_STRINGS, 7, AT_BOW, 14, 0.01f),
    TB("Str Ensemble", "a small section", SP_STRINGS, 5, AT_BOW, 10, 0.01f),
    TB("Violin", "one, bowed", SP_VIOLIN, 1, AT_BOW, 0, 0.02f),
    TB("Cello", "one, bowed", SP_CELLO, 1, AT_BOW, 0, 0.02f),
    TB("Bowed Glass", "a bowed bowl", SP_BOWED, 3, AT_BOW, 4, 0.01f),
    PL("Pizz", "strings, plucked", AT_NONE, 0.35f, 0.55f, 1.6f),
    PL("Harp", "", AT_NONE, 0.6f, 3.2f, 1.2f),
    PL("Nylon Gtr", "a nylon string guitar", AT_PICK, 0.45f, 2.2f, 1.4f),
    PL("Steel Gtr", "a steel string guitar", AT_PICK, 0.75f, 2.8f, 1.1f),
    PL("Koto", "", AT_PICK, 0.7f, 1.6f, 0.9f),
    PL("Syn Pluck", "a bright pluck", AT_NONE, 0.9f, 0.9f, 0.6f),
    /* brass and winds */
    TB("Brass", "a section", SP_BRASS, 5, AT_BLAT, 9, 0),
    TB("Trumpet", "", SP_TRUMPET, 1, AT_BLAT, 0, 0.01f),
    TB("French Horn", "", SP_HORN, 3, AT_BLAT, 5, 0.01f),
    TB("Syn Brass", "a synthesizer's brass", SP_SAW, 3, AT_BLAT, 8, 0),
    TB("Sax", "", SP_SAX, 1, AT_REED, 0, 0.03f),
    TB("Flute", "", SP_FLUTE, 1, AT_CHIFF, 0, 0.12f),
    TB("Pan Pipe", "breathy", SP_FLUTE, 1, AT_CHIFF, 0, 0.3f),
    TB("Shakuhachi", "the breath louder than the tone", SP_FLUTE, 1, AT_CHIFF, 0, 0.55f),
    TB("Oboe", "", SP_OBOE, 1, AT_REED, 0, 0.02f),
    TB("Clarinet", "", SP_CLARI, 1, AT_REED, 0, 0.02f),
    /* keys */
    TB("Piano", "an acoustic piano", SP_PIANO, 3, AT_HAMMER, 1.5f, 0),
    TB("E.Piano", "a tine piano's body", SP_EPIANO, 1, AT_TINE, 0, 0),
    MO("Tine", "a tine, struck", MD_TINE, AT_TINE, 1.0f),
    FMW("FM EP", "the FM tine piano", 1, 1.0f, 1.9f, 1.1f),
    FMW("Crystal EP", "a glassy FM piano", 1, 1.0f, 1.3f, 1.8f),
    TB("Clav", "", SP_CLAV, 1, AT_PICK, 0, 0),
    TB("Harpsichord", "", SP_HARPSI, 3, AT_PICK, 2, 0),
    TB("Organ 1", "drawbars", SP_ORGAN1, 1, AT_CLICK, 0, 0),
    TB("Organ 2", "a percussive organ", SP_ORGAN2, 1, AT_CLICK, 0, 0),
    TB("Pipe Organ", "", SP_PIPE, 3, AT_CHIFF, 3, 0.01f),
    /* mallets and bells */
    MO("Marimba", "", MD_MARIMBA, AT_STRIKE, 1.0f),
    MO("Vibes", "", MD_VIBE, AT_STRIKE, 1.0f),
    MO("Xylo", "", MD_XYLO, AT_STRIKE, 1.0f),
    MO("Glocken", "", MD_GLOCK, AT_STRIKE, 1.0f),
    MO("Celesta", "", MD_CELESTA, AT_STRIKE, 1.0f),
    MO("Bell", "a church bell", MD_BELL, AT_STRIKE, 1.0f),
    MO("Tubular", "", MD_TUBULAR, AT_STRIKE, 1.0f),
    MO("Steel Drum", "", MD_STEEL, AT_STRIKE, 1.0f),
    MO("Kalimba", "", MD_KALIMBA, AT_STRIKE, 1.0f),
    MO("Gamelan", "", MD_GAMELAN, AT_STRIKE, 1.0f),
    MO("Crystal", "a struck glass", MD_CRYSTAL, AT_STRIKE, 1.0f),
    MO("Can", "a tin can, hit", MD_CAN, AT_STRIKE, 1.0f),
    FMW("FM Bell", "an FM bell", 2, 3.5f, 3.2f, 2.2f),
    FMW("Glass Bell", "glass, FM", 3, 7.0f, 1.4f, 3.0f),
    TB("Bell Wave", "a bell's spectrum, sustained", SP_BELLT, 1, AT_STRIKE, 0, 0),
    TB("Metal Wave", "inharmonic, sustained", SP_METAL, 1, AT_STRIKE, 0, 0),
    TB("Glass Wave", "glass, sustained", SP_GLASS, 1, AT_STRIKE, 0, 0),
    /* noises and attacks */
    NZ("White Noise", "", 0, 0, 0),
    NZ("Pink Noise", "", 1, 0, 0),
    NZ("Breath", "a breath at the note", 2, 0.25f, 0),
    NZ("Wind", "a slowly moving band", 6, 0.4f, 0),
    NZ("Metal Noise", "a cymbal's shimmer", 7, 0, 0),
    NZ("Pick", "a pick's click (one shot)", 3, 0, 1),
    NZ("Hammer", "a hammer's thump (one shot)", 4, 0, 1),
    NZ("Chiff", "a pipe's chiff (one shot)", 5, 0.5f, 1),
    NZ("Scrape", "a bow's scrape (one shot)", 8, 0.8f, 1),
    NZ("Clap", "hands (one shot)", 9, 0, 1),
};
const int JN_NWAVE = (int)(sizeof JN_WAVES / sizeof JN_WAVES[0]);

/* ------------------------------------------------------------------------------------ tables --- */
static float *tables = 0;                  /* [NSPEC][WT_LEVELS][WT_LEN] */
static int built = 0;
static float level_top(int k) { return 40.0f * (float)(1 << k); }

const float *jn_table(int spec, int level)
{
    if (spec < 0 || spec >= NSPEC) spec = 0;
    if (level < 0) level = 0;
    if (level >= WT_LEVELS) level = WT_LEVELS - 1;
    return tables + ((size_t)spec * WT_LEVELS + (size_t)level) * WT_LEN;
}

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

static float gauss(float x, float c, float w) { float d = (x - c) / w; return expf(-d * d); }
static float rnd(unsigned *s) { *s = *s * 1664525u + 1013904223u; return (float)(*s >> 8) / 16777216.0f; }
/* a vowel: its formants (Hz, width, level) over a gently falling source */
static float vowel(float hz, float fh, const float *f, int n, float tilt)
{
    float a = 0;
    for (int i = 0; i < n; i++) a += f[3 * i + 2] * gauss(hz, f[3 * i], f[3 * i + 1]);
    return a / powf(fh, tilt) + 0.08f / fh;
}

static void harmonic(int w, int h, float f0, float *amp, float *ph)
{
    float fh = (float)h, hz = fh * f0, a = 0;
    *ph = 0;
    switch (w) {
    case SP_SAW: a = 1.0f / fh; break;
    case SP_SQUARE: a = (h & 1) ? 1.0f / fh : 0; break;
    case SP_PULSE25: a = sinf(PI * fh * 0.25f) / fh; *ph = PI * 0.5f; break;
    case SP_PULSE12: a = sinf(PI * fh * 0.125f) / fh; *ph = PI * 0.5f; break;
    case SP_TRI: a = (h & 1) ? ((h & 2) ? -1.0f : 1.0f) / (fh * fh) : 0; break;
    case SP_SINE: a = h == 1 ? 1.0f : 0; break;
    case SP_SYNSAW: a = (1.0f + 0.45f * sinf(fh * 0.73f)) / fh + (h == 2 ? 0.25f : 0); break;
    case SP_FEEDBACK: a = (1.0f + 1.6f * gauss(fh, 7, 2.5f) + 0.8f * gauss(fh, 15, 4)) / powf(fh, 0.75f); *ph = (h & 1) ? 0 : PI; break;
    case SP_SPEC1: a = ((h & 1) ? 1.0f : 0.35f) / fh * (1.0f + 1.2f * gauss(fh, 4, 1.2f)); break;
    case SP_SPEC2: a = expf(-fh / 14.0f) * (0.4f + gauss(fh, 2.5f, 1.2f) + 0.5f * gauss(fh, 9, 3)); break;
    case SP_SPEC3: a = (h & (h - 1)) == 0 ? 1.0f / sqrtf(fh) : 0.04f / fh; break;
    case SP_SPEC4: a = (h == 1 ? 1.0f : h % 3 == 0 ? 0.8f : 0.05f) / powf(fh, 0.7f); break;
    case SP_WIRE: a = fabsf(sinf(PI * fh / 7.0f)) / powf(fh, 1.25f) * (1.0f + 0.5f * gauss(hz, 3000, 1500)); break;
    case SP_SYNBASS: a = (h == 2 ? 1.3f : 1.0f) / powf(fh, 1.6f); break;
    case SP_ORGAN1: {
        static const float bar[9] = { 0, 1.0f, 0.8f, 0.6f, 0.5f, 0.3f, 0.3f, 0, 0.4f };
        a = h <= 8 ? bar[h] : 0;
        break;
    }
    case SP_ORGAN2: a = h == 1 ? 1.0f : h == 2 ? 0.3f : h == 3 ? 0.9f : h == 4 ? 0.2f : h == 6 ? 0.25f : 0; break;
    case SP_PIPE: a = (1.0f / powf(fh, 1.2f)) * ((h & 1) ? 1.0f : 0.6f) * (1.0f + 0.4f * gauss(hz, 1500, 700)); break;
    case SP_EPIANO: a = (h == 1 ? 1.0f : h == 2 ? 0.22f : h == 3 ? 0.1f : 0.02f / fh) + 0.18f * gauss(hz, 2400, 900) / fh * 4; break;
    case SP_CLAV: a = fabsf(sinf(PI * fh * 0.18f)) / fh * fminf(1.0f, fh / 3.0f) * (1.0f + gauss(hz, 2000, 1200)); break;
    case SP_PIANO: a = (1.0f / powf(fh, 1.1f)) * fabsf(sinf(PI * fh / 8.3f) + 0.25f) * (1.0f + 0.6f * gauss(hz, 900, 500)) * expf(-hz / 7000.0f);
        *ph = fh * 0.4f; break;
    case SP_HARPSI: a = fabsf(sinf(PI * fh * 0.11f)) / powf(fh, 0.75f) * (1.0f + 0.7f * gauss(hz, 2500, 1300)); break;
    case SP_BELLT: {
        static const float p[20] = { 0, 1, 0.6f, 0, 0.5f, 0.2f, 0.35f, 0, 0, 0.25f, 0, 0.2f, 0, 0, 0.15f, 0, 0, 0, 0, 0.1f };
        a = h < 20 ? p[h] : 0;
        break;
    }
    case SP_METAL: {
        static const int k[10] = { 1, 5, 7, 11, 13, 17, 23, 29, 31, 37 };
        static const float v[10] = { 0.4f, 0.7f, 0.6f, 0.8f, 0.5f, 0.6f, 0.5f, 0.4f, 0.3f, 0.3f };
        for (int i = 0; i < 10; i++) if (k[i] == h) a = v[i];
        *ph = fh * 1.3f;
        break;
    }
    case SP_GLASS: a = h == 1 ? 1.0f : h == 3 ? 0.2f : h == 4 ? 0.5f : h == 7 ? 0.35f : h == 10 ? 0.3f : h == 13 ? 0.25f : h == 17 ? 0.2f : 0; break;
    case SP_AAH: { static const float f[] = { 750, 110, 1, 1200, 140, 0.7f, 2600, 220, 0.35f, 3400, 300, 0.12f };
        a = vowel(hz, fh, f, 4, 0.35f); *ph = fh * fh * 0.7f; break; }
    case SP_OOH: { static const float f[] = { 330, 80, 1, 800, 110, 0.5f, 2400, 250, 0.12f };
        a = vowel(hz, fh, f, 3, 0.3f); *ph = fh * fh * 0.7f; break; }
    case SP_MMH: { static const float f[] = { 250, 90, 1, 1900, 300, 0.05f };
        a = vowel(hz, fh, f, 2, 0.8f); *ph = fh * fh * 0.5f; break; }
    case SP_VOXBELL: { static const float f[] = { 600, 120, 1, 1050, 150, 0.6f, 2500, 250, 0.3f };
        a = vowel(hz, fh, f, 3, 0.4f) + (h == 3 || h == 7 || h == 12 ? 0.35f : 0); *ph = fh * fh * 0.6f; break; }
    case SP_BRASS: a = (1.0f + 1.3f * gauss(hz, 1300, 700) + 0.4f * gauss(hz, 3000, 900)) / powf(fh, 0.9f); break;
    case SP_TRUMPET: a = (1.0f + 1.8f * gauss(hz, 1400, 600) + 0.8f * gauss(hz, 2800, 900)) / powf(fh, 0.7f); break;
    case SP_HORN: a = (1.0f + 1.2f * gauss(hz, 500, 250)) / powf(fh, 1.5f); break;
    case SP_SAX: a = (1.0f + 1.4f * gauss(hz, 650, 300) + 0.9f * gauss(hz, 1900, 600)) / powf(fh, 0.8f) * ((h & 1) ? 1.0f : 0.8f); break;
    case SP_FLUTE: a = h == 1 ? 1.0f : h == 2 ? 0.38f : h == 3 ? 0.14f : h == 4 ? 0.06f : 0.02f / fh; break;
    case SP_OBOE: a = (0.3f + 1.6f * gauss(hz, 1150, 400) + 0.7f * gauss(hz, 2900, 800)) / powf(fh, 0.6f); break;
    case SP_CLARI: a = ((h & 1) ? 1.0f : 0.07f) / powf(fh, 0.9f) * (1.0f + 0.6f * gauss(hz, 1500, 600)); break;
    case SP_STRINGS: a = (1.0f + 0.6f * gauss(hz, 450, 200) + 0.5f * gauss(hz, 2500, 800)) / powf(fh, 1.05f); *ph = fh * 0.9f; break;
    case SP_VIOLIN: a = (0.6f + 0.9f * gauss(hz, 500, 150) + 1.1f * gauss(hz, 2800, 700) + 0.5f * gauss(hz, 4500, 900)) / powf(fh, 0.9f);
        *ph = fh * 1.1f; break;
    case SP_CELLO: a = (1.0f + 1.0f * gauss(hz, 250, 90) + 0.6f * gauss(hz, 1400, 500)) / powf(fh, 1.0f); *ph = fh * 0.8f; break;
    case SP_BOWED: a = h == 1 ? 1.0f : h == 2 ? 0.12f : h == 3 ? 0.35f : h == 5 ? 0.2f : h == 8 ? 0.1f : 0.01f / fh; break;
    case SP_DIGI1: { unsigned s = 0x9E37u + (unsigned)h * 2654435761u; a = (0.2f + rnd(&s)) / powf(fh, 0.6f); *ph = rnd(&s) * 2 * PI; break; }
    case SP_DIGI2: a = h <= 40 ? ((h % 3 == 0) ? 1.0f : 0.3f) / powf(fh, 0.4f) : 0; break;
    case SP_DIGI3: a = 0.15f / fh + gauss(fh, 11, 1.5f) + 0.6f * gauss(fh, 23, 2); break;
    default: a = 0; break;
    }
    *amp = a;
}

void jn_waves_build(void)
{
    if (built) return;
    float *t = (float *)malloc(sizeof(float) * (size_t)NSPEC * WT_LEVELS * WT_LEN);
    float re[WT_LEN], im[WT_LEN];
    for (int w = 0; w < NSPEC; w++) {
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
        float g = norm > 0 ? 1.0f / norm : 1.0f;
        for (int k = 0; k < WT_LEVELS; k++) {
            float *dst = t + ((size_t)w * WT_LEVELS + (size_t)k) * WT_LEN;
            if (FORMANT[w]) {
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

/* ------------------------------------------------------------------------- the user's waves --- */
jn_user_t *jn_user_new(const float *data, int len, float sr, int ls, int le)
{
    if (!data || len < 2) return 0;
    jn_user_t *w = (jn_user_t *)calloc(1, sizeof *w);
    if (!w) return 0;
    w->sr = sr > 0 ? sr : 44100.0f;
    if (len <= 4096) {
        /* a single cycle: its spectrum, then a table per octave with only the harmonics that fit under 19 kHz */
        w->cycle = 1;
        w->tab = (float *)malloc(sizeof(float) * WT_LEVELS * WT_LEN);
        static float re0[WT_LEN], im0[WT_LEN];
        float re[WT_LEN], im[WT_LEN];
        for (int i = 0; i < WT_LEN; i++) {          /* (resampled to the table's length: linear, then the spectrum cuts) */
            float x = (float)i * (float)len / (float)WT_LEN;
            int a = (int)x; float f = x - (float)a;
            re0[i] = data[a % len] + (data[(a + 1) % len] - data[a % len]) * f;
            im0[i] = 0;
        }
        fft(re0, im0, WT_LEN, 0);
        float norm = 0;
        for (int k = 0; k < WT_LEVELS; k++) {
            int H = (int)(19000.0f / level_top(k));
            if (H > WT_LEN / 2 - 1) H = WT_LEN / 2 - 1;
            if (H < 1) H = 1;
            memset(re, 0, sizeof re); memset(im, 0, sizeof im);
            for (int h = 1; h <= H; h++) { re[h] = re0[h]; im[h] = im0[h]; re[WT_LEN - h] = re0[WT_LEN - h]; im[WT_LEN - h] = im0[WT_LEN - h]; }
            fft(re, im, WT_LEN, 1);
            float *dst = w->tab + (size_t)k * WT_LEN;
            for (int i = 0; i < WT_LEN; i++) dst[i] = re[i];
            if (k == 0) for (int i = 0; i < WT_LEN; i++) if (fabsf(dst[i]) > norm) norm = fabsf(dst[i]);
        }
        float g = norm > 1e-6f ? 1.0f / norm : 1.0f;
        for (int i = 0; i < WT_LEVELS * WT_LEN; i++) w->tab[i] *= g;
    } else {
        w->smp = (float *)malloc(sizeof(float) * (size_t)(len + 2));
        float pk = 0;
        for (int i = 0; i < len; i++) if (fabsf(data[i]) > pk) pk = fabsf(data[i]);
        float g = pk > 1e-6f ? 1.0f / pk : 1.0f;
        for (int i = 0; i < len; i++) w->smp[i] = data[i] * g;
        w->smp[len] = w->smp[len + 1] = 0;
        w->len = len;
        w->loop_start = ls >= 0 && ls < len ? ls : 0;
        w->loop_end = le > w->loop_start + 16 && le <= len ? le : 0;
    }
    return w;
}
void jn_user_free(jn_user_t *w)
{
    if (!w) return;
    free(w->tab); free(w->smp); free(w);
}
int jn_user_is_cycle(const jn_user_t *w) { return w && w->cycle; }
