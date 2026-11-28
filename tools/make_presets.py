#!/usr/bin/env python3
# SPDX-License-Identifier: MPL-2.0
# Copyright (C) 2026 swtdr34mz (JD-NEIN)
# The factory patches, written in the units the display shows (seconds, Hz, semitones, -50..+50), turned into
# dsp/presets.c (the sliders' 0..1, as dsp/curves.h has them).     python3 tools/make_presets.py > dsp/presets.c
import math

def ln(x): return math.log(x)
def clamp(v): return max(0.0, min(1.0, v))
def time(t): return 0.0 if t <= 0 else clamp(ln(t / 0.001) / ln(20000))
def cutoff(hz): return clamp(ln(hz / 20) / ln(1000))
def coarse(st): return clamp(st / 96 + 0.5)
def fine(ct): return clamp(ct / 100 + 0.5)
def bip(x): return clamp(x / 2 + 0.5)                 # -1 .. 1
def bip2(x): return clamp(0.5 + math.copysign(math.sqrt(abs(x)), x) / 2)
def lvl50(x): return bip(x / 50)                      # -50 .. +50
def lfo_rate(hz): return clamp(ln(hz / 0.05) / ln(600))
def lfo_delay(s): return 0.0 if s <= 0 else clamp(ln(s / 0.002) / ln(2500))
def note(n): return clamp(n / 127)
def porta(s): return clamp(ln(s / 0.002) / ln(5000))
def ch_rate(hz): return clamp(ln(hz / 0.1) / ln(100))
def ch_delay(s): return clamp(math.sqrt(max(0, s - 0.0005) / 0.0495))
def rv_time(s): return clamp(ln(s / 0.1) / ln(200))
def ph_manual(hz): return clamp(ln(hz / 50) / ln(160))
def ph_rate(hz): return clamp(ln(hz / 0.05) / ln(200))
def eq_mid(hz): return clamp(ln(hz / 200) / ln(40))
def db(d): return clamp(d / 30 + 0.5)

WAVES = ["SAW", "SQUARE", "PULSE 25", "PULSE 12", "TRIANGLE", "SINE", "SYN SAW", "FAT SAW", "FEEDBACK",
         "SPECTRUM 1", "SPECTRUM 2", "SPECTRUM 3", "WIRE STR", "SYN BASS", "ORGAN", "ORGAN 2", "E.PIANO", "CLAV",
         "BELL", "METAL", "GLASS", "AAH", "OOH", "BRASS", "STRINGS", "DIGI 1", "DIGI 2",
         "NOISE", "PINK NOISE", "BREATH", "PICK", "HAMMER", "CHIFF"]
KF = [-100, -50, -20, -10, -5, 0, 10, 20, 30, 40, 50, 70, 100, 120, 150, 200]
FMODE = {"LPF": 0, "BPF": 1, "HPF": 2}
LWAVE = {"TRI": 0, "SAW": 1, "SQU": 2, "S/H": 3, "RND": 4}
LOFS = {"+": 0, "0": 1, "-": 2}
CSRC = {"OFF": 0, "MOD": 1, "AFTER": 2, "EXP": 3, "VELO": 4}
CDST = {"PITCH": 0, "CUTOFF": 1, "RES": 2, "LEVEL": 3, "PLFO1": 4, "PLFO2": 5, "FLFO": 6, "ALFO": 7}
STRUCT = {"MIX": 0, "SYNC": 1, "RING": 2, "SYNC+RING": 3, "X-MOD": 4}
DS = {"MELLOW DRIVE": 0, "OVERDRIVE": 1, "CRY DRIVE": 2, "MELLOW DIST": 3, "LIGHT DIST": 4, "FAT DIST": 5, "FUZZ DIST": 6}
RV = {"ROOM 1": 0, "ROOM 2": 1, "HALL 1": 2, "HALL 2": 3, "HALL 3": 4, "HALL 4": 5, "GATE": 6, "REVERSE": 7,
      "FLYING 1": 8, "FLYING 2": 9}
BDN = [0, 1, 2, 3, 4, 5, 7, 12, 24, 36, 48]
BUP = [0, 1, 2, 3, 4, 5, 7, 12]
BDIR = {"LOWER": 0, "UPPER": 1, "BOTH": 2}

def kf(pct): return float(KF.index(pct))

