#!/usr/bin/env python3
# SPDX-License-Identifier: MPL-2.0
# Copyright (C) 2026 swtdr34mz (JD-NEIN)
# The factory patches, written in plain units (seconds, Hz, semitones, octaves, the JD's -50..+50), turned into
# dsp/presets.c (the parameters' 0..1 and choice indexes, as dsp/curves.h and dsp/params_data.c have them).
#     python3 tools/make_presets.py > dsp/presets.c
# The first twenty are the showcase: what the JD-990 was loved for - wide 4-tone pads, glassy digital bells laid over
# warm strings, choirs in huge halls, biting resonance, sync and ring leads - every one in its own JD-NEIN version.
import math, re

def clamp(v): return max(0.0, min(1.0, v))
def ln(x): return math.log(x)
# the curves' inverses (dsp/curves.h)
def time(t): return 0.0 if t <= 0.0015 else clamp(((t - 0.0015) / 30.0) ** (1 / 3.6))
def cutoff(hz): return clamp(math.log2(max(hz, 20) / 20.0) / 10.0)
def coarse(st): return clamp(st / 96.0 + 0.5)
def fine(ct): return clamp(ct / 100.0 + 0.5)
def random_ct(ct): return clamp(math.sqrt(ct / 600.0))
def j50(x): return clamp(0.5 + x / 100.0)              # the JD's -50 .. +50
def bip(x): return clamp(0.5 + x / 2.0)                # -1 .. 1
def lfo_rate(hz): return clamp(ln(hz / 0.05) / ln(600))
def lfo_delay(s): return 0.0 if s <= 0 else clamp((s / 10.0) ** (1 / 3))
def lfo_fade(s): return 0.5 if s == 0 else clamp(0.5 + math.copysign(math.sqrt(min(abs(s), 10) / 10.0), s) / 2)
def lfo_pitch(st): return clamp(0.5 + math.copysign(math.sqrt(min(abs(st), 12) / 12.0), st) / 2)
def note(n): return clamp(n / 127.0)
def porta(s): return clamp(((max(s, 0.003) - 0.003) / 6.0) ** (1 / 3))
def kf_cut(pct): return clamp((pct / 100.0 + 1.0) / 2.5)
def tdelay(s): return clamp(s / 5.0)
def ph_manual(hz): return clamp(ln(hz / 50) / ln(300))
def rate10(hz): return clamp(ln(hz / 0.1) / ln(100))
def ch_delay(s): return clamp(math.sqrt(max(0, s - 0.0001) / 0.0499))
def dl_tap(s): return clamp(math.sqrt(max(0, s - 0.0001) / 2.9999))
def rv_time(s, short): return clamp(ln(s / 0.005) / ln(100)) if short else clamp(ln(s / 0.1) / ln(200))
def db(d): return clamp(d / 30.0 + 0.5)
def tva(a): return 0.0 if a <= 0.0 else clamp(1.0 + math.log10(a) / 2.4)    # an amplitude -> the TVA's level
def plevel(st):                                         # semitones (depth +12) -> a pitch envelope level
    b = (st / 12.0) ** (1 / 1.7) if st >= 0 else -((-st / 36.0) ** (1 / 2.3))
    return bip(max(-1, min(1, b)))

# the waves, as dsp/waves.c lists them
WAVES = re.findall(r'^\s+(?:TB|MO|PL|FMW|NZ|AN)\("([^"]+)"', open(__file__.replace("tools/make_presets.py", "dsp/waves.c")).read(), re.M)
PKF = [-100, -50, -20, -10, -5, 0, 5, 10, 20, 50, 98, 99, 100, 101, 102, 150, 200]
PANKF = [-100, -70, -50, -40, -30, -20, -10, 0, 10, 20, 30, 40, 50, 70, 100]
FMODE = {"LPF": 0, "BPF": 1, "HPF": 2}
TD = {"NORMAL": 0, "HOLD": 1, "K-OFF N": 2, "K-OFF D": 3, "PLAYMATE": 4}
PANM = {"PAN": 0, "RND": 1, "ALT-L": 2, "ALT-R": 3}
BDIR = {"LOWER": 0, "UPPER": 1, "UP&LOW": 2}
LW = {"TRI": 0, "SIN": 1, "SAW": 2, "SQU": 3, "TRP": 4, "S&H": 5, "RND": 6, "CHS": 7}
LOFS = {"-": 0, "0": 1, "+": 2}
CD = {"OFF": 0, "PITCH": 1, "CUTOFF": 2, "RES": 3, "LEVEL": 4, "P-LFO1": 5, "P-LFO2": 6, "F-LFO1": 7, "F-LFO2": 8,
      "A-LFO1": 9, "A-LFO2": 10, "LFO1-R": 11, "LFO2-R": 12}
CS = {"MOD": 0, "AFTER": 1, "EXP": 2, "BREATH": 3, "P.BEND": 4, "FOOT": 5}
VR = {"ALL": 0, "LOW": 1, "HIGH": 2}
DS = {"MELLOW DRIVE": 0, "OVERDRIVE": 1, "CRY DRIVE": 2, "MELLOW DIST": 3, "LIGHT DIST": 4, "FAT DIST": 5, "FUZZ DIST": 6}
RV = {"ROOM 1": 0, "ROOM 2": 1, "HALL 1": 2, "HALL 2": 3, "HALL 3": 4, "HALL 4": 5, "GATE": 6, "REVERSE": 7,
      "FLYING 1": 8, "FLYING 2": 9}
HF = [500, 630, 800, 1000, 1250, 1600, 2000, 2500, 3150, 4000, 5000, 6300, 8000, 10000, 12500, 16000]
FXD = {"FX-BAL": 0, "DS-DRV": 1, "PH-MAN": 2, "PH-RAT": 3, "PH-DPT": 4, "PH-RES": 5, "PH-MIX": 6, "EN-MIX": 7,
       "CH-RAT": 8, "CH-FDB": 9, "CH-LVL": 10, "DL-FDB": 11, "DL-LVL": 12, "RV-TIM": 13, "RV-LVL": 14}
EQMID = [200, 250, 315, 400, 500, 630, 800, 1000, 1250, 1600, 2000, 2500, 3150, 4000, 5000]
EQQ = [0.5, 1, 2, 4, 9]
ASEQ = """DS-PH-SP-EH DS-PH-EH-SP DS-SP-EH-PH DS-SP-PH-EH DS-EH-SP-PH DS-EH-PH-SP PH-DS-SP-EH PH-DS-EH-SP PH-SP-EH-DS PH-SP-DS-EH PH-EH-DS-SP PH-EH-SP-DS SP-PH-DS-EH SP-PH-EH-DS SP-DS-EH-PH SP-DS-PH-EH SP-EH-PH-DS SP-EH-DS-PH EH-PH-SP-DS EH-PH-DS-SP EH-SP-DS-PH EH-SP-PH-DS EH-DS-PH-SP EH-DS-SP-PH""".split()          # (the JD-990's own order)
def ASEQ_INDEX(s): return ASEQ.index(s)
BSEQ = ["CH-DL-RV", "CH-RV-DL", "DL-CH-RV", "DL-RV-CH", "RV-CH-DL", "RV-DL-CH"]
def nearest(lst, x): return min(range(len(lst)), key=lambda i: abs(lst[i] - x))

