#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Rodrigo Albano
"""Rick Wright - sounds stored by 0.2 .. 0.7 brought into 0.8's form: tools/rw_migrate.py -> firmware/gen/rw_migrate.h
(committed; a build does not need to run this).

Those versions stored a sound in the layout of the fork's parameter table: 67 values of 0 .. 127, each read by that
table's law (a square, a 0 .. 127 index into a time table, ...). 0.8's values are in the panel's units (rw_params.h,
rw_tables.py). For every old value this finds the new one that sounds nearest - the old law is evaluated, then the
new law is searched for the closest result - and writes the answers as lookup tables: the firmware converts a stored
sound with them at its first start, and the factory bank was converted with the same tables (tools/rw_bank.py reads
the result, firmware/bank/factory.txt).

The old laws below are stated from what the stored numbers did in 0.7, to read its saves; nothing of that table is
used to make sound."""
import math
import sys
from pathlib import Path
sys.path.insert(0, str(Path(__file__).parent))
import rw_tables as T

# the old layout: index of each value in a stored sound of 0.2 .. 0.7 (the name: 10 characters from 67)
OLD = ("O1_WAVE O1_PW O1_LVL NOISE O2_WAVE O2_PW O2_LVL O2_SEMI SYNC XMOD ENV_O2 O2_FINE CUTOFF RESO FENV_AMT KEYTRK "
       "FTYPE DRIVE VEL_FLT VEL_AMP FA FD FS FR AA AD AS AR LFO_SHAPE LFO_RATE LFO_DELAY LFO_PHASE LFO_PITCH LFO_PWM "
       "LFO_FLT LFO_AMP LFO_PITCH_TO LFO_PWM_TO MODE UNI_N UNI_DET GLIDE VINTAGE SPREAD BEND VOLUME MOD_DEPTH ARP_MODE "
       "ARP_DIV ARP_OCT ARP_GATE FMORPH ENGINE X1 X2 X3 CHO_RATE CHO_DEPTH CHO_MIX DLY_TIME DLY_FB DLY_TONE DLY_MIX "
       "REV_SIZE REV_DAMP REV_PRE REV_MIX").split()
OLD_NAME_AT = 67
OLD_BYTES = 80


def near(want, law, lo, hi, log=True):
    """the v in lo .. hi whose law(v) is nearest to want (on a logarithmic scale for what is heard as a ratio)"""
    def far(v):
        g = law(v)
        if log:
            return abs(math.log(max(g, 1e-12) / max(want, 1e-12)))
        return abs(g - want)
    return min(range(lo, hi + 1), key=far)


def clamp(v, lo, hi):
    return max(lo, min(hi, int(v)))


def rnd(x):
    return int(math.floor(x + 0.5))


def level(v):               # a square-law mixer level -> half-decibel steps
    q = (v * v) >> 7
    return 0 if q == 0 else near(q / 126.0, T.level_gain, 1, 100)


def old_time_ms(v): return 0.5 * 20000.0 ** (v / 127.0)
def times(v): return near(old_time_ms(v), T.time_ms, 0, 200)
def pct(v): return clamp(rnd(v * 100 / 127.0), 0, 100)
def same(v): return v
def width(v): return clamp(rnd((2 * v + 1) * 100 / 256.0), 1, 99)


def pick(*m):
    return lambda v: m[v] if v < len(m) else m[0]


def depth(scale, mul):      # an LFO depth: the old square law x scale, in 1/256 semitone
    def f(v):
        q = ((v * v) >> 7) * scale
        return 0 if q == 0 else near(q, lambda n: T.depth_q8(n) * mul, 1, 127)
    return f


def drive(v): return clamp(rnd(80 * math.log10(1 + 15 * v * v / 16129.0)), 0, 96)


def volume(v):
    if v == 0: return 0
    db = 40 * math.log10(v / 100.0) if v <= 100 else 20 * math.log10(2.0) * (v - 100) / 9.0
    return clamp(128 + rnd(4 * db), 1, 200)


def glide(v): return 0 if v == 0 else near(5.0 * 1000.0 ** (v / 127.0), T.glide_ms, 1, 100)
def lfo_rate(v): return near(0.05 * 600.0 ** (v / 127.0), T.lfo_hz, 0, 200)


def lfo_wait(v):
    ms = 5000.0 * (v / 127.0) ** 2
    return 0 if round(ms / 1000 * T.FS / T.BLK) == 0 else near(ms, T.lfo_wait_ms, 1, 100)


def cho_rate(v): return near((10 + ((v * v * 590) >> 14)) / 100.0, T.chorus_hz, 0, 100)


def echo_tone(v):
    share = clamp(((v * v) >> 6) + 8, 8, 256) / 256.0
    if share >= 1.0: return 100
    return near(-math.log(1 - share) * T.FS / (2 * math.pi), T.echo_tone_hz, 0, 99)


def room_time(v):
    d = (12000 + ((v * v * 19500) >> 14)) / 32768.0
    return near(-3.0 * T.ROOM_REF / T.FS / math.log10(d), T.room_seconds, 0, 127)


def gate(v): return 100 if v >= 127 else clamp(rnd((v + 1) * 100 / 128.0), 1, 99)