def tone(t, d):
    """one tone's settings -> [(C name, value)]"""
    out = [("TP_ON", 1.0)]
    def s(name, v): out.append((name, float(v)))
    for k, v in d.items():
        if k == "wave": s("TP_WAVE", WAVES.index(v))
        elif k == "coarse": s("TP_COARSE", coarse(v))
        elif k == "fine": s("TP_FINE", fine(v))
        elif k == "random": s("TP_RANDOM", clamp(math.sqrt(v / 1200)))
        elif k == "kf": s("TP_PKF", kf(v))
        elif k == "bender": s("TP_BENDER", 1 if v else 0)
        elif k == "plfo1": s("TP_P_LFO1", bip2(v / 24))
        elif k == "plfo2": s("TP_P_LFO2", bip2(v / 24))
        elif k == "pe":                                   # (depth semitones, L0, T1, L1, T2, T3, L3): levels -1..1
            dep, l0, t1, l1, t2, t3, l3 = v
            s("TP_PE_DEPTH", bip2(dep / 36)); s("TP_PE_L0", bip(l0)); s("TP_PE_T1", time(t1)); s("TP_PE_L1", bip(l1))
            s("TP_PE_T2", time(t2)); s("TP_PE_T3", time(t3)); s("TP_PE_L3", bip(l3))
        elif k == "pevelo": s("TP_PE_VELO", lvl50(v))
        elif k == "fmode": s("TP_F_MODE", FMODE[v])
        elif k == "cutoff": s("TP_CUTOFF", cutoff(v))
        elif k == "res": s("TP_RES", v)
        elif k == "fkf": s("TP_F_KF", kf(v))
        elif k == "flfo": sel, o = v; s("TP_F_LFOSEL", sel - 1); s("TP_F_LFO", bip2(o / 4))
        elif k == "fenv": s("TP_F_ENV", bip2(v / 8))
        elif k == "fvelo": s("TP_F_VELO", lvl50(v))
        elif k == "fe":                                   # (T1, L1, T2, L2, T3, SUS, T4, L4): levels 0..1
            t1, l1, t2, l2, t3, su, t4, l4 = v
            s("TP_FE_T1", time(t1)); s("TP_FE_L1", l1); s("TP_FE_T2", time(t2)); s("TP_FE_L2", l2)
            s("TP_FE_T3", time(t3)); s("TP_FE_SUS", su); s("TP_FE_T4", time(t4)); s("TP_FE_L4", l4)
        elif k == "fetkf": s("TP_FE_TKF", lvl50(v))
        elif k == "level": s("TP_LEVEL", v)
        elif k == "velo": s("TP_VELO", lvl50(v))
        elif k == "bias": d_, pt, lv = v; s("TP_BIAS_DIR", BDIR[d_]); s("TP_BIAS_PT", note(pt)); s("TP_BIAS_LVL", bip(lv / 6))
        elif k == "pan": s("TP_PAN", lvl50(v))
        elif k == "pankf": s("TP_PAN_KF", lvl50(v))
        elif k == "alfo": sel, a = v; s("TP_A_LFOSEL", sel - 1); s("TP_A_LFO", bip(a))
        elif k == "ae":                                   # (T1, L1, T2, L2, T3, SUS, T4)
            t1, l1, t2, l2, t3, su, t4 = v
            s("TP_AE_T1", time(t1)); s("TP_AE_L1", l1); s("TP_AE_T2", time(t2)); s("TP_AE_L2", l2)
            s("TP_AE_T3", time(t3)); s("TP_AE_SUS", su); s("TP_AE_T4", time(t4))
        elif k == "aetkf": s("TP_AE_TKF", lvl50(v))
        elif k in ("lfo1", "lfo2"):                       # (wave, Hz, delay s, fade s (+in -out), offset, key trigger)
            p = "TP_L1_" if k == "lfo1" else "TP_L2_"
            w, hz, dl, fd, of, key = v
            s(p + "WAVE", LWAVE[w]); s(p + "RATE", lfo_rate(hz)); s(p + "DELAY", lfo_delay(dl)); s(p + "FADE", bip(fd / 5))
            s(p + "OFS", LOFS[of]); s(p + "KEY", 1 if key else 0)
        elif k in ("c1", "c2"):                           # (source, destination, depth -1..1)
            p = "TP_C1_" if k == "c1" else "TP_C2_"
            src, dst, a = v
            s(p + "SRC", CSRC[src]); s(p + "DST", CDST[dst]); s(p + "AMT", bip(a))
        elif k == "keys": lo, hi = v; s("TP_KEY_LO", note(lo)); s("TP_KEY_HI", note(hi))
        else: raise KeyError(k)
    return [("TP(%d, %s)" % (t, n), v) for n, v in out]

def common(d):
    out = []
    def s(name, v): out.append((name, float(v)))
    for k, v in d.items():
        if k == "level": s("P_LEVEL", v)
        elif k == "octave": s("P_OCTAVE", v + 2)
        elif k == "solo": s("P_KEYMODE", 1); s("P_LEGATO", 1 if v == "legato" else 0)
        elif k == "porta": s("P_PORTA", 1); s("P_PORTA_TIME", porta(v))
        elif k == "bend": dn, up = v; s("P_BEND_DN", BDN.index(dn)); s("P_BEND_UP", BUP.index(up))
        elif k == "atbend": s("P_AT_BEND", bip(v / 12))
        elif k == "analog": s("P_ANALOG", v)
        elif k == "ab": s("P_STRUCT_AB", STRUCT[v])
        elif k == "cd": s("P_STRUCT_CD", STRUCT[v])
        elif k == "eq":                                   # (low dB, mid Hz, mid dB, high dB)
            lo, mf, md, hi = v
            s("P_EQ_LOW", db(lo)); s("P_EQ_MIDF", eq_mid(mf)); s("P_EQ_MID", db(md)); s("P_EQ_HIGH", db(hi))
        elif k == "seq": s("P_A_SEQ", v)
        elif k == "ds": t, dr, lv = v; s("P_DS_ON", 1); s("P_DS_TYPE", DS[t]); s("P_DS_DRIVE", dr); s("P_DS_LEVEL", lv)
        elif k == "ph":                                   # (manual Hz, rate Hz, depth, resonance, mix)
            m, r, de, re, mx = v
            s("P_PH_ON", 1); s("P_PH_MANUAL", ph_manual(m)); s("P_PH_RATE", ph_rate(r)); s("P_PH_DEPTH", de); s("P_PH_RES", re); s("P_PH_MIX", mx)
        elif k == "sp":                                   # (eight bands dB, width)
            bands, w = v
            s("P_SP_ON", 1)
            for i, b in enumerate(bands): s("P_SP_B%d" % (i + 1), db(b))
            s("P_SP_WIDTH", w)
        elif k == "eh": se, mx = v; s("P_EH_ON", 1); s("P_EH_SENS", se); s("P_EH_MIX", mx)
        elif k == "ch":                                   # (rate Hz, depth, delay s, feedback -1..1, level), or None: off
            if v is None: s("P_CH_ON", 0); continue
            r, de, dl, fb, lv = v
            s("P_CH_ON", 1); s("P_CH_RATE", ch_rate(r)); s("P_CH_DEPTH", de); s("P_CH_DELAY", ch_delay(dl)); s("P_CH_FB", bip(fb)); s("P_CH_LEVEL", lv)
        elif k == "dl":                                   # (centre s, left s, right s, feedback -1..1, level)
            c, l, r, fb, lv = v
            s("P_DL_ON", 1); s("P_DL_MID", c / 1.2); s("P_DL_LEFT", l / 1.2); s("P_DL_RIGHT", r / 1.2); s("P_DL_FB", bip(fb)); s("P_DL_LEVEL", lv)
        elif k == "rv":                                   # (type, pre s, early, time s, hf damp, level), or None: off
            if v is None: s("P_RV_ON", 0); continue
            t, pre, er, tm, hf, lv = v
            s("P_RV_ON", 1); s("P_RV_TYPE", RV[t]); s("P_RV_PRE", pre / 0.12); s("P_RV_ER", er); s("P_RV_TIME", rv_time(tm)); s("P_RV_HF", hf); s("P_RV_LEVEL", lv)
        else: raise KeyError(k)
    return out