def tone(t, d):
    """one tone's settings -> [(C name, value)]"""
    out = [("TP_ON", 1.0)]
    def s(name, v): out.append((name, float(v)))
    for k, v in d.items():
        if k == "wave": s("TP_WAVE", WAVES.index(v))
        elif k == "fxm": c, dp = v; s("TP_FXM_COLOR", c - 1); s("TP_FXM_DEPTH", dp)
        elif k == "sync": s("TP_SYNC", 1 if v else 0)
        elif k == "td": m, tm = v; s("TP_TD_MODE", TD[m]); s("TP_TD_TIME", tdelay(tm))
        elif k == "coarse": s("TP_COARSE", coarse(v))
        elif k == "fine": s("TP_FINE", fine(v))
        elif k == "random": s("TP_RANDOM", random_ct(v))
        elif k == "kf": s("TP_PKF", PKF.index(v))
        elif k == "bender": s("TP_BENDER", 1 if v else 0)
        elif k == "pe":                                   # semitones: (L0, T1, L1, T2, Ls, T3, L3)
            l0, t1, l1, t2, ls, t3, l3 = v
            s("TP_PE_DEPTH", 24); s("TP_PE_L0", plevel(l0)); s("TP_PE_T1", time(t1)); s("TP_PE_L1", plevel(l1))
            s("TP_PE_T2", time(t2)); s("TP_PE_LS", plevel(ls)); s("TP_PE_T3", time(t3)); s("TP_PE_L3", plevel(l3))
        elif k == "pevelo": s("TP_PE_VELO", j50(v))
        elif k == "fmode": s("TP_F_MODE", FMODE[v])
        elif k == "cutoff": s("TP_CUTOFF", cutoff(v))
        elif k == "res": s("TP_RES", v)
        elif k == "fkf": s("TP_F_KF", kf_cut(v))
        elif k == "fenv": s("TP_F_ENV", bip(v / 10.0))     # octaves at the envelope's top
        elif k == "fvelo": s("TP_F_VELO", j50(v))
        elif k == "ftvelo": s("TP_F_TVELO", j50(v))
        elif k == "ftkf": s("TP_F_TKF", v + 10)
        elif k == "fe":                                   # (T1, L1, T2, L2, T3, Ls, T4, L4): levels 0..1
            t1, l1, t2, l2, t3, ls, t4, l4 = v
            s("TP_FE_T1", time(t1)); s("TP_FE_L1", l1); s("TP_FE_T2", time(t2)); s("TP_FE_L2", l2)
            s("TP_FE_T3", time(t3)); s("TP_FE_LS", ls); s("TP_FE_T4", time(t4)); s("TP_FE_L4", l4)
        elif k == "level": s("TP_LEVEL", v)
        elif k == "pan": s("TP_PAN", j50(v))
        elif k == "panmode": s("TP_PAN_MODE", PANM[v])
        elif k == "pankf": s("TP_PAN_KF", PANKF.index(v))
        elif k == "velo": s("TP_VELO", j50(v))
        elif k == "atvelo": s("TP_A_TVELO", j50(v))
        elif k == "atkf": s("TP_A_TKF", v + 10)
        elif k == "bias": dr, pt, lv = v; s("TP_BIAS_DIR", BDIR[dr]); s("TP_BIAS_PT", note(pt)); s("TP_BIAS_LVL", lv + 10)
        elif k == "ae":                                   # (T1, L1, T2, L2, T3, Ls, T4): amplitudes 0..1
            t1, l1, t2, l2, t3, ls, t4 = v
            s("TP_AE_T1", time(t1)); s("TP_AE_L1", tva(l1)); s("TP_AE_T2", time(t2)); s("TP_AE_L2", tva(l2))
            s("TP_AE_T3", time(t3)); s("TP_AE_LS", tva(ls)); s("TP_AE_T4", time(t4))
        elif k == "vcurve": s("TP_VCURVE", v - 1)
        elif k == "hold": s("TP_HOLD", 1 if v else 0)
        elif k in ("lfo1", "lfo2"):
            # (wave, Hz, delay s, fade s (+in -out), offset, key trigger, pitch st, tvf oct, tva -1..1)
            p = "TP_L1_" if k == "lfo1" else "TP_L2_"
            w, hz, dl, fd, of, key, pd, fd2, ad = v
            s(p + "WAVE", LW[w]); s(p + "RATE", lfo_rate(hz)); s(p + "DELAY", lfo_delay(dl)); s(p + "FADE", lfo_fade(fd))
            s(p + "OFS", LOFS[of]); s(p + "KEY", 1 if key else 0)
            s(p + "PITCH", lfo_pitch(pd)); s(p + "TVF", bip(fd2 * 10 / 30.0)); s(p + "TVA", bip(ad))
        elif k in ("c1", "c2"):                           # [(destination, depth -50..+50)] up to four
            p = "TP_C1_" if k == "c1" else "TP_C2_"
            for i, (dst, dp) in enumerate(v):
                s(p + "D%d" % (i + 1), CD[dst]); s(p + "A%d" % (i + 1), j50(dp))
        elif k == "keys": lo, hi = v; s("TP_KEY_LO", note(lo)); s("TP_KEY_HI", note(hi))
        elif k == "vr": m, pt, fd = v; s("TP_VR_MODE", VR[m]); s("TP_VR_POINT", note(pt)); s("TP_VR_FADE", note(fd))
        else: raise KeyError(k)
    return [("TP(%d, %s)" % (t, n), v) for n, v in out]

def common(d):
    out = []
    def s(name, v): out.append((name, float(v)))
    for k, v in d.items():
        if k == "level": s("P_LEVEL", v)
        elif k == "pan": s("P_PAN", j50(v))
        elif k == "analog": s("P_ANALOG", v)
        elif k == "priority": s("P_PRIORITY", 1 if v == "LOUDEST" else 0)
        elif k == "bend": dn, up = v; s("P_BEND_DN", dn / 48.0); s("P_BEND_UP", up / 12.0)
        elif k == "src": a, b = v; s("P_CSRC1", CS[a]); s("P_CSRC2", CS[b])
        elif k == "porta":                                # (seconds, "NORMAL"/"LEGATO", "TIME"/"RATE")
            tm, md, ty = v
            s("P_PORTA", 1); s("P_PORTA_TIME", porta(tm)); s("P_PORTA_MODE", 1 if md == "LEGATO" else 0)
            s("P_PORTA_TYPE", 1 if ty == "RATE" else 0)
        elif k == "solo": s("P_SOLO", 1); s("P_LEGATO", 1 if v == "legato" else 0)
        elif k == "syncm": s("P_SYNC_MASTER", "-ABCD".index(v))
        elif k == "ab": s("P_STRUCT_AB", v - 1)
        elif k == "cd": s("P_STRUCT_CD", v - 1)
        elif k == "octave": s("P_OCTAVE", v + 1)
        elif k == "eq":                                   # (low Hz, dB, mid Hz, Q, dB, high Hz, dB)
            lf, lo, mf, q, md, hf, hi = v
            s("P_EQ_LOWF", 0 if lf == 200 else 1); s("P_EQ_LOW", db(lo)); s("P_EQ_MIDF", nearest(EQMID, mf))
            s("P_EQ_MIDQ", nearest(EQQ, q)); s("P_EQ_MID", db(md)); s("P_EQ_HIGHF", 0 if hf == 4000 else 1); s("P_EQ_HIGH", db(hi))
        elif k == "bal": s("P_FX_BAL", v / 100.0)         # FX B's share, 0 .. 100
        elif k in ("fxc1", "fxc2"):
            src, dst, dp = v
            p = "P_FXC1_" if k == "fxc1" else "P_FXC2_"
            s(p + "SRC", CS[src]); s(p + "DST", FXD[dst]); s(p + "AMT", j50(dp))
        elif k == "aseq": s("P_A_SEQ", ASEQ_INDEX(v))
        elif k == "bseq": s("P_B_SEQ", BSEQ.index(v))
        elif k == "ds": t, dr, lv = v; s("P_DS_ON", 1); s("P_DS_TYPE", DS[t]); s("P_DS_DRIVE", dr); s("P_DS_LEVEL", lv)
        elif k == "ph":                                   # (manual Hz, rate Hz, depth, resonance, mix)
            m, r, de, re_, mx = v
            s("P_PH_ON", 1); s("P_PH_MANUAL", ph_manual(m)); s("P_PH_RATE", rate10(r)); s("P_PH_DEPTH", de)
            s("P_PH_RES", re_); s("P_PH_MIX", mx)
        elif k == "sp":                                   # (six bands dB, width 1..5)
            bands, w = v
            s("P_SP_ON", 1)
            for i, b in enumerate(bands): s("P_SP_B%d" % (i + 1), db(b))
            s("P_SP_WIDTH", w - 1)
        elif k == "eh": se, mx = v; s("P_EH_ON", 1); s("P_EH_SENS", se); s("P_EH_MIX", mx)
        elif k == "ch":                                   # (rate Hz, depth, delay s, feedback -1..1, level), None: off
            if v is None: s("P_CH_ON", 0); continue
            r, de, dl, fb, lv = v
            s("P_CH_ON", 1); s("P_CH_RATE", rate10(r)); s("P_CH_DEPTH", de); s("P_CH_DELAY", ch_delay(dl))
            s("P_CH_FB", bip(fb)); s("P_CH_LEVEL", lv)
        elif k == "dl":                                   # (centre s, level, left s, level, right s, level, feedback -1..1)
            c, cl, l, ll, r, rl, fb = v
            s("P_DL_ON", 1); s("P_DL_CTAP", dl_tap(c)); s("P_DL_CLVL", cl); s("P_DL_LTAP", dl_tap(l)); s("P_DL_LLVL", ll)
            s("P_DL_RTAP", dl_tap(r)); s("P_DL_RLVL", rl); s("P_DL_FB", bip(fb))
        elif k == "rv":                                   # (type, pre s, early, time s, HF damp Hz or 0: bypass, level)
            if v is None: s("P_RV_ON", 0); continue
            t, pre, er, tm, hf, lv = v
            s("P_RV_ON", 1); s("P_RV_TYPE", RV[t]); s("P_RV_PRE", clamp(pre / 0.12)); s("P_RV_ER", er)
            s("P_RV_TIME", rv_time(tm, RV[t] >= 6)); s("P_RV_HF", 16 if hf == 0 else nearest(HF, hf)); s("P_RV_LEVEL", lv)
        else: raise KeyError(k)
    return out