# new value <- (old value's name, the conversion)
MAP = {
    "ENGINE": ("ENGINE", lambda v: v if v < 4 else 0),
    "A_SHAPE": ("O1_WAVE", lambda v: v & 3), "A_WIDTH": ("O1_PW", width), "A_LEVEL": ("O1_LVL", level),
    "B_SHAPE": ("O2_WAVE", lambda v: v & 3), "B_WIDTH": ("O2_PW", width), "B_LEVEL": ("O2_LVL", level),
    "B_PITCH": ("O2_SEMI", lambda v: clamp(v, 0, 48)), "B_FINE": ("O2_FINE", lambda v: clamp(128 + (v - 64) * 2, 0, 255)),
    "NOISE": ("NOISE", level), "SYNC": ("SYNC", lambda v: 1 if v else 0), "CROSS": ("XMOD", lambda v: (v * v) >> 7),
    "B_SWEEP": ("ENV_O2", lambda v: clamp(96 + rnd((v - 64) * 97 / 64.0), 0, 192)),
    "CUTOFF": ("CUTOFF", lambda v: 2 * v), "RESO": ("RESO", lambda v: clamp(rnd(v * 200 / 127.0), 0, 200)),
    "FILTER": ("FTYPE", pick(1, 3, 2, 4, 0, 5)), "BLEND": ("FMORPH", lambda v: clamp(rnd(v * 100 / 128.0), 0, 100)),
    "CONTOUR": ("FENV_AMT", lambda v: clamp(127 + rnd((v - 64) * 390 / 192.0), 0, 254)),
    "FOLLOW": ("KEYTRK", lambda v: clamp(rnd(v * 100 / 128.0), 0, 150)),
    "PUSH": ("DRIVE", drive), "VEL_CUT": ("VEL_FLT", pct), "VEL_LEVEL": ("VEL_AMP", pct),
    "C_RISE": ("FA", times), "C_FALL": ("FD", times), "C_HOLD": ("FS", lambda v: clamp(rnd(v * 200 / 127.0), 0, 200)), "C_FADE": ("FR", times),
    "L_RISE": ("AA", times), "L_FALL": ("AD", times), "L_HOLD": ("AS", lambda v: clamp(rnd(v * 200 / 127.0), 0, 200)), "L_FADE": ("AR", times),
    "LFO_SHAPE": ("LFO_SHAPE", pick(0, 2, 1, 3, 4, 5)), "LFO_RATE": ("LFO_RATE", lfo_rate), "LFO_WAIT": ("LFO_DELAY", lfo_wait),
    "LFO_START": ("LFO_PHASE", pick(1, 0, 2)),
    "LFO_PITCH": ("LFO_PITCH", depth(24, 1)), "LFO_WIDTH": ("LFO_PWM", lambda v: clamp(rnd(((v * v) >> 7) * 256 / 328.0), 0, 100)),
    "LFO_CUT": ("LFO_FLT", depth(97, 4)), "LFO_LEVEL": ("LFO_AMP", pct),
    "LFO_PITCH_ON": ("LFO_PITCH_TO", pick(1, 2, 0)), "LFO_WIDTH_ON": ("LFO_PWM_TO", pick(1, 2, 0)), "WHEEL": ("MOD_DEPTH", same),
    "PLAY": ("MODE", pick(0, 2, 3, 1)), "STACK": ("UNI_N", lambda v: clamp(v, 1, 8)),
    "DETUNE": ("UNI_DET", lambda v: clamp((v * v) >> 6, 0, 252)), "GLIDE": ("GLIDE", glide),
    "DRIFT": ("VINTAGE", pct), "WIDE": ("SPREAD", pct), "BEND": ("BEND", lambda v: clamp(v, 0, 24)), "LEVEL": ("VOLUME", volume),
    "ARP": ("ARP_MODE", lambda v: v if v < 6 else 0), "ARP_STEP": ("ARP_DIV", lambda v: v if v < 7 else 3),
    "ARP_RANGE": ("ARP_OCT", lambda v: clamp(v, 1, 4)), "ARP_GATE": ("ARP_GATE", gate),
    "CHO_RATE": ("CHO_RATE", cho_rate), "CHO_DEPTH": ("CHO_DEPTH", pct), "CHO_MIX": ("CHO_MIX", pct),
    "ECHO_TIME": ("DLY_TIME", lambda v: v if v < 7 else 3), "ECHO_FB": ("DLY_FB", lambda v: clamp(rnd(v * 250 * 200 / 32768.0), 0, 194)),
    "ECHO_TONE": ("DLY_TONE", echo_tone), "ECHO_MIX": ("DLY_MIX", pct),
    "ROOM_TIME": ("REV_SIZE", room_time), "ROOM_DAMP": ("REV_DAMP", lambda v: clamp(rnd(v * 49 / 62.0), 0, 100)),
    "ROOM_PRE": ("REV_PRE", same), "ROOM_MIX": ("REV_MIX", pct),
}
# the engine's own three, per engine (POLY has none)
ENGINE_MAP = [
    [lambda v: 0, lambda v: 0, lambda v: 0],
    [level, lambda v: v >> 1, pct],
    [level, level, pct],
    [lambda v: clamp(v, 0, 4), lambda v: clamp(96 + rnd((v - 64) * 1.5), 0, 192), lambda v: clamp(int((v - 64) / 8.0) + 8, 0, 16)],
]
FIXED = {"TRIM": 24}