# common envelopes (TVA)
ORGAN_A = (0, 1, 0, 1, 0, 1, 0.03)
PAD_A = (1.2, 1, 1.5, 0.9, 2, 0.85, 2.5)

# each patch's loudness evened out (measured by tests/demo.c: the PATCH LEVEL that brings it near the others)
LOUD = {'Glass Cathedral': 1.27, 'Nein Strings': 1.176, 'Analog Dawn': 1.8, 'Vox Horizon': 1.096, 'Polar Sweep': 0.69, 'Warm Blanket': 0.972, 'Digital Mist': 1.6, 'Spectral Choir': 1.5, 'Tine Piano': 0.941, 'Crystal Rhodes': 1.309, 'Pizzicato Pop': 1.333, 'Clavinet Nein': 1.026, 'Organ 990': 0.577, 'Toy Box': 1.8, 'Ring Bass': 0.467, 'Sync Bass': 1.6, 'Fat Sub': 0.836, 'Pluck Bass': 0.681, 'Digi Bass': 1.8, 'Sync Lead': 1.198, 'Square Lead': 1.5, 'Ring Lead': 0.98, 'Fuzz Lead': 0.5, 'Flute Breath': 0.856, 'JD Brass': 1.136, 'Synth Brass': 1.488, 'Bell Garden': 0.678, 'Metal Rain': 0.749, 'Ice Bells': 0.471, 'Noise Storm': 1.6, 'Wind Chimes': 1.8, 'Space Ship': 1.5, 'Gated Hit': 0.769, 'Reverse Pad': 1.6, 'Pulse Seq': 1.379, 'Split Bass/Pad': 1.152, 'Velocity Layer': 1.5, 'Spectrum Keys': 0.797, 'Enhanced Pluck': 1.311, 'Feedback Lead': 0.729, 'Pad Swell 4Tone': 1.6}

P = []
def patch(name, cat, c, *tones):
    assert len(name) <= 16, name
    if name in LOUD and "level" not in c:
        c = dict(c); c["level"] = min(1.0, 0.8 * math.sqrt(LOUD[name]))
    P.append((name, cat, c, tones))

patch("INIT", "INIT", {}, {})

# --- pads
patch("Glass Cathedral", "PAD",
      {"rv": ("HALL 3", 0.03, 0.5, 5.5, 0.35, 0.42), "ch": (0.35, 0.55, 0.012, 0.1, 0.55), "analog": 0.25},
      {"wave": "SPECTRUM 2", "cutoff": 2400, "res": 0.15, "fkf": 50, "fenv": 1.0, "fe": (1.8, 1, 2.5, 0.6, 3, 0.5, 3, 0),
       "ae": (1.6, 1, 2, 0.9, 3, 0.85, 3.2), "level": 0.8, "pan": -18, "lfo1": ("TRI", 5.2, 0.8, 1.5, "0", True), "plfo1": 0.12},
      {"wave": "GLASS", "coarse": 12, "cutoff": 9000, "ae": (0.002, 1, 1.4, 0.35, 2.5, 0.2, 2.8), "level": 0.62, "velo": 25, "pan": 22},
      {"wave": "STRINGS", "cutoff": 3200, "fkf": 30, "ae": (2.2, 1, 2, 0.9, 2, 0.85, 3.5), "level": 0.6, "fine": 6, "pankf": 15})
patch("Nein Strings", "PAD",
      {"rv": ("HALL 2", 0.02, 0.5, 3.2, 0.4, 0.34), "ch": (0.45, 0.5, 0.01, 0.0, 0.5), "eq": (2, 1200, -2, 1)},
      {"wave": "STRINGS", "cutoff": 3800, "res": 0.1, "fkf": 50, "fvelo": 20, "fenv": 0.8, "fe": (0.5, 1, 1, 0.7, 2, 0.6, 1.2, 0.2),
       "ae": (0.55, 1, 1.5, 0.92, 2, 0.9, 1.4), "velo": 20, "lfo1": ("TRI", 5.5, 0.6, 1.2, "0", True), "plfo1": 0.1, "pan": -20,
       "c1": ("MOD", "PLFO1", 0.35)},
      {"wave": "SYN SAW", "fine": 7, "cutoff": 2600, "fkf": 50, "ae": (0.7, 1, 1.5, 0.9, 2, 0.88, 1.5), "level": 0.62, "pan": 20})
patch("Analog Dawn", "PAD",
      {"analog": 0.6, "ph": (700, 0.18, 0.7, 0.45, 0.45), "rv": ("HALL 1", 0.02, 0.5, 2.8, 0.45, 0.3), "ch": (0.4, 0.5, 0.01, 0, 0.4)},
      {"wave": "FAT SAW", "cutoff": 500, "res": 0.35, "fkf": 50, "fenv": 3.0, "fe": (2.5, 1, 3, 0.5, 2, 0.45, 2.5, 0.1),
       "ae": (0.8, 1, 2, 0.9, 2, 0.88, 2.2), "level": 0.72},
      {"wave": "SAW", "coarse": -12, "fine": -5, "cutoff": 700, "res": 0.2, "fenv": 2.0, "fe": (2.5, 1, 3, 0.5, 2, 0.45, 2.5, 0.1),
       "ae": (0.9, 1, 2, 0.9, 2, 0.88, 2.2), "level": 0.55})
patch("Vox Horizon", "PAD",
      {"rv": ("HALL 4", 0.04, 0.5, 6.5, 0.3, 0.42), "ch": (0.3, 0.6, 0.014, 0.1, 0.55)},
      {"wave": "AAH", "cutoff": 6000, "ae": (1.0, 1, 2, 0.9, 2, 0.88, 3), "lfo1": ("TRI", 5.0, 0.9, 1.2, "0", True), "plfo1": 0.15,
       "pan": -15, "level": 0.8},
      {"wave": "OOH", "coarse": 12, "fine": 4, "cutoff": 4000, "ae": (1.5, 1, 2, 0.85, 2, 0.8, 3), "level": 0.55, "pan": 18},
      {"wave": "BREATH", "cutoff": 3000, "fmode": "BPF", "res": 0.3, "ae": (1.2, 1, 2, 0.6, 2, 0.5, 2), "level": 0.32})