# envelopes used often (TVA: T1 L1 T2 L2 T3 Ls T4, amplitudes)
ORGAN = (0, 1, 0, 1, 0, 1, 0.03)
def pad(a, r, s=0.9): return (a, 1, a, 0.95, a, s, r)
def vib(hz=5.4, delay=0.6, fade=1.0, st=0.12): return ("TRI", hz, delay, fade, "0", True, st, 0, 0)
NOLFO = ("TRI", 1, 0, 0, "0", False, 0, 0, 0)

# each patch's loudness evened out (measured with tests/demo.c --loud: the factor that brings it near the others)
LOUD = {}
try:
    exec(open(__file__.replace("make_presets.py", "loudness.txt")).read())
except FileNotFoundError:
    pass

P = []
def patch(name, cat, c, *tones):
    assert len(name) <= 16, name
    if "level" not in c:
        c = dict(c); c["level"] = clamp(0.8 * math.sqrt(LOUD.get(name, 1.0)))
    P.append((name, cat, c, tones))

patch("INIT", "INIT", {}, {})

# =========================================================================== the showcase: the first twenty ===
# 1 - the slow sweep of the early nineties: four detuned saw layers, the filter opening over seconds, glass on top
patch("Dawn Sweep", "PAD",
      {"analog": 0.35, "ch": (0.45, 0.6, 0.012, 0.15, 0.6), "rv": ("HALL 3", 0.035, 0.45, 6.5, 6300, 0.42),
       "dl": (0.48, 0.2, 0.36, 0.18, 0.6, 0.18, 0.3), "eq": (200, 3, 2500, 1, 1, 8000, 3)},
      {"wave": "Super Saw", "cutoff": 260, "res": 0.42, "fkf": 40, "fenv": 5.5, "fvelo": 15,
       "fe": (2.6, 1, 4, 0.75, 5, 0.6, 4, 0.1), "ae": pad(1.0, 3.5), "level": 0.82, "pan": -28,
       "lfo1": vib(5.2, 1.2, 2.0, 0.08), "lfo2": ("TRI", 0.11, 0, 0, "0", False, 0, 0.35, 0)},
      {"wave": "Fat Saw", "coarse": -12, "fine": -6, "cutoff": 320, "res": 0.3, "fkf": 40, "fenv": 5.0,
       "fe": (3.0, 1, 4, 0.75, 5, 0.6, 4, 0.1), "ae": pad(1.2, 3.5), "level": 0.7, "pan": 28,
       "lfo2": ("TRI", 0.13, 0, 0, "0", False, 0, -0.35, 0)},
      {"wave": "Glass Wave", "coarse": 12, "fine": 5, "cutoff": 7000, "ae": (2.5, 1, 3, 0.7, 4, 0.6, 4.5), "level": 0.38,
       "panmode": "ALT-L", "pan": 35, "velo": -10},
      {"wave": "Voice Aah", "cutoff": 3500, "ae": pad(3.0, 4.0, 0.85), "level": 0.4, "fine": 4})
# 2 - pizzicato strings, the hit of the club years: tight, bright, the delay running across
patch("Night Pizz", "KEY",
      {"dl": (0.375, 0.35, 0.1875, 0.4, 0.5625, 0.4, 0.3), "rv": ("HALL 1", 0.012, 0.55, 1.8, 8000, 0.28),
       "ch": (0.6, 0.35, 0.008, 0.0, 0.3), "eq": (200, 2, 2000, 1, 2, 8000, 4)},
      {"wave": "Pizz", "cutoff": 6500, "fkf": 50, "fvelo": 30, "ae": (0.001, 1, 0.3, 0.45, 0.6, 0, 0.25), "atkf": 3,
       "velo": 35, "level": 0.95, "pan": -12},
      {"wave": "Pizz", "coarse": 12, "fine": 6, "cutoff": 5000, "ae": (0.001, 1, 0.2, 0.3, 0.4, 0, 0.2), "velo": 40,
       "level": 0.55, "pan": 15},
      {"wave": "Marimba", "coarse": 24, "ae": (0.001, 1, 0.3, 0.2, 0.4, 0, 0.2), "velo": 45, "level": 0.32, "pankf": 30})
# 3 - the string machine of the JD: section, solo violin on top, cellos underneath, a saw for the shine
patch("Neun Strings", "PAD",
      {"ch": (0.42, 0.55, 0.011, 0.05, 0.55), "rv": ("HALL 2", 0.025, 0.55, 3.6, 6300, 0.36), "eq": (200, 2, 1250, 1, -2, 8000, 2)},
      {"wave": "Strings", "cutoff": 4200, "res": 0.1, "fkf": 50, "fvelo": 25, "fenv": 1.5, "fe": (0.4, 1, 1.2, 0.8, 2, 0.75, 1.2, 0.3),
       "ae": (0.35, 1, 1.5, 0.95, 2, 0.92, 1.3), "velo": 20, "level": 0.85, "pan": -18,
       "lfo1": vib(5.6, 0.7, 1.4, 0.08), "c1": [("P-LFO1", 25)], "c2": [("CUTOFF", 20)]},
      {"wave": "Violin", "fine": 4, "cutoff": 5000, "fkf": 50, "ae": (0.5, 1, 1.5, 0.9, 2, 0.88, 1.2), "velo": 25,
       "level": 0.48, "pan": 22, "lfo1": vib(5.8, 0.5, 1.0, 0.14), "bias": ("LOWER", 60, -4)},
      {"wave": "Cello", "coarse": -12, "cutoff": 2500, "ae": (0.45, 1, 1.5, 0.92, 2, 0.9, 1.4), "level": 0.55, "pan": -5,
       "bias": ("UPPER", 60, -5)},
      {"wave": "Syn Saw 2", "fine": -7, "cutoff": 2200, "fkf": 50, "ae": (0.6, 1, 1.5, 0.9, 2, 0.85, 1.5), "level": 0.4, "pan": 25})
# 4 - a crystal pad from the deep: struck glass and a cold FM bell over a dark, breathing bed
patch("Deep Crystal", "PAD",
      {"rv": ("HALL 4", 0.04, 0.5, 8.5, 5000, 0.48), "ch": (0.3, 0.5, 0.013, 0.1, 0.5), "dl": (0.6, 0.25, 0.45, 0.2, 0.75, 0.2, 0.35)},
      {"wave": "Crystal", "coarse": 12, "ae": (0.001, 1, 3, 0.4, 6, 0, 3), "velo": 40, "level": 0.72, "panmode": "ALT-L", "pan": 30},
      {"wave": "Glass Bell", "fine": 6, "ae": (0.001, 1, 2.5, 0.35, 5, 0, 3), "velo": 45, "level": 0.5, "pan": -25},
      {"wave": "Digi Pad", "cutoff": 900, "res": 0.25, "fenv": 2.0, "fe": (3.5, 1, 4, 0.6, 5, 0.55, 4, 0.2),
       "ae": pad(2.8, 4.0), "level": 0.62, "lfo2": ("TRI", 0.09, 0, 0, "0", False, 0, 0.3, 0)},
      {"wave": "Breath", "fmode": "BPF", "cutoff": 1800, "res": 0.35, "ae": pad(3.0, 4.0, 0.8), "level": 0.32,
       "lfo1": ("RND", 0.3, 0, 0, "0", False, 0, 0.8, 0)})
# 5 - more dimensions than the room has: phased, flanged, never standing still
patch("Fourth Dimension", "PAD",
      {"ph": (420, 0.12, 0.75, 0.55, 0.65), "ch": (0.18, 0.75, 0.004, 0.55, 0.5), "rv": ("HALL 3", 0.03, 0.5, 5.5, 6300, 0.4),
       "aseq": "PH-DS-SP-EH", "analog": 0.3},
      {"wave": "Fat Saw", "cutoff": 1500, "res": 0.2, "fkf": 50, "ae": pad(1.0, 3.0), "level": 0.72, "pan": -35},
      {"wave": "Syn Saw 2", "fine": 9, "cutoff": 1700, "res": 0.2, "fkf": 50, "ae": pad(1.2, 3.0), "level": 0.62, "pan": 35},
      {"wave": "Spectrum 3", "coarse": 12, "cutoff": 6000, "ae": pad(2.0, 3.5, 0.8), "level": 0.3},
      {"wave": "Feedback", "coarse": -12, "cutoff": 900, "res": 0.3, "ae": pad(1.5, 3.0), "level": 0.4})
