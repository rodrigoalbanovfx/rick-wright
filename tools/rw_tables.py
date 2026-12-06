#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Rodrigo Albano
"""Rick Wright - the numbers the POLY engine reads instead of computing (the chip has no FPU):
tools/rw_tables.py -> firmware/gen/rw_tables.h (committed; a build does not need to run this).
44.1 kHz; the control rate is one block of RW_BLK = 16 frames."""
import math
import sys
from pathlib import Path

FS, BLK = 44100.0, 16


def table(name, ctype, vals, per=8):
    rows = [f"static const {ctype} {name}[{len(vals)}] = {{"]
    for i in range(0, len(vals), per):
        rows.append("    " + ", ".join(str(int(v)) for v in vals[i:i + per]) + ",")
    return rows + ["};"]


def hz(note):
    return 440.0 * 2.0 ** ((note - 69.0) / 12.0)


def rc(seconds_tau, one):
    """the share of the remaining way an RC stage covers in one block"""
    return max(1, min(one - 1, round(one * (1.0 - math.exp(-BLK / (seconds_tau * FS))))))


def knob_time_ms(v):        # the envelope knobs: 0.5 ms .. 10 s, exponential
    return 0.5 * 20000.0 ** (v / 127.0)


def knob_glide_ms(v):       # GLIDE: 5 ms .. 5 s
    return 5.0 * 1000.0 ** (v / 127.0)


def knob_lfo_hz(v):         # LFO RATE: 0.05 .. 30 Hz
    return 0.05 * 600.0 ** (v / 127.0)


def main(path):
    out = ["/* SPDX-License-Identifier: GPL-3.0-only */", "/* Copyright (C) 2026 Rodrigo Albano */",
           "/* Rick Wright: written by tools/rw_tables.py - change that, not this */", "#pragma once", "#include <stdint.h>",
           f"#define RW_BLK {BLK}u", ""]
    # one octave of phase steps, MIDI 120 .. 132 in 32 steps a semitone (the lower octaves: shifted right)
    out += ["/* phase step per frame for MIDI 120 + i / 32 (2^32 = one cycle) */"]
    out += table("RW_PITCH", "uint32_t", [hz(120 + i / 32.0) / FS * 2.0 ** 32 for i in range(385)], 6)
    # the filters' g = tan(pi f / fs) per semitone 0 .. 136, the frequency held under 0.45 fs; Q12
    out += ["/* tan(pi f / fs), Q12, f = MIDI note i (never over 0.45 fs) */"]
    out += table("RW_TANG", "uint16_t", [round(4096 * math.tan(math.pi * min(hz(n), 0.45 * FS) / FS)) for n in range(138)], 10)
    # tanh over 0 .. 3 in steps of 1/128
    out += ["/* 32767 tanh(i / 128) */"]
    out += table("RW_TANH", "int16_t", [math.floor(32767 * math.tanh(i / 128.0)) for i in range(386)], 10)
    # envelopes: a rise aims at 1.3 and is cut at 1 (that takes 1.466 tau); a fall is called done at 5 % (3 tau). Q24
    out += ["/* the envelope stages' share per block, Q24: the rise (to 1.3, cut at 1), the fall (5 % left at the knob's time) */"]
    out += table("RW_RISE", "uint32_t", [rc(knob_time_ms(v) / 1000 / math.log(1.3 / 0.3), 1 << 24) for v in range(128)])
    out += table("RW_FALL", "uint32_t", [rc(knob_time_ms(v) / 1000 / math.log(20.0), 1 << 24) for v in range(128)])
    out += ["/* GLIDE's share per block, Q16 (95 % of the way in the knob's time) */"]
    out += table("RW_GLIDE", "uint16_t", [rc(knob_glide_ms(v) / 1000 / math.log(20.0), 1 << 16) for v in range(128)], 10)
    out += ["/* the LFO's phase step per block, and DELAY in blocks (0 .. 5 s, square law) */"]
    out += table("RW_LFO_STEP", "uint32_t", [knob_lfo_hz(v) * BLK / FS * 2.0 ** 32 for v in range(128)])
    out += table("RW_LFO_WAIT", "uint16_t", [round(5.0 * (v / 127.0) ** 2 * FS / BLK) for v in range(128)], 10)
    out += ["/* equal-power pan: the right side's gain at position i of 128, Q12 (the left reads 128 - i) */"]
    out += table("RW_PAN", "uint16_t", [round(4096 * math.sin(math.pi / 2 * i / 128.0)) for i in range(129)], 10)
    # the compressor's and the graphs' logarithm: log2(1 + i / 32) and 2^(i / 32)
    out += ["/* 65536 log2(1 + i / 32); 16384 2^(i / 32) */"]
    out += table("RW_LOG2", "uint16_t", [min(65535, round(65536 * math.log2(1 + i / 32.0))) for i in range(33)], 11)
    out += table("RW_EXP2", "uint16_t", [round(16384 * 2.0 ** (i / 32.0)) for i in range(33)], 11)
    # (0.7) the room's DAMPING: every line of the network has a one-pole low-pass in its loop. What the knob takes off
    # the treble per SECOND is the calibration the programs were made with (a low-pass of share 1 - v / 128 once per
    # 0.363 s of travel); a line here comes round every 69 ms on average, so its low-pass is the one whose loss between
    # 0.4 and 3 times that one's corner is nearest to 0.191 of that one's (least squares in dB)
    out += ["/* the room's low-pass share per frame for DAMPING 0 .. 127, Q15 */"]
    out += table("RW_ROOM_DAMP", "uint16_t", [room_damp(v) for v in range(128)], 10)
    Path(path).write_text("\n".join(out) + "\n")
    print("tables:", path)


def lp_db(c, f):
    w = 2 * math.pi * f / FS
    return 10 * math.log10(c * c / (1 - 2 * (1 - c) * math.cos(w) + (1 - c) ** 2))


def room_damp(v, share=3058.5 / 15995.0):
    if v == 0: return 32768 - 1
    fc = -math.log(v / 128.0) * FS / (2 * math.pi)     # that low-pass's corner; the fit is around it, 0.4 .. 3 x
    fs = [min(10000.0, max(400.0, fc * 0.4 * 7.5 ** (i / 7.0))) for i in range(8)]
    want = [share * lp_db(1 - v / 128.0, f) for f in fs]
    best = min(range(200, 32768, 8), key=lambda q: sum((lp_db(q / 32768.0, f) - t) ** 2 for f, t in zip(fs, want)))
    return best


if __name__ == "__main__":
    main(sys.argv[1] if len(sys.argv) > 1 else "firmware/gen/rw_tables.h")