patch("Polar Sweep", "PAD",
      {"rv": ("FLYING 1", 0.03, 0.5, 5.0, 0.3, 0.4), "dl": (0.42, 0.28, 0.56, 0.35, 0.22)},
      {"wave": "SAW", "fmode": "BPF", "cutoff": 900, "res": 0.55, "flfo": (2, 2.2), "lfo2": ("TRI", 0.09, 0, 0, "0", False),
       "ae": (1.5, 1, 2, 0.9, 2, 0.9, 3.0), "level": 0.85, "pan": -25},
      {"wave": "SQUARE", "coarse": -12, "cutoff": 1400, "res": 0.2, "flfo": (2, -1.5), "lfo2": ("TRI", 0.09, 0, 0, "0", False),
       "ae": (1.8, 1, 2, 0.9, 2, 0.9, 3.0), "level": 0.55, "pan": 25})
patch("Warm Blanket", "PAD",
      {"rv": ("HALL 2", 0.02, 0.4, 3.5, 0.6, 0.3), "ch": (0.25, 0.6, 0.015, 0, 0.55), "analog": 0.35, "eq": (3, 2000, -2, -3)},
      {"wave": "TRIANGLE", "cutoff": 4000, "ae": (0.9, 1, 2, 0.9, 2, 0.9, 2.5), "level": 0.8},
      {"wave": "SYN SAW", "fine": -6, "cutoff": 1200, "fkf": 50, "fenv": 1.0, "fe": (1.5, 1, 2, 0.6, 2, 0.5, 2, 0),
       "ae": (1.2, 1, 2, 0.9, 2, 0.88, 2.5), "level": 0.58})
patch("Digital Mist", "PAD",
      {"rv": ("HALL 3", 0.05, 0.5, 6, 0.3, 0.4), "dl": (0.5, 0.375, 0.625, 0.4, 0.25)},
      {"wave": "DIGI 1", "cutoff": 2200, "res": 0.4, "flfo": (1, 1.2), "lfo1": ("TRI", 0.25, 0, 0, "0", False),
       "ae": (1.4, 1, 2, 0.85, 2, 0.8, 3.2), "pan": -30, "level": 0.72},
      {"wave": "DIGI 2", "coarse": 7, "cutoff": 3000, "res": 0.25, "flfo": (2, -1.0), "lfo2": ("SAW", 0.18, 0, 0, "0", False),
       "ae": (1.8, 1, 2, 0.85, 2, 0.8, 3.2), "pan": 30, "level": 0.55})
patch("Spectral Choir", "PAD",
      {"rv": ("HALL 4", 0.03, 0.6, 7, 0.3, 0.45), "ch": (0.4, 0.5, 0.01, 0.2, 0.5)},
      {"wave": "AAH", "ae": (0.9, 1, 2, 0.95, 2, 0.9, 3), "level": 0.8, "lfo1": ("TRI", 4.6, 1.0, 1.5, "0", True), "plfo1": 0.1},
      {"wave": "SPECTRUM 3", "coarse": 12, "cutoff": 5000, "ae": (2.5, 1, 2, 0.9, 2, 0.85, 3.5), "level": 0.4, "velo": -10})

# --- keys
patch("Tine Piano", "KEY",
      {"ch": (0.6, 0.45, 0.008, 0, 0.45), "rv": ("ROOM 2", 0.01, 0.5, 1.6, 0.5, 0.22), "eq": (2, 1800, 1, 2)},
      {"wave": "E.PIANO", "cutoff": 1800, "fkf": 70, "fvelo": 45, "fenv": 2.5, "fe": (0.002, 1, 1.2, 0.3, 3, 0.15, 0.4, 0),
       "ae": (0.002, 1, 2.8, 0.45, 6, 0.0, 0.45), "aetkf": 20, "velo": 40, "level": 0.85,
       "lfo2": ("TRI", 4.5, 0, 0, "0", False), "alfo": (2, 0.12)},
      {"wave": "HAMMER", "coarse": 12, "cutoff": 5000, "ae": (0.001, 1, 0.08, 0, 0.05, 0, 0.05), "velo": 45, "level": 0.5})
patch("Crystal Rhodes", "KEY",
      {"ph": (1200, 0.5, 0.5, 0.35, 0.5), "rv": ("HALL 1", 0.02, 0.5, 2.2, 0.4, 0.28)},
      {"wave": "E.PIANO", "cutoff": 3500, "fvelo": 30, "ae": (0.002, 1, 3, 0.4, 6, 0, 0.5), "aetkf": 20, "velo": 35, "level": 0.82},
      {"wave": "BELL", "coarse": 24, "cutoff": 8000, "ae": (0.002, 1, 0.8, 0.2, 2, 0, 0.6), "velo": 45, "level": 0.32, "pan": 15})
patch("Pizzicato Pop", "KEY",
      {"dl": (0.3, 0.15, 0.225, 0.25, 0.25), "rv": ("HALL 1", 0.01, 0.5, 2.0, 0.4, 0.25), "ch": (0.5, 0.4, 0.008, 0, 0.35)},
      {"wave": "PICK", "coarse": 12, "cutoff": 7000, "ae": (0.001, 1, 0.05, 0, 0.05, 0, 0.05), "velo": 40, "level": 0.6},
      {"wave": "WIRE STR", "cutoff": 2600, "fkf": 70, "fenv": 1.5, "fe": (0.001, 1, 0.25, 0.2, 0.4, 0, 0.2, 0),
       "ae": (0.001, 1, 0.35, 0.15, 0.8, 0, 0.25), "aetkf": 30, "velo": 30, "level": 0.85},
      {"wave": "SINE", "coarse": 24, "ae": (0.001, 1, 0.12, 0, 0.1, 0, 0.1), "velo": 30, "level": 0.4})