# 6 - the nasty resonance: both filters in a row (TYPE 2), the resonance up, the converters complaining
patch("Nasty Reso", "BASS",
      {"solo": "legato", "porta": (0.04, "LEGATO", "TIME"), "ab": 2, "ch": None, "rv": ("ROOM 1", 0.004, 0.4, 0.5, 5000, 0.1),
       "ds": ("OVERDRIVE", 0.28, 0.62), "eq": (200, 3, 800, 1, 0, 8000, 2)},
      {"wave": "Syn Saw 1", "cutoff": 180, "res": 0.62, "fkf": 30, "fenv": 6.0, "fvelo": 30,
       "fe": (0.001, 1, 0.22, 0.25, 0.4, 0.15, 0.1, 0), "ae": ORGAN, "level": 0.85},
      {"wave": "Syn Square", "coarse": -12, "fine": -4, "cutoff": 260, "res": 0.55, "fkf": 30, "fenv": 5.0, "fvelo": 30,
       "fe": (0.001, 1, 0.3, 0.3, 0.5, 0.2, 0.1, 0), "ae": (0.001, 1, 0.3, 0.8, 1, 0.75, 0.08), "velo": 25, "level": 0.9,
       "c1": [("CUTOFF", 35)], "c2": [("RES", 25)]})
# 7 - the slow sync lead: tone A the master, B's pitch envelope sweeping its harmonics
patch("Slow Sync", "LEAD",
      {"solo": "legato", "syncm": "A", "porta": (0.09, "LEGATO", "TIME"), "dl": (0.42, 0.3, 0.28, 0.3, 0.56, 0.3, 0.38),
       "rv": ("HALL 1", 0.02, 0.5, 2.2, 6300, 0.24), "ch": (0.5, 0.4, 0.01, 0, 0.35)},
      {"wave": "Analog Saw", "cutoff": 5000, "ae": ORGAN, "level": 0.35, "lfo1": vib(5.5, 0.5, 0.8, 0.16), "c1": [("P-LFO1", 30)]},
      {"wave": "Syn Saw 1", "sync": True, "pe": (19, 1.8, 7, 0, 7, 0.3, 7), "cutoff": 6500, "res": 0.15,
       "ae": (0.005, 1, 0.5, 0.9, 1, 0.9, 0.3), "level": 0.82, "lfo1": vib(5.5, 0.5, 0.8, 0.16),
       "c1": [("P-LFO1", 30)], "c2": [("PITCH", 20)]})
# 8 - a bell pad as fantasy-film as it gets: FM bells, a string bed, a breath of choir, the hall forever
patch("Fantasy Bells", "BELL",
      {"rv": ("HALL 4", 0.03, 0.5, 7.5, 6300, 0.46), "ch": (0.35, 0.55, 0.012, 0.1, 0.55),
       "dl": (0.5, 0.2, 0.375, 0.25, 0.625, 0.25, 0.3)},
      {"wave": "FM Bell", "ae": (0.001, 1, 2.5, 0.4, 6, 0, 3.0), "atkf": 2, "velo": 40, "level": 0.72, "pan": -20},
      {"wave": "Celesta", "coarse": 12, "fine": 5, "ae": (0.001, 1, 1.5, 0.3, 3, 0, 2.5), "velo": 45, "level": 0.45, "pan": 22},
      {"wave": "Str Ensemble", "cutoff": 2800, "fkf": 40, "ae": pad(1.2, 3.0), "level": 0.55, "lfo1": vib(5.4, 1.0, 1.5, 0.08)},
      {"wave": "Voice Ooh", "coarse": 12, "cutoff": 3000, "ae": pad(2.2, 3.5, 0.8), "level": 0.28})
# 9 - angels: three choirs - aah, ooh, a bell in the voice - in the biggest hall
patch("Angel Choir", "CHOIR",
      {"rv": ("HALL 4", 0.045, 0.55, 8.0, 6300, 0.5), "ch": (0.32, 0.6, 0.014, 0.1, 0.55), "eq": (200, 1, 1000, 1, -1, 8000, 3)},
      {"wave": "Choir", "cutoff": 5500, "fkf": 30, "ae": pad(0.9, 3.0), "level": 0.85, "pan": -20, "lfo1": vib(4.8, 1.0, 1.5, 0.1)},
      {"wave": "Voice Ooh", "coarse": 12, "fine": 3, "cutoff": 4000, "ae": pad(1.4, 3.2, 0.85), "level": 0.5, "pan": 22},
      {"wave": "Vox Bell", "coarse": 12, "ae": (0.002, 1, 1.5, 0.5, 3, 0.35, 3.0), "velo": 30, "level": 0.32},
      {"wave": "Breath Vox", "cutoff": 6000, "ae": pad(1.0, 2.5, 0.7), "level": 0.25})
# 10 - analog brass the digital way: fat saws, the filter swelling, the pitch scooping
patch("Analog Brass", "BRASS",
      {"analog": 0.45, "ch": (0.42, 0.55, 0.012, 0, 0.5), "rv": ("HALL 2", 0.02, 0.5, 2.4, 6300, 0.26)},
      {"wave": "Fat Saw", "cutoff": 380, "res": 0.22, "fkf": 50, "fenv": 4.0, "fvelo": 40, "fe": (0.09, 1, 0.6, 0.55, 1, 0.5, 0.35, 0),
       "pe": (-0.5, 0.06, 0, 0.1, 0, 0.2, 0), "ae": (0.025, 1, 0.5, 0.92, 1, 0.9, 0.35), "velo": 30, "level": 0.8, "pan": -15},
      {"wave": "Analog Saw", "fine": 6, "cutoff": 420, "res": 0.2, "fkf": 50, "fenv": 3.8, "fvelo": 40,
       "fe": (0.11, 1, 0.6, 0.55, 1, 0.5, 0.35, 0), "ae": (0.03, 1, 0.5, 0.92, 1, 0.9, 0.35), "velo": 30, "level": 0.7, "pan": 15},
      {"wave": "Brass", "coarse": 12, "cutoff": 1800, "fvelo": 45, "ae": (0.05, 1, 0.4, 0.7, 1, 0.6, 0.3), "velo": 45, "level": 0.32,
       "vr": ("HIGH", 90, 20)})
# 11 - bells over strings, the JD's signature layer
patch("Bell Strings", "PAD",
      {"rv": ("HALL 3", 0.03, 0.5, 5.0, 6300, 0.4), "ch": (0.4, 0.55, 0.012, 0.05, 0.55)},
      {"wave": "Strings", "cutoff": 3800, "fkf": 50, "ae": (0.4, 1, 1.5, 0.95, 2, 0.92, 1.8), "level": 0.8, "pan": -15,
       "lfo1": vib(5.5, 0.7, 1.4, 0.08)},
      {"wave": "Vibes", "coarse": 12, "ae": (0.001, 1, 2, 0.4, 4, 0, 2.5), "velo": 40, "level": 0.55, "pan": 18,
       "lfo2": ("TRI", 5.0, 0, 0, "0", False, 0, 0, 0.15)},
      {"wave": "Bell", "coarse": 24, "ae": (0.001, 1, 1.5, 0.3, 3, 0, 2.0), "velo": 50, "level": 0.25})
# 12 - music for the space between the stars: the pad, the wind, and a bell that answers when the key lets go
patch("Starfield", "PAD",
      {"rv": ("HALL 4", 0.06, 0.5, 9.5, 5000, 0.5), "dl": (0.75, 0.3, 0.5, 0.3, 1.0, 0.3, 0.45), "ch": (0.2, 0.65, 0.015, 0.1, 0.5),
       "bal": 60},
      {"wave": "Digi Pad", "cutoff": 1200, "res": 0.3, "fkf": 30, "ae": pad(3.0, 5.0), "level": 0.72, "pan": -25,
       "lfo1": ("TRI", 0.07, 0, 0, "0", False, 0, 0.4, 0)},
      {"wave": "Spectrum 2", "coarse": 7, "cutoff": 2400, "ae": pad(4.0, 5.0, 0.85), "level": 0.5, "pan": 25},
      {"wave": "Wind", "fmode": "BPF", "cutoff": 2000, "res": 0.3, "ae": pad(4.0, 5.0, 0.8), "level": 0.38},
      {"wave": "Glass Bell", "coarse": 12, "td": ("K-OFF N", 0.0), "ae": (0.001, 1, 2.5, 0.3, 4, 0, 2.5), "velo": 30, "level": 0.5,
       "panmode": "RND"})
