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
    Path(path).write_text("\n".join(out) + "\n")
    print("tables:", path)


if __name__ == "__main__":
    main(sys.argv[1] if len(sys.argv) > 1 else "firmware/gen/rw_tables.h")