patch("Clavinet Nein", "KEY",
      {"ds": ("MELLOW DRIVE", 0.35, 0.65), "ph": (900, 0.6, 0.4, 0.3, 0.35), "rv": ("ROOM 1", 0.005, 0.5, 0.8, 0.5, 0.15)},
      {"wave": "CLAV", "cutoff": 3000, "res": 0.35, "fkf": 70, "fvelo": 40, "fenv": 1.6, "fe": (0.001, 1, 0.3, 0.3, 1, 0.2, 0.08, 0),
       "ae": (0.001, 1, 1.2, 0.5, 3, 0.3, 0.08), "velo": 40, "level": 0.85, "c1": ("AFTER", "CUTOFF", 0.4)})
patch("Organ 990", "KEY",
      {"ds": ("MELLOW DRIVE", 0.25, 0.7), "ch": (6.5, 0.35, 0.004, 0.1, 0.6), "rv": ("ROOM 2", 0.01, 0.5, 1.3, 0.5, 0.2)},
      {"wave": "ORGAN", "ae": ORGAN_A, "velo": 0, "level": 0.8, "c1": ("MOD", "PLFO1", 0.25), "lfo1": ("TRI", 6.2, 0, 0, "0", False)},
      {"wave": "ORGAN 2", "coarse": 12, "ae": (0.001, 1, 0.45, 0.25, 1, 0.2, 0.03), "velo": 0, "level": 0.5})
patch("Toy Box", "KEY",
      {"dl": (0.25, 0.375, 0.5, 0.3, 0.22), "rv": ("HALL 1", 0.01, 0.5, 2, 0.3, 0.3)},
      {"wave": "GLASS", "coarse": 12, "ae": (0.001, 1, 0.5, 0.2, 1.2, 0, 0.5), "velo": 30, "level": 0.75},
      {"wave": "METAL", "coarse": 24, "cutoff": 9000, "ae": (0.001, 1, 0.15, 0.1, 0.4, 0, 0.3), "velo": 40, "level": 0.32})

# --- basses
patch("Ring Bass", "BASS",
      {"solo": "legato", "ab": "RING", "rv": None, "ch": None, "ds": ("OVERDRIVE", 0.2, 0.7)},
      {"wave": "SINE", "coarse": 7, "ae": ORGAN_A, "level": 0.5},
      {"wave": "SQUARE", "cutoff": 1500, "res": 0.3, "fenv": 1.5, "fe": (0.001, 1, 0.3, 0.3, 1, 0.25, 0.1, 0),
       "ae": (0.001, 1, 0.5, 0.8, 1, 0.75, 0.08), "velo": 25, "level": 0.9},
      {"wave": "SINE", "coarse": -12, "ae": (0.001, 1, 0.5, 0.9, 1, 0.85, 0.08), "level": 0.6})
patch("Sync Bass", "BASS",
      {"solo": "legato", "ab": "SYNC", "ch": None, "rv": ("ROOM 1", 0.005, 0.4, 0.6, 0.5, 0.1)},
      {"wave": "SAW", "ae": ORGAN_A, "level": 0.0},
      {"wave": "SAW", "coarse": 12, "pe": (14, 1, 0.001, 1, 0.35, 0.1, 0), "pevelo": 25, "cutoff": 2500, "res": 0.25, "fenv": 1.2,
       "fe": (0.001, 1, 0.4, 0.4, 1, 0.35, 0.1, 0), "ae": (0.001, 1, 0.6, 0.85, 1, 0.8, 0.1), "velo": 25, "level": 0.85})
patch("Fat Sub", "BASS",
      {"solo": "legato", "porta": 0.05, "ch": None, "rv": None, "eq": (4, 600, -2, 0)},
      {"wave": "SYN BASS", "cutoff": 900, "res": 0.3, "fenv": 1.8, "fe": (0.001, 1, 0.2, 0.3, 0.6, 0.25, 0.1, 0),
       "ae": (0.001, 1, 0.4, 0.85, 1, 0.8, 0.08), "velo": 25, "level": 0.9},
      {"wave": "SINE", "coarse": -12, "ae": ORGAN_A, "level": 0.6})
patch("Pluck Bass", "BASS",
      {"ch": None, "rv": None, "ds": ("LIGHT DIST", 0.15, 0.75)},
      {"wave": "SAW", "cutoff": 220, "res": 0.55, "fkf": 50, "fvelo": 40, "fenv": 3.4, "fe": (0.001, 1, 0.18, 0.15, 0.4, 0.1, 0.1, 0),
       "ae": (0.001, 1, 0.5, 0.7, 1.5, 0.6, 0.08), "velo": 30, "level": 0.9},
      {"wave": "SQUARE", "coarse": -12, "cutoff": 600, "ae": (0.001, 1, 0.5, 0.7, 1.5, 0.6, 0.08), "level": 0.5})
patch("Digi Bass", "BASS",
      {"ch": (0.5, 0.3, 0.006, 0, 0.25), "rv": None},
      {"wave": "DIGI 2", "cutoff": 1400, "res": 0.35, "fenv": 1.5, "fe": (0.001, 1, 0.25, 0.3, 0.6, 0.25, 0.1, 0),
       "ae": (0.001, 1, 0.6, 0.75, 1.5, 0.7, 0.08), "velo": 30, "level": 0.85},
      {"wave": "PICK", "cutoff": 5000, "ae": (0.001, 1, 0.04, 0, 0.05, 0, 0.05), "level": 0.5})

# --- leads
patch("Sync Lead", "LEAD",
      {"solo": "legato", "porta": 0.06, "ab": "SYNC", "dl": (0.375, 0.25, 0.5, 0.35, 0.25), "rv": ("HALL 1", 0.02, 0.5, 2, 0.4, 0.2)},
      {"wave": "SAW", "ae": ORGAN_A, "level": 0.0},
      {"wave": "SAW", "coarse": 7, "pe": (12, 1, 0.001, 1, 0.8, 0.1, 0), "cutoff": 6000, "res": 0.15,
       "ae": (0.005, 1, 0.5, 0.9, 1, 0.9, 0.25), "level": 0.85, "lfo1": ("TRI", 5.6, 0.4, 0.8, "0", True), "plfo1": 0.18,
       "c1": ("MOD", "PLFO1", 0.4), "c2": ("AFTER", "PITCH", 0.3)})