# 13 - a flanged voice: the chorus fed back on itself
patch("Flange Vox", "CHOIR",
      {"ch": (0.15, 0.7, 0.003, 0.72, 0.6), "rv": ("HALL 2", 0.03, 0.5, 4.0, 6300, 0.38)},
      {"wave": "Voice Aah", "cutoff": 6000, "ae": pad(0.6, 2.5), "level": 0.85, "lfo1": vib(5.0, 0.8, 1.2, 0.1)},
      {"wave": "Syn Saw 2", "cutoff": 1800, "fkf": 50, "ae": pad(0.8, 2.5), "level": 0.38, "fine": 5})
# 14 - clear bells: glockenspiel, celesta and FM glass together, as bright as the converters allow
patch("Clear Bells", "BELL",
      {"rv": ("HALL 2", 0.02, 0.55, 3.5, 10000, 0.34), "dl": (0.3, 0.2, 0.225, 0.25, 0.45, 0.25, 0.2), "eh": (0.45, 0.4),
       "ch": (0.5, 0.35, 0.01, 0, 0.35)},
      {"wave": "Glocken", "coarse": 12, "ae": (0.001, 1, 1.5, 0.3, 3, 0, 1.8), "velo": 45, "level": 0.6, "pan": -15},
      {"wave": "Celesta", "ae": (0.001, 1, 2, 0.3, 3, 0, 2.0), "velo": 40, "level": 0.6, "pan": 15},
      {"wave": "Glass Bell", "coarse": 24, "ae": (0.001, 1, 1.2, 0.2, 2, 0, 1.5), "velo": 50, "level": 0.35})
# 15 - the sample-and-hold laboratory: the resonant filter jumping, the delay throwing it back
patch("S&H Lab", "FX",
      {"dl": (0.375, 0.4, 0.1875, 0.4, 0.5625, 0.4, 0.45), "rv": ("ROOM 2", 0.01, 0.5, 1.4, 6300, 0.22), "ch": None,
       "ds": ("MELLOW DRIVE", 0.2, 0.75)},
      {"wave": "Syn Saw 1", "cutoff": 900, "res": 0.68, "fkf": 50, "ae": (0.003, 1, 0.3, 0.9, 1, 0.9, 0.4), "level": 0.75,
       "lfo1": ("S&H", 7.5, 0, 0, "0", False, 0, 2.6, 0), "c1": [("LFO1-R", 30)], "c2": [("F-LFO1", 30)]},
      {"wave": "Syn Square", "coarse": -12, "cutoff": 600, "res": 0.4, "ae": (0.003, 1, 0.3, 0.9, 1, 0.9, 0.4), "level": 0.45,
       "lfo1": ("S&H", 7.5, 0, 0, "0", False, 0, 2.0, 0)})
# 16 - golden sand: shimmering, side to side, the spectrum lifting the highs
patch("Golden Sand", "PAD",
      {"sp": ([2, -2, -1, 3, 5, 6], 3), "rv": ("HALL 3", 0.035, 0.5, 5.5, 8000, 0.42), "dl": (0.5, 0.15, 0.25, 0.3, 0.75, 0.3, 0.3),
       "ch": (0.45, 0.55, 0.011, 0.05, 0.5)},
      {"wave": "Syn Pulse 1", "cutoff": 2500, "res": 0.2, "fkf": 50, "ae": pad(0.7, 3.0), "level": 0.62, "panmode": "ALT-L", "pan": 40,
       "lfo1": ("TRI", 0.3, 0, 0, "0", False, 0.06, 0.3, 0)},
      {"wave": "Wire Str", "coarse": 12, "cutoff": 6000, "ae": (0.001, 1, 1, 0.4, 3, 0.25, 2.5), "velo": 35, "level": 0.5,
       "panmode": "ALT-R", "pan": 40},
      {"wave": "Str Ensemble", "cutoff": 3000, "ae": pad(1.4, 3.0), "level": 0.5})
# 17 - the killer pad: seven saws, a second layer an octave down, everything wide
patch("Killer Pad", "PAD",
      {"analog": 0.3, "ch": (0.5, 0.6, 0.012, 0.1, 0.6), "rv": ("HALL 2", 0.025, 0.5, 4.5, 6300, 0.38),
       "eq": (200, 4, 630, 1, -2, 8000, 3)},
      {"wave": "Super Saw", "cutoff": 2600, "res": 0.15, "fkf": 50, "fenv": 1.5, "fe": (0.6, 1, 1.5, 0.7, 2, 0.6, 2, 0.4),
       "ae": pad(0.35, 2.5), "level": 0.8, "pan": -30},
      {"wave": "Super Saw", "fine": 8, "cutoff": 2400, "res": 0.15, "fkf": 50, "fenv": 1.5, "fe": (0.7, 1, 1.5, 0.7, 2, 0.6, 2, 0.4),
       "ae": pad(0.4, 2.5), "level": 0.78, "pan": 30},
      {"wave": "Fat Saw", "coarse": -12, "cutoff": 900, "ae": pad(0.4, 2.5), "level": 0.55},
      {"wave": "Syn Square", "coarse": 12, "cutoff": 3000, "ae": pad(1.2, 2.5, 0.8), "level": 0.25})
# 18 - pure glass: bowed and struck, the struck one only when played hard
patch("Pure Glass", "BELL",
      {"rv": ("HALL 3", 0.03, 0.5, 6.0, 10000, 0.42), "ch": (0.25, 0.5, 0.012, 0, 0.4)},
      {"wave": "Bowed Glass", "cutoff": 7000, "ae": pad(0.8, 3.5), "level": 0.75, "lfo1": vib(4.5, 1.0, 1.5, 0.05)},
      {"wave": "Glass Wave", "coarse": 12, "cutoff": 9000, "ae": (0.002, 1, 1.5, 0.4, 3, 0.2, 2.5), "velo": 35, "level": 0.42},
      {"wave": "Crystal", "coarse": 24, "ae": (0.001, 1, 1.5, 0.3, 3, 0, 2), "velo": 50, "level": 0.4, "vr": ("HIGH", 80, 30)})
# 19 - the crystal FM piano of the time: the bark when struck hard, the chorus, the shimmer
patch("Crystal Tines", "KEY",
      {"ch": (0.65, 0.45, 0.008, 0, 0.5), "rv": ("HALL 1", 0.015, 0.55, 2.2, 8000, 0.26), "eq": (200, 2, 2500, 1, 2, 8000, 3)},
      {"wave": "FM EP", "ae": (0.001, 1, 3, 0.45, 6, 0, 0.5), "atkf": 3, "velo": 40, "level": 0.85, "pan": -10,
       "lfo2": ("TRI", 4.8, 0, 0, "0", False, 0, 0, 0.1)},
      {"wave": "Tine", "coarse": 12, "ae": (0.001, 1, 1.5, 0.3, 3, 0, 0.4), "velo": 50, "level": 0.32, "pan": 15},
      {"wave": "Crystal EP", "fine": 7, "ae": (0.001, 1, 2.5, 0.4, 5, 0, 0.5), "velo": 35, "level": 0.45, "pan": 12})
# 20 - thunder from the resonance: band-pass sweeps, the ring after the filters (TYPE 5)
patch("Thunder Reso", "FX",
      {"ab": 5, "rv": ("HALL 4", 0.05, 0.5, 7.0, 5000, 0.45), "dl": (0.6, 0.3, 0.45, 0.25, 0.75, 0.25, 0.4),
       "ph": (300, 0.08, 0.6, 0.4, 0.4)},
      {"wave": "Syn Saw 1", "fmode": "BPF", "cutoff": 500, "res": 0.75, "ae": pad(1.0, 3.0), "level": 0.85,
       "lfo1": ("TRI", 0.08, 0, 0, "0", False, 0, 2.2, 0)},
      {"wave": "Syn Square", "coarse": 7, "cutoff": 2500, "res": 0.3, "ae": pad(1.5, 3.0), "level": 0.8,
       "lfo2": ("SIN", 0.13, 0, 0, "0", False, 0, 1.5, 0)},
      {"wave": "Pink Noise", "fmode": "BPF", "cutoff": 200, "res": 0.6, "fkf": 0, "ae": pad(2.0, 4.0, 0.8), "level": 0.45,
       "lfo1": ("RND", 0.25, 0, 0, "0", False, 0, 2.5, 0)})

# ================================================================================================ the rest ===
patch("Grand Piano", "KEY",
      {"rv": ("HALL 1", 0.015, 0.55, 2.2, 6300, 0.24), "ch": None, "eq": (200, 1, 2500, 1, 1, 8000, 2)},
      {"wave": "Piano", "cutoff": 3000, "fkf": 70, "fvelo": 45, "fenv": 2.0, "fe": (0.001, 1, 1.5, 0.5, 6, 0.3, 0.5, 0),
       "ae": (0.001, 1, 2.5, 0.5, 8, 0, 0.45), "atkf": 3, "velo": 40, "level": 0.9},
      {"wave": "Hammer", "coarse": 12, "cutoff": 4000, "ae": (0.001, 1, 0.06, 0, 0.05, 0, 0.05), "velo": 50, "level": 0.35})