def drums_drive(v):         # the kits' DRIVE was 1 .. 4 times in, straight with the knob
    return clamp(rnd(80 * math.log10(1 + v * 6 / 256.0)), 0, 96)


def new_names():
    src = (Path(__file__).resolve().parents[1] / "firmware" / "src" / "rw_params.h").read_text()
    body = src[src.index("SP_ENGINE, SP_E1"):src.index("NSP\n")]
    import re
    body = re.sub(r"/\*.*?\*/", "", body, flags=re.S)
    return [x.strip()[3:] for x in body.split(",") if x.strip()]


def convert(old):
    """a stored sound of 0.2 .. 0.7 (67 values) -> {new name: value}"""
    o = dict(zip(OLD, old))
    out = {}
    eng = o["ENGINE"] if o["ENGINE"] < 4 else 0
    for n in new_names():
        if n in ("E1", "E2", "E3"):
            k = int(n[1]) - 1
            out[n] = ENGINE_MAP[eng][k](min(127, o["X%d" % (k + 1)]))
        elif n in FIXED:
            out[n] = FIXED[n]
        else:
            src, f = MAP[n]
            out[n] = f(min(127, o[src]))
    if eng == 3: out["PUSH"] = drums_drive(min(127, o["DRIVE"]))
    return out


def main(path):
    names = new_names()
    blobs, rows, eng_rows = [], [], []

    def table(f):
        t = bytes(f(v) for v in range(128))
        while len(t) > 1 and t[-1] == t[-2]: t = t[:-1]      # (the index is held at the last entry)
        if t not in blobs: blobs.append(t)
        return blobs.index(t)
    for n in names:
        if n in ("E1", "E2", "E3"): rows.append((0, 255, n))
        elif n in FIXED: rows.append((FIXED[n], 254, n))
        else: rows.append((OLD.index(MAP[n][0]), table(MAP[n][1]), n))
    for e in range(4):
        eng_rows.append([table(f) for f in ENGINE_MAP[e]])
    drums_push = table(drums_drive)
    at, flat = [], []
    for b in blobs:
        at.append((len(flat), len(b))); flat += list(b)
    out = ["/* SPDX-License-Identifier: GPL-3.0-only */", "/* Copyright (C) 2026 Rodrigo Albano */",
           "/* Rick Wright: written by tools/rw_migrate.py - change that, not this.",
           " * A sound stored by 0.2 .. 0.7 (67 values of the fork's table, the name from 67) into 0.8's (rw_params.h):",
           " * each new value is looked up from one old value. */", "#pragma once", "#include <stdint.h>",
           f"#define MG_OLD_NAME {OLD_NAME_AT}u", f"#define MG_OLD_BYTES {OLD_BYTES}u",
           f"#define MG_OLD_ENGINE {OLD.index('ENGINE')}u", f"#define MG_OLD_X1 {OLD.index('X1')}u",
           f"#define MG_OLD_FX {OLD.index('CHO_RATE')}u            /* the old layout's eleven effect values, in 0.8's order */",
           f"#define MG_OLD_DRIVE {OLD.index('DRIVE')}u", f"#define MG_DRUMS_PUSH {drums_push}u               /* the kits' DRIVE had its own law: this table for SP_PUSH */",
           "#define MG_ENGINE 255u                          /* how: the engine's own (MG_ENG), a fixed value (in `from`) */",
           "#define MG_FIXED 254u",
           "typedef struct { uint8_t from, how; } mg_row_t;   /* how: a table of MG_AT, or one of the two above */",
           f"static const mg_row_t MG_ROW[{len(rows)}] = {{"]
    for i in range(0, len(rows), 6):
        out.append("    " + " ".join("{%d, %d}," % (a, b) for a, b, _ in rows[i:i + 6]) + "   /* " + " ".join(n for _, _, n in rows[i:i + 6]) + " */")
    out += ["};", "static const uint8_t MG_ENG[4][3] = {" + ", ".join("{%d, %d, %d}" % tuple(r) for r in eng_rows) + "};",
            f"static const struct {{ uint16_t at; uint8_t n; }} MG_AT[{len(at)}] = {{"]
    for i in range(0, len(at), 8):
        out.append("    " + " ".join("{%d, %d}," % a for a in at[i:i + 8]))
    out += ["};", f"static const uint8_t MG_TAB[{len(flat)}] = {{"]
    for i in range(0, len(flat), 24):
        out.append("    " + ", ".join(str(v) for v in flat[i:i + 24]) + ",")
    out += ["};"]
    Path(path).write_text("\n".join(out) + "\n")
    print("migration tables:", path, "-", len(blobs), "tables,", len(flat), "bytes")


if __name__ == "__main__":
    main(sys.argv[1] if len(sys.argv) > 1 else "firmware/gen/rw_migrate.h")