patch("Square Lead", "LEAD",
      {"solo": "legato", "porta": 0.08, "dl": (0.42, 0.28, 0.56, 0.4, 0.28), "ch": (0.5, 0.4, 0.01, 0, 0.4)},
      {"wave": "PULSE 25", "cutoff": 3500, "res": 0.2, "fenv": 0.8, "fe": (0.01, 1, 0.5, 0.6, 1, 0.55, 0.2, 0),
       "ae": (0.005, 1, 0.3, 0.9, 1, 0.9, 0.3), "level": 0.8, "lfo1": ("TRI", 5.4, 0.5, 1.0, "0", True), "plfo1": 0.2,
       "c1": ("MOD", "PLFO1", 0.4)},
      {"wave": "PULSE 12", "fine": 8, "cutoff": 2500, "ae": (0.005, 1, 0.3, 0.9, 1, 0.9, 0.3), "level": 0.5, "pan": 20})
patch("Ring Lead", "LEAD",
      {"solo": "legato", "ab": "RING", "dl": (0.33, 0.25, 0.5, 0.3, 0.25), "rv": ("HALL 2", 0.03, 0.5, 2.5, 0.4, 0.25)},
      {"wave": "SQUARE", "coarse": 19, "ae": ORGAN_A, "level": 0.6, "c1": ("MOD", "PITCH", 0.35)},
      {"wave": "SAW", "cutoff": 4000, "res": 0.2, "ae": (0.01, 1, 0.5, 0.9, 1, 0.9, 0.4), "level": 0.8,
       "lfo1": ("TRI", 5.5, 0.4, 1, "0", True), "plfo1": 0.15},
      {"wave": "SAW", "fine": 6, "cutoff": 2800, "ae": (0.01, 1, 0.5, 0.9, 1, 0.9, 0.4), "level": 0.42})
patch("Fuzz Lead", "LEAD",
      {"solo": "legato", "porta": 0.04, "ds": ("FUZZ DIST", 0.55, 0.24), "dl": (0.375, 0.25, 0.5, 0.4, 0.3),
       "rv": ("HALL 1", 0.02, 0.5, 2, 0.4, 0.2), "ch": None},
      {"wave": "SAW", "cutoff": 2800, "res": 0.25, "fenv": 0.8, "fe": (0.02, 1, 0.4, 0.6, 1, 0.55, 0.3, 0),
       "ae": (0.005, 1, 0.3, 0.95, 1, 0.95, 0.3), "level": 0.75, "lfo1": ("TRI", 5.8, 0.5, 1, "0", True), "plfo1": 0.2,
       "c1": ("MOD", "PLFO1", 0.4)})
patch("Flute Breath", "LEAD",
      {"rv": ("HALL 2", 0.02, 0.5, 2.4, 0.4, 0.28), "ch": None},
      {"wave": "SINE", "ae": (0.06, 1, 0.3, 0.9, 1, 0.9, 0.2), "level": 0.8, "lfo1": ("TRI", 5.0, 0.5, 1.2, "0", True),
       "plfo1": 0.15, "alfo": (1, 0.1), "velo": 20},
      {"wave": "BREATH", "coarse": 12, "fmode": "BPF", "cutoff": 2000, "res": 0.3, "fkf": 100, "ae": (0.04, 1, 0.3, 0.5, 1, 0.45, 0.2),
       "level": 0.4},
      {"wave": "CHIFF", "ae": (0.001, 1, 0.08, 0, 0.05, 0, 0.05), "level": 0.4, "velo": 40})

# --- brass
patch("JD Brass", "BRASS",
      {"rv": ("HALL 1", 0.02, 0.5, 2.0, 0.4, 0.24), "ch": (0.5, 0.45, 0.01, 0, 0.45)},
      {"wave": "BRASS", "cutoff": 900, "res": 0.15, "fkf": 50, "fvelo": 35, "fenv": 2.2, "fe": (0.08, 1, 0.5, 0.6, 1, 0.55, 0.25, 0),
       "pe": (0.6, -1, 0.06, 0, 0.1, 0.1, 0), "ae": (0.04, 1, 0.4, 0.9, 1, 0.9, 0.3), "velo": 35, "level": 0.85},
      {"wave": "SAW", "fine": 5, "cutoff": 800, "fenv": 2.0, "fe": (0.1, 1, 0.5, 0.6, 1, 0.55, 0.25, 0),
       "ae": (0.05, 1, 0.4, 0.9, 1, 0.9, 0.3), "velo": 30, "level": 0.5})
patch("Synth Brass", "BRASS",
      {"ch": (0.4, 0.55, 0.012, 0, 0.55), "rv": ("HALL 2", 0.02, 0.5, 2.5, 0.4, 0.25), "analog": 0.3},
      {"wave": "FAT SAW", "cutoff": 400, "res": 0.25, "fkf": 50, "fvelo": 40, "fenv": 3.2, "fe": (0.12, 1, 0.7, 0.45, 1, 0.4, 0.4, 0),
       "ae": (0.02, 1, 0.5, 0.9, 1, 0.9, 0.4), "velo": 30, "level": 0.8})

# --- bells
patch("Bell Garden", "BELL",
      {"rv": ("HALL 3", 0.02, 0.5, 5, 0.3, 0.38), "ch": (0.3, 0.5, 0.012, 0, 0.4)},
      {"wave": "BELL", "cutoff": 9000, "ae": (0.001, 1, 2.5, 0.3, 6, 0, 2.5), "aetkf": 25, "velo": 40, "level": 0.82, "pan": -15},
      {"wave": "GLASS", "coarse": 12, "fine": 7, "ae": (0.001, 1, 1.5, 0.2, 4, 0, 2), "velo": 40, "level": 0.5, "pan": 18},
      {"wave": "SINE", "coarse": -12, "ae": (0.3, 1, 2, 0.6, 3, 0.4, 2.5), "level": 0.35})
patch("Metal Rain", "BELL",
      {"ab": "X-MOD", "dl": (0.5, 0.375, 0.625, 0.45, 0.3), "rv": ("HALL 2", 0.03, 0.5, 4, 0.3, 0.35)},
      {"wave": "SINE", "coarse": 19, "ae": (0.001, 1, 0.8, 0.3, 2, 0, 1.5), "level": 0.9},
      {"wave": "METAL", "cutoff": 8000, "ae": (0.001, 1, 1.8, 0.25, 4, 0, 2), "velo": 40, "level": 0.75, "random": 15})