patch("Tine Piano", "KEY",
      {"ch": (0.6, 0.45, 0.008, 0, 0.45), "rv": ("ROOM 2", 0.01, 0.5, 1.6, 6300, 0.22)},
      {"wave": "E.Piano", "cutoff": 1800, "fkf": 70, "fvelo": 45, "fenv": 2.5, "fe": (0.002, 1, 1.2, 0.3, 3, 0.15, 0.4, 0),
       "ae": (0.002, 1, 2.8, 0.45, 6, 0, 0.45), "atkf": 2, "velo": 40, "level": 0.85,
       "lfo2": ("TRI", 4.5, 0, 0, "0", False, 0, 0, 0.12)},
      {"wave": "Tine", "ae": (0.001, 1, 1.5, 0.3, 3, 0, 0.4), "velo": 45, "level": 0.45})
patch("Clavinet Nein", "KEY",
      {"ds": ("MELLOW DRIVE", 0.35, 0.65), "ph": (900, 0.6, 0.4, 0.3, 0.35), "rv": ("ROOM 1", 0.005, 0.5, 0.8, 6300, 0.15)},
      {"wave": "Clav", "cutoff": 3000, "res": 0.35, "fkf": 70, "fvelo": 40, "fenv": 1.6, "fe": (0.001, 1, 0.3, 0.3, 1, 0.2, 0.08, 0),
       "ae": (0.001, 1, 1.2, 0.5, 3, 0.3, 0.08), "velo": 40, "level": 0.85, "c2": [("CUTOFF", 30)]})
patch("Orgel Nein", "KEY",
      {"ds": ("MELLOW DRIVE", 0.25, 0.7), "ch": (6.5, 0.35, 0.004, 0.1, 0.6), "rv": ("ROOM 2", 0.01, 0.5, 1.3, 6300, 0.2)},
      {"wave": "Organ 1", "ae": ORGAN, "velo": 0, "level": 0.8, "lfo1": ("TRI", 6.2, 0, 0, "0", False, 0, 0, 0), "c1": [("P-LFO1", 20)]},
      {"wave": "Organ 2", "coarse": 12, "ae": (0.001, 1, 0.45, 0.25, 1, 0.2, 0.03), "velo": 0, "level": 0.5})
patch("Cathedral", "KEY",
      {"rv": ("HALL 4", 0.05, 0.6, 7.5, 5000, 0.5), "ch": None},
      {"wave": "Pipe Organ", "ae": (0.03, 1, 0, 1, 0, 1, 0.5), "level": 0.85},
      {"wave": "Pipe Organ", "coarse": 12, "ae": (0.05, 1, 0, 1, 0, 1, 0.5), "level": 0.5},
      {"wave": "Flute", "coarse": 19, "ae": (0.06, 1, 0, 1, 0, 1, 0.5), "level": 0.3})
patch("Harpsichord", "KEY",
      {"rv": ("ROOM 2", 0.01, 0.55, 1.4, 8000, 0.2), "ch": None},
      {"wave": "Harpsichord", "cutoff": 6000, "ae": (0.001, 1, 1.5, 0.4, 4, 0, 0.15), "velo": 10, "level": 0.85},
      {"wave": "Harpsichord", "coarse": 12, "fine": 3, "cutoff": 5000, "ae": (0.001, 1, 1.2, 0.35, 3, 0, 0.15), "level": 0.45})
patch("Mallet Mix", "BELL",
      {"rv": ("HALL 1", 0.015, 0.5, 2.0, 8000, 0.3), "ch": (0.5, 0.3, 0.008, 0, 0.3)},
      {"wave": "Marimba", "velo": 40, "level": 0.8, "ae": (0.001, 1, 1, 0.5, 2, 0, 0.5), "pan": -12},
      {"wave": "Kalimba", "coarse": 12, "velo": 45, "level": 0.45, "ae": (0.001, 1, 1, 0.4, 2, 0, 0.4), "pan": 14})
patch("Steel Drums", "BELL",
      {"rv": ("ROOM 2", 0.01, 0.5, 1.6, 8000, 0.22), "dl": (0.25, 0.15, 0.375, 0.15, 0.5, 0.15, 0.2)},
      {"wave": "Steel Drum", "velo": 40, "level": 0.85, "ae": (0.001, 1, 1, 0.4, 2, 0, 0.4)})
patch("Gamelan", "BELL",
      {"rv": ("HALL 3", 0.02, 0.5, 4.5, 6300, 0.36)},
      {"wave": "Gamelan", "velo": 40, "level": 0.8, "ae": (0.001, 1, 3, 0.4, 5, 0, 2.5)},
      {"wave": "Tubular", "coarse": -12, "velo": 40, "level": 0.4, "ae": (0.001, 1, 3, 0.4, 5, 0, 2.5)})
patch("Pizz & Harp", "KEY",
      {"rv": ("HALL 2", 0.02, 0.5, 3.0, 6300, 0.32), "ch": (0.4, 0.4, 0.01, 0, 0.35)},
      {"wave": "Harp", "ae": (0.001, 1, 2, 0.5, 4, 0, 1.0), "velo": 35, "level": 0.8, "pan": -15},
      {"wave": "Pizz", "coarse": 12, "ae": (0.001, 1, 0.3, 0.4, 0.5, 0, 0.2), "velo": 40, "level": 0.5, "pan": 18})
patch("Nylon Guitar", "KEY",
      {"rv": ("ROOM 2", 0.01, 0.5, 1.5, 6300, 0.2), "ch": (0.5, 0.3, 0.008, 0, 0.3)},
      {"wave": "Nylon Gtr", "ae": (0.001, 1, 2, 0.5, 4, 0, 0.4), "velo": 35, "level": 0.85})
patch("Koto Garden", "KEY",
      {"rv": ("HALL 1", 0.02, 0.5, 2.5, 6300, 0.3), "dl": (0.4, 0.2, 0.3, 0.2, 0.6, 0.2, 0.25)},
      {"wave": "Koto", "pe": (0.6, 0.06, 0, 0.1, 0, 0.1, 0), "ae": (0.001, 1, 1.5, 0.4, 3, 0, 0.4), "velo": 40, "level": 0.85})

patch("Sync Bass", "BASS",
      {"solo": "legato", "syncm": "A", "ch": None, "rv": ("ROOM 1", 0.005, 0.4, 0.6, 5000, 0.1)},
      {"wave": "Syn Saw 1", "ae": ORGAN, "level": 0.25},
      {"wave": "Syn Saw 1", "sync": True, "coarse": 12, "pe": (14, 0.001, 14, 0.35, 0, 0.1, 0), "pevelo": 25, "cutoff": 2500,
       "res": 0.25, "fenv": 1.2, "fe": (0.001, 1, 0.4, 0.4, 1, 0.35, 0.1, 0), "ae": (0.001, 1, 0.6, 0.85, 1, 0.8, 0.1), "velo": 25,
       "level": 0.85})
patch("Fat Sub", "BASS",
      {"solo": "legato", "porta": (0.05, "LEGATO", "TIME"), "ch": None, "rv": None, "eq": (200, 4, 630, 1, -2, 8000, 0)},
      {"wave": "Syn Bass", "cutoff": 900, "res": 0.3, "fenv": 1.8, "fe": (0.001, 1, 0.2, 0.3, 0.6, 0.25, 0.1, 0),
       "ae": (0.001, 1, 0.4, 0.85, 1, 0.8, 0.08), "velo": 25, "level": 0.9},
      {"wave": "Sine", "coarse": -12, "ae": ORGAN, "level": 0.6})
patch("Ring Bass", "BASS",
      {"solo": "legato", "ab": 3, "rv": None, "ch": None, "ds": ("OVERDRIVE", 0.2, 0.7)},
      {"wave": "Sine", "coarse": 7, "ae": ORGAN, "level": 0.7},
      {"wave": "Syn Square", "cutoff": 1500, "res": 0.3, "fenv": 1.5, "fe": (0.001, 1, 0.3, 0.3, 1, 0.25, 0.1, 0),
       "ae": (0.001, 1, 0.5, 0.8, 1, 0.75, 0.08), "velo": 25, "level": 0.9},
      {"wave": "Sine", "coarse": -12, "ae": (0.001, 1, 0.5, 0.9, 1, 0.85, 0.08), "level": 0.6})