patch("Ice Bells", "BELL",
      {"cd": "X-MOD", "ab": "X-MOD", "rv": ("HALL 4", 0.03, 0.5, 6, 0.25, 0.4), "ch": (0.25, 0.4, 0.01, 0, 0.35)},
      {"wave": "SINE", "coarse": 24, "fine": 9, "ae": (0.001, 1, 0.6, 0.25, 2, 0, 1), "velo": 40, "level": 1.0},
      {"wave": "SINE", "ae": (0.001, 1, 3, 0.25, 6, 0, 3), "velo": 30, "level": 0.75, "pan": -20},
      {"wave": "SINE", "coarse": 31, "ae": (0.001, 1, 0.4, 0.2, 1, 0, 0.8), "velo": 40, "level": 0.9},
      {"wave": "SINE", "coarse": 12, "fine": -6, "ae": (0.001, 1, 2.2, 0.2, 5, 0, 2.5), "velo": 30, "level": 0.55, "pan": 20})

# --- effects and atmospheres
patch("Noise Storm", "FX",
      {"rv": ("FLYING 2", 0.05, 0.5, 9, 0.3, 0.5), "ph": (500, 0.1, 0.8, 0.5, 0.5)},
      {"wave": "NOISE", "fmode": "BPF", "cutoff": 800, "res": 0.65, "fkf": 0, "flfo": (1, 2.5), "lfo1": ("RND", 0.35, 0, 0, "0", False),
       "ae": (2, 1, 2, 0.8, 2, 0.75, 4), "level": 0.7, "pan": -30},
      {"wave": "PINK NOISE", "fmode": "LPF", "cutoff": 400, "res": 0.4, "fkf": 0, "flfo": (2, 2), "lfo2": ("TRI", 0.07, 0, 0, "0", False),
       "ae": (3, 1, 2, 0.8, 2, 0.75, 4), "level": 0.7, "pan": 30})
patch("Wind Chimes", "FX",
      {"rv": ("HALL 4", 0.04, 0.5, 8, 0.25, 0.45), "dl": (0.6, 0.45, 0.75, 0.3, 0.2)},
      {"wave": "GLASS", "coarse": 24, "random": 300, "ae": (0.001, 1, 1.2, 0.2, 3, 0, 2), "velo": 50, "level": 0.6, "pankf": 30},
      {"wave": "BELL", "coarse": 19, "random": 200, "ae": (0.001, 1, 1.6, 0.2, 3, 0, 2), "velo": 50, "level": 0.45, "pan": 25})
patch("Space Ship", "FX",
      {"ab": "X-MOD", "rv": ("FLYING 2", 0.06, 0.5, 8, 0.3, 0.5), "dl": (0.6, 0.45, 0.75, 0.55, 0.3)},
      {"wave": "SQUARE", "coarse": -5, "pe": (24, -1, 3, 1, 4, 3, -1), "lfo1": ("S/H", 7, 0, 0, "0", False), "plfo1": 3,
       "ae": (2, 1, 3, 0.9, 3, 0.9, 4), "level": 0.6},
      {"wave": "SAW", "cutoff": 2000, "res": 0.5, "flfo": (2, 1.5), "lfo2": ("TRI", 0.12, 0, 0, "0", False),
       "ae": (2.5, 1, 3, 0.9, 3, 0.9, 4), "level": 0.7})
patch("Gated Hit", "FX",
      {"rv": ("GATE", 0.0, 0.8, 3, 0.3, 0.55), "ds": ("OVERDRIVE", 0.3, 0.7), "ch": None},
      {"wave": "SAW", "cutoff": 3000, "res": 0.2, "fenv": 2.0, "fe": (0.001, 1, 0.15, 0.3, 0.5, 0.2, 0.1, 0),
       "ae": (0.001, 1, 0.25, 0.4, 0.5, 0.2, 0.1), "velo": 30, "level": 0.8},
      {"wave": "NOISE", "cutoff": 6000, "ae": (0.001, 1, 0.08, 0, 0.1, 0, 0.05), "velo": 40, "level": 0.5})
patch("Reverse Pad", "FX",
      {"rv": ("REVERSE", 0.02, 0.9, 10, 0.3, 0.6), "ch": (0.3, 0.6, 0.012, 0.1, 0.5)},
      {"wave": "SPECTRUM 1", "cutoff": 2600, "res": 0.2, "ae": (2.5, 1, 1, 0.9, 1, 0.9, 1.2), "level": 0.75},
      {"wave": "OOH", "coarse": 12, "ae": (3, 1, 1, 0.9, 1, 0.9, 1.2), "level": 0.5})

# --- sequences, splits, layers
patch("Pulse Seq", "SEQ",
      {"dl": (0.375, 0.1875, 0.5625, 0.45, 0.35), "rv": ("ROOM 2", 0.01, 0.5, 1.2, 0.5, 0.18), "ch": None},
      {"wave": "PULSE 12", "cutoff": 1800, "res": 0.45, "fkf": 50, "fvelo": 40, "fenv": 2.5, "fe": (0.001, 1, 0.12, 0.1, 0.3, 0, 0.08, 0),
       "ae": (0.001, 1, 0.25, 0.3, 0.5, 0, 0.1), "velo": 30, "level": 0.9})
patch("Split Bass/Pad", "SPLIT",
      {"rv": ("HALL 2", 0.02, 0.5, 3, 0.4, 0.3), "ch": (0.4, 0.5, 0.01, 0, 0.45)},
      {"wave": "SYN BASS", "keys": (0, 59), "cutoff": 800, "res": 0.3, "fenv": 1.5, "fe": (0.001, 1, 0.25, 0.3, 0.6, 0.25, 0.1, 0),
       "ae": (0.001, 1, 0.5, 0.85, 1, 0.8, 0.1), "coarse": -12, "level": 0.9},
      {"wave": "STRINGS", "keys": (60, 127), "cutoff": 3500, "ae": (0.5, 1, 1.5, 0.9, 2, 0.88, 1.5), "level": 0.75, "pan": -15},
      {"wave": "SPECTRUM 2", "keys": (60, 127), "fine": 6, "cutoff": 2500, "ae": (0.8, 1, 1.5, 0.9, 2, 0.88, 1.8), "level": 0.55, "pan": 15})
patch("Velocity Layer", "KEY",
      {"rv": ("HALL 1", 0.02, 0.5, 2.2, 0.4, 0.26), "ch": (0.5, 0.45, 0.01, 0, 0.4)},
      {"wave": "TRIANGLE", "ae": (0.005, 1, 1.5, 0.5, 4, 0.2, 0.5), "velo": -45, "level": 0.8},
      {"wave": "SYN SAW", "cutoff": 3500, "fvelo": 40, "fenv": 1.2, "fe": (0.001, 1, 0.6, 0.4, 1, 0.3, 0.3, 0),
       "ae": (0.002, 1, 1.5, 0.5, 4, 0.2, 0.5), "velo": 50, "level": 0.8})
patch("Spectrum Keys", "KEY",
      {"sp": ([4, -3, 2, 6, -4, 5, 3, 6], 0.55), "ch": (0.5, 0.4, 0.008, 0, 0.4), "rv": ("ROOM 2", 0.01, 0.5, 1.5, 0.4, 0.22)},
      {"wave": "SPECTRUM 1", "cutoff": 2500, "fkf": 70, "fvelo": 40, "fenv": 1.5, "fe": (0.001, 1, 0.8, 0.35, 2, 0.2, 0.3, 0),
       "ae": (0.002, 1, 2, 0.4, 4, 0.1, 0.4), "velo": 35, "level": 0.85})
patch("Enhanced Pluck", "KEY",
      {"eh": (0.6, 0.6), "dl": (0.3, 0.2, 0.4, 0.3, 0.22), "rv": ("HALL 1", 0.01, 0.5, 2, 0.4, 0.24)},
      {"wave": "WIRE STR", "cutoff": 4000, "fkf": 70, "fenv": 1.2, "fe": (0.001, 1, 0.4, 0.3, 1, 0.1, 0.2, 0),
       "ae": (0.001, 1, 0.8, 0.25, 2.5, 0, 0.35), "aetkf": 25, "velo": 35, "level": 0.85},
      {"wave": "PICK", "coarse": 12, "ae": (0.001, 1, 0.04, 0, 0.05, 0, 0.05), "level": 0.4, "velo": 40})
patch("Feedback Lead", "LEAD",
      {"solo": "legato", "porta": 0.05, "ds": ("CRY DRIVE", 0.4, 0.55), "dl": (0.375, 0.25, 0.5, 0.4, 0.28), "rv": ("HALL 2", 0.02, 0.5, 2.5, 0.4, 0.22)},
      {"wave": "FEEDBACK", "cutoff": 3000, "res": 0.3, "ae": (0.01, 1, 0.3, 0.95, 1, 0.95, 0.3), "level": 0.72,
       "lfo1": ("TRI", 5.6, 0.6, 1, "0", True), "plfo1": 0.2, "c1": ("MOD", "PLFO1", 0.45), "c2": ("AFTER", "CUTOFF", 0.4)})
patch("Pad Swell 4Tone", "PAD",
      {"rv": ("HALL 4", 0.04, 0.5, 7, 0.3, 0.45), "ch": (0.3, 0.55, 0.014, 0.1, 0.5), "analog": 0.3, "ph": (600, 0.08, 0.6, 0.3, 0.3)},
      {"wave": "SAW", "cutoff": 1500, "fkf": 50, "fenv": 1, "fe": (3, 1, 3, 0.6, 3, 0.5, 4, 0),
       "ae": (2.5, 1, 3, 0.9, 3, 0.85, 4), "level": 0.62, "pan": -35},
      {"wave": "SAW", "fine": 8, "cutoff": 1500, "fkf": 50, "fenv": 1, "fe": (3, 1, 3, 0.6, 3, 0.5, 4, 0),
       "ae": (2.5, 1, 3, 0.9, 3, 0.85, 4), "level": 0.62, "pan": 35},
      {"wave": "AAH", "coarse": 12, "ae": (3.5, 1, 3, 0.8, 3, 0.75, 4), "level": 0.4},
      {"wave": "SINE", "coarse": -12, "ae": (2, 1, 3, 0.9, 3, 0.85, 4), "level": 0.4})

def fmt(v):
    s = ("%.5f" % v).rstrip("0")
    return s + "0f" if s.endswith(".") else s + "f"

print("/* SPDX-License-Identifier: MPL-2.0\n * Copyright (C) 2026 swtdr34mz (JD-NEIN) */")
print("/* The factory patches - made by tools/make_presets.py (edit it, not this). Each a list of what differs from INIT. */")
print('#include "presets.h"\n')
for i, (name, cat, c, tones) in enumerate(P):
    sets = []
    for t, td in enumerate(tones):
        if td or t == 0:
            sets += tone(t, td)
    sets += common(c)
    print("static const jn_set_t S%d[] = {  /* %s */" % (i, name))
    line = "   "
    for n, v in sets:
        item = " { %s, %s }," % (n, fmt(v))
        if len(line) + len(item) > 118: print(line); line = "   "
        line += item
    line += " { -1, 0 }"
    print(line)
    print("};")
print("\nconst jn_preset_t JN_PRESETS[] = {")
for i, (name, cat, c, tones) in enumerate(P):
    print('    { "%s", "%s", S%d },' % (name, cat, i))
print("};")
print("const int JN_NPRESETS = (int)(sizeof JN_PRESETS / sizeof JN_PRESETS[0]);\n")
print("""void jn_preset_values(int i, float *out)
{
    for (int p = 0; p < JN_NPARAM; p++) out[p] = jn_param_info(p)->def;
    for (int t = 1; t < JN_NTONE; t++) out[TP(t, TP_ON)] = 0;     /* (INIT: tone A alone) */
    if (i < 0 || i >= JN_NPRESETS) return;
    for (const jn_set_t *s = JN_PRESETS[i].set; s->p >= 0; s++) out[s->p] = s->v;
}""")