patch("Pluck Bass", "BASS",
      {"ch": None, "rv": None, "ds": ("LIGHT DIST", 0.15, 0.75)},
      {"wave": "Analog Saw", "cutoff": 220, "res": 0.55, "fkf": 50, "fvelo": 40, "fenv": 4.0, "fe": (0.001, 1, 0.18, 0.15, 0.4, 0.1, 0.1, 0),
       "ae": (0.001, 1, 0.5, 0.7, 1.5, 0.6, 0.08), "velo": 30, "level": 0.9},
      {"wave": "Analog Square", "coarse": -12, "cutoff": 600, "ae": (0.001, 1, 0.5, 0.7, 1.5, 0.6, 0.08), "level": 0.5})
patch("Digi Bass", "BASS",
      {"ch": (0.5, 0.3, 0.006, 0, 0.25), "rv": None},
      {"wave": "Digi Wave 2", "cutoff": 1400, "res": 0.35, "fenv": 1.5, "fe": (0.001, 1, 0.25, 0.3, 0.6, 0.25, 0.1, 0),
       "ae": (0.001, 1, 0.6, 0.75, 1.5, 0.7, 0.08), "velo": 30, "level": 0.85},
      {"wave": "Pick", "cutoff": 5000, "ae": (0.001, 1, 0.04, 0, 0.05, 0, 0.05), "level": 0.5})
patch("Split Bass/Pad", "SPLIT",
      {"rv": ("HALL 2", 0.02, 0.5, 3, 6300, 0.3), "ch": (0.4, 0.5, 0.01, 0, 0.45)},
      {"wave": "Syn Bass", "keys": (0, 59), "cutoff": 800, "res": 0.3, "fenv": 1.5, "fe": (0.001, 1, 0.25, 0.3, 0.6, 0.25, 0.1, 0),
       "ae": (0.001, 1, 0.5, 0.85, 1, 0.8, 0.1), "coarse": -12, "level": 0.9},
      {"wave": "Strings", "keys": (60, 127), "cutoff": 3500, "ae": (0.5, 1, 1.5, 0.9, 2, 0.88, 1.5), "level": 0.75, "pan": -15},
      {"wave": "Digi Pad", "keys": (60, 127), "fine": 6, "cutoff": 2500, "ae": (0.8, 1, 1.5, 0.9, 2, 0.88, 1.8), "level": 0.55, "pan": 15})

patch("Square Lead", "LEAD",
      {"solo": "legato", "porta": (0.08, "LEGATO", "TIME"), "dl": (0.42, 0.3, 0.28, 0.3, 0.56, 0.3, 0.4), "ch": (0.5, 0.4, 0.01, 0, 0.4)},
      {"wave": "Syn Pulse 1", "cutoff": 3500, "res": 0.2, "fenv": 0.8, "fe": (0.01, 1, 0.5, 0.6, 1, 0.55, 0.2, 0),
       "ae": (0.005, 1, 0.3, 0.9, 1, 0.9, 0.3), "level": 0.8, "lfo1": vib(5.4, 0.5, 1.0, 0.18), "c1": [("P-LFO1", 30)]},
      {"wave": "Syn Pulse 2", "fine": 8, "cutoff": 2500, "ae": (0.005, 1, 0.3, 0.9, 1, 0.9, 0.3), "level": 0.5, "pan": 20})
patch("Ring Lead", "LEAD",
      {"solo": "legato", "ab": 3, "dl": (0.33, 0.3, 0.25, 0.3, 0.5, 0.3, 0.3), "rv": ("HALL 2", 0.03, 0.5, 2.5, 6300, 0.25)},
      {"wave": "Syn Square", "coarse": 19, "ae": ORGAN, "level": 0.8},
      {"wave": "Syn Saw 1", "cutoff": 4000, "res": 0.2, "ae": (0.01, 1, 0.5, 0.9, 1, 0.9, 0.4), "level": 0.8,
       "lfo1": vib(5.5, 0.4, 1, 0.15), "c1": [("PITCH", 20)]},
      {"wave": "Syn Saw 1", "fine": 6, "cutoff": 2800, "ae": (0.01, 1, 0.5, 0.9, 1, 0.9, 0.4), "level": 0.42})
patch("Fuzz Lead", "LEAD",
      {"solo": "legato", "porta": (0.04, "LEGATO", "TIME"), "ds": ("FUZZ DIST", 0.55, 0.24), "dl": (0.375, 0.3, 0.25, 0.3, 0.5, 0.3, 0.4),
       "rv": ("HALL 1", 0.02, 0.5, 2, 6300, 0.2), "ch": None},
      {"wave": "Syn Saw 1", "cutoff": 2800, "res": 0.25, "fenv": 0.8, "fe": (0.02, 1, 0.4, 0.6, 1, 0.55, 0.3, 0),
       "ae": (0.005, 1, 0.3, 0.95, 1, 0.95, 0.3), "level": 0.75, "lfo1": vib(5.8, 0.5, 1, 0.2), "c1": [("P-LFO1", 30)]})
patch("Feedback Lead", "LEAD",
      {"solo": "legato", "porta": (0.05, "LEGATO", "TIME"), "ds": ("CRY DRIVE", 0.4, 0.55), "dl": (0.375, 0.3, 0.25, 0.3, 0.5, 0.3, 0.4),
       "rv": ("HALL 2", 0.02, 0.5, 2.5, 6300, 0.22)},
      {"wave": "Feedback", "cutoff": 3000, "res": 0.3, "ae": (0.01, 1, 0.3, 0.95, 1, 0.95, 0.3), "level": 0.72,
       "lfo1": vib(5.6, 0.6, 1, 0.2), "c1": [("P-LFO1", 35)], "c2": [("CUTOFF", 30)]})
patch("Breathy Flute", "LEAD",
      {"rv": ("HALL 2", 0.02, 0.5, 2.4, 6300, 0.28), "ch": None, "src": ("MOD", "BREATH")},
      {"wave": "Flute", "ae": (0.06, 1, 0.3, 0.9, 1, 0.9, 0.2), "level": 0.85, "lfo1": vib(5.0, 0.5, 1.2, 0.12), "velo": 20,
       "c2": [("LEVEL", 20)]},
      {"wave": "Chiff", "ae": (0.001, 1, 0.08, 0, 0.05, 0, 0.05), "level": 0.4, "velo": 40})
patch("Pan Flute", "LEAD",
      {"rv": ("HALL 3", 0.03, 0.5, 4.0, 6300, 0.36), "dl": (0.5, 0.2, 0.375, 0.2, 0.625, 0.2, 0.25)},
      {"wave": "Pan Pipe", "pe": (-0.5, 0.05, 0, 0.1, 0, 0.1, 0), "ae": (0.04, 1, 0.3, 0.85, 1, 0.85, 0.3), "level": 0.85,
       "lfo1": vib(4.8, 0.6, 1.2, 0.1)})
patch("Shakuhachi", "LEAD",
      {"rv": ("HALL 2", 0.02, 0.5, 3.0, 6300, 0.3)},
      {"wave": "Shakuhachi", "pe": (-1.0, 0.08, 0, 0.1, 0, 0.1, 0), "ae": (0.08, 1, 0.4, 0.8, 1, 0.8, 0.3), "level": 0.85,
       "lfo1": ("TRI", 5.2, 0.8, 1.5, "0", True, 0.25, 0, 0.1)})
patch("Sax Solo", "LEAD",
      {"solo": "legato", "porta": (0.03, "LEGATO", "TIME"), "rv": ("ROOM 2", 0.015, 0.5, 1.6, 6300, 0.22)},
      {"wave": "Sax", "cutoff": 2400, "fkf": 50, "fvelo": 40, "fenv": 1.2, "fe": (0.05, 1, 0.4, 0.7, 1, 0.65, 0.2, 0),
       "ae": (0.03, 1, 0.3, 0.9, 1, 0.9, 0.2), "velo": 30, "level": 0.85, "lfo1": vib(5.2, 0.4, 0.8, 0.14), "c1": [("P-LFO1", 25)]})

patch("Jein Brass", "BRASS",
      {"rv": ("HALL 1", 0.02, 0.5, 2.0, 6300, 0.24), "ch": (0.5, 0.45, 0.01, 0, 0.45)},
      {"wave": "Brass", "cutoff": 900, "res": 0.15, "fkf": 50, "fvelo": 35, "fenv": 2.2, "fe": (0.08, 1, 0.5, 0.6, 1, 0.55, 0.25, 0),
       "ae": (0.04, 1, 0.4, 0.9, 1, 0.9, 0.3), "velo": 35, "level": 0.85},
      {"wave": "Syn Brass", "fine": 5, "cutoff": 800, "fenv": 2.0, "fe": (0.1, 1, 0.5, 0.6, 1, 0.55, 0.25, 0),
       "ae": (0.05, 1, 0.4, 0.9, 1, 0.9, 0.3), "velo": 30, "level": 0.5})
patch("Horn Section", "BRASS",
      {"rv": ("HALL 2", 0.02, 0.5, 2.6, 6300, 0.3)},
      {"wave": "French Horn", "cutoff": 1500, "fkf": 50, "fvelo": 30, "fenv": 1.0, "fe": (0.1, 1, 0.5, 0.8, 1, 0.75, 0.3, 0),
       "ae": (0.06, 1, 0.4, 0.92, 1, 0.9, 0.35), "velo": 30, "level": 0.85},
      {"wave": "Trumpet", "coarse": 12, "cutoff": 2000, "ae": (0.05, 1, 0.4, 0.8, 1, 0.75, 0.3), "velo": 40, "level": 0.32})

patch("Glass Cathedral", "PAD",
      {"rv": ("HALL 3", 0.03, 0.5, 5.5, 6300, 0.42), "ch": (0.35, 0.55, 0.012, 0.1, 0.55), "analog": 0.25},
      {"wave": "Spectrum 2", "cutoff": 2400, "res": 0.15, "fkf": 50, "fenv": 1.0, "fe": (1.8, 1, 2.5, 0.6, 3, 0.5, 3, 0),
       "ae": pad(1.6, 3.2), "level": 0.8, "pan": -18, "lfo1": vib(5.2, 0.8, 1.5, 0.06)},
      {"wave": "Glass Wave", "coarse": 12, "cutoff": 9000, "ae": (0.002, 1, 1.4, 0.35, 2.5, 0.2, 2.8), "level": 0.62, "velo": 25, "pan": 22},
      {"wave": "Strings", "cutoff": 3200, "fkf": 30, "ae": pad(2.2, 3.5), "level": 0.6, "fine": 6, "pankf": 20})
patch("Warm Blanket", "PAD",
      {"rv": ("HALL 2", 0.02, 0.4, 3.5, 4000, 0.3), "ch": (0.25, 0.6, 0.015, 0, 0.55), "analog": 0.35},
      {"wave": "Triangle", "cutoff": 4000, "ae": pad(0.9, 2.5), "level": 0.8},
      {"wave": "Syn Saw 2", "fine": -6, "cutoff": 1200, "fkf": 50, "fenv": 1.0, "fe": (1.5, 1, 2, 0.6, 2, 0.5, 2, 0),
       "ae": pad(1.2, 2.5), "level": 0.58})
patch("Reverse Pad", "FX",
      {"rv": ("REVERSE", 0.02, 0.9, 0.4, 6300, 0.6), "ch": (0.3, 0.6, 0.012, 0.1, 0.5)},
      {"wave": "Spectrum 1", "cutoff": 3600, "res": 0.2, "ae": (1.2, 1, 1, 0.9, 1, 0.9, 1.2), "level": 1.0},
      {"wave": "Voice Ooh", "coarse": 12, "ae": (1.5, 1, 1, 0.9, 1, 0.9, 1.2), "level": 0.85})
patch("Noise Storm", "FX",
      {"rv": ("FLYING 2", 0.05, 0.5, 0.4, 6300, 0.5), "ph": (500, 0.1, 0.8, 0.5, 0.5)},
      {"wave": "White Noise", "fmode": "BPF", "cutoff": 1200, "res": 0.5, "fkf": 0, "lfo1": ("RND", 0.35, 0, 0, "0", False, 0, 2.5, 0),
       "ae": (0.8, 1, 2, 0.9, 2, 0.85, 4), "level": 1.0, "pan": -30},
      {"wave": "Pink Noise", "cutoff": 900, "res": 0.4, "fkf": 0, "lfo2": ("TRI", 0.07, 0, 0, "0", False, 0, 2.0, 0),
       "ae": (1.0, 1, 2, 0.9, 2, 0.85, 4), "level": 1.0, "pan": 30})
patch("Space Ship", "FX",
      {"rv": ("FLYING 1", 0.06, 0.5, 0.35, 6300, 0.5), "dl": (0.6, 0.3, 0.45, 0.3, 0.75, 0.3, 0.55)},
      {"wave": "Syn Square", "coarse": -5, "pe": (-24, 3, 12, 4, 0, 3, -24), "lfo1": ("S&H", 7, 0, 0, "0", False, 3, 0, 0),
       "ae": (0.8, 1, 3, 0.9, 3, 0.9, 4), "level": 0.9},
      {"wave": "Syn Saw 1", "cutoff": 2000, "res": 0.5, "lfo2": ("TRI", 0.12, 0, 0, "0", False, 0, 1.5, 0),
       "ae": (1.0, 1, 3, 0.9, 3, 0.9, 4), "level": 1.0})
patch("Gated Hit", "FX",
      {"rv": ("GATE", 0.0, 0.8, 0.3, 6300, 0.55), "ds": ("OVERDRIVE", 0.3, 0.7), "ch": None},
      {"wave": "Syn Saw 1", "cutoff": 3000, "res": 0.2, "fenv": 2.0, "fe": (0.001, 1, 0.15, 0.3, 0.5, 0.2, 0.1, 0),
       "ae": (0.001, 1, 0.25, 0.4, 0.5, 0.2, 0.1), "velo": 30, "level": 0.8},
      {"wave": "Clap", "ae": (0.001, 1, 0.3, 0.5, 0.3, 0, 0.1), "velo": 40, "level": 0.6})
patch("Tin Can Rhythm", "FX",
      {"dl": (0.25, 0.4, 0.125, 0.35, 0.375, 0.35, 0.35), "rv": ("ROOM 1", 0.005, 0.5, 0.7, 6300, 0.2)},
      {"wave": "Can", "ae": (0.001, 1, 0.3, 0.3, 0.5, 0, 0.2), "velo": 50, "level": 0.85, "panmode": "RND"},
      {"wave": "Metal Noise", "coarse": 24, "fmode": "HPF", "cutoff": 6000, "ae": (0.001, 1, 0.08, 0, 0.1, 0, 0.05), "velo": 50, "level": 0.4})
patch("Pulse Seq", "SEQ",
      {"dl": (0.375, 0.45, 0.1875, 0.35, 0.5625, 0.35, 0.45), "rv": ("ROOM 2", 0.01, 0.5, 1.2, 6300, 0.18), "ch": None},
      {"wave": "Syn Pulse 2", "cutoff": 1800, "res": 0.45, "fkf": 50, "fvelo": 40, "fenv": 2.5, "fe": (0.001, 1, 0.12, 0.1, 0.3, 0, 0.08, 0),
       "ae": (0.001, 1, 0.25, 0.3, 0.5, 0, 0.1), "velo": 30, "level": 0.9})
patch("Velocity Layer", "KEY",
      {"rv": ("HALL 1", 0.02, 0.5, 2.2, 6300, 0.26), "ch": (0.5, 0.45, 0.01, 0, 0.4)},
      {"wave": "Triangle", "ae": (0.005, 1, 1.5, 0.5, 4, 0.2, 0.5), "level": 0.8, "vr": ("LOW", 90, 20)},
      {"wave": "Syn Saw 2", "cutoff": 3500, "fvelo": 40, "fenv": 1.2, "fe": (0.001, 1, 0.6, 0.4, 1, 0.3, 0.3, 0),
       "ae": (0.002, 1, 1.5, 0.5, 4, 0.2, 0.5), "velo": 30, "level": 0.8, "vr": ("HIGH", 90, 20)})
patch("Spectrum Keys", "KEY",
      {"sp": ([4, -3, 2, 6, -4, 5], 2), "ch": (0.5, 0.4, 0.008, 0, 0.4), "rv": ("ROOM 2", 0.01, 0.5, 1.5, 6300, 0.22)},
      {"wave": "Spectrum 1", "cutoff": 2500, "fkf": 70, "fvelo": 40, "fenv": 1.5, "fe": (0.001, 1, 0.8, 0.35, 2, 0.2, 0.3, 0),
       "ae": (0.002, 1, 2, 0.4, 4, 0.1, 0.4), "velo": 35, "level": 0.85})
patch("Enhanced Pluck", "KEY",
      {"eh": (0.6, 0.6), "dl": (0.3, 0.25, 0.2, 0.25, 0.4, 0.25, 0.3), "rv": ("HALL 1", 0.01, 0.5, 2, 6300, 0.24)},
      {"wave": "Steel Gtr", "ae": (0.001, 1, 0.8, 0.4, 2.5, 0, 0.35), "atkf": 3, "velo": 35, "level": 0.85},
      {"wave": "Syn Pluck", "coarse": 12, "ae": (0.001, 1, 0.3, 0.2, 0.5, 0, 0.2), "level": 0.4, "velo": 40})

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
