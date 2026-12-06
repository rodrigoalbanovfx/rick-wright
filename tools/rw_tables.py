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


# ---- the knob laws (0.8): what a stored value means, in the unit the panel shows. tools/rw_migrate.py reads them too
def level_gain(v):          # the mixers' levels, 0 .. 100: off, then half a decibel a step up to 0 dB
    return 0.0 if v <= 0 else 10.0 ** (-(100 - v) * 0.5 / 20.0)


def time_ms(v):             # the envelopes' times, 0 .. 200: 0.4 ms .. 16 s
    return 0.4 * 40000.0 ** (v / 200.0)


def glide_ms(v):            # GLIDE, 1 .. 100: 3 ms .. 6 s (0: off)
    return 3.0 * 2000.0 ** ((v - 1) / 99.0)


def lfo_hz(v):              # the LFO's rate, 0 .. 200: 0.02 .. 50 Hz
    return 0.02 * 2500.0 ** (v / 200.0)


def lfo_wait_ms(v):         # the LFO's fade-in delay, 1 .. 100: 30 ms .. 6 s (0: none)
    return 0.0 if v <= 0 else 30.0 * 200.0 ** ((v - 1) / 99.0)


def depth_q8(v):            # the LFO's depth on a pitch, 1 .. 127: 3 cents .. an octave, in 1/256 semitone (0: none)
    return 0.0 if v <= 0 else 2.56 * 3.0 * 400.0 ** ((v - 1) / 126.0)


def chorus_hz(v):           # the chorus's rate, 0 .. 100: 0.05 .. 8 Hz
    return 0.05 * 160.0 ** (v / 100.0)


def echo_tone_hz(v):        # the echo's low-pass, 0 .. 99: 150 Hz .. 18 kHz (100: open)
    return 150.0 * 120.0 ** (v / 100.0)


def room_seconds(v):        # the room's decay to -60 dB, 0 .. 127: 0.5 .. 16 s. The scale is placed so that step 50
    return 1.9396 * 32.0 ** ((v - 50) / 127.0)   # is the room the factory bank was made in (1.94 s)


ROOM_REF = 4400.0           # frames of travel the room's decay figure is counted over (rw_fx.h takes it per line)


def room_figure(seconds):   # what is left after ROOM_REF frames of a ring that takes `seconds` to fall 60 dB
    return 10.0 ** (-3.0 * ROOM_REF / FS / seconds)


def room_level(seconds):    # the room's level against its decay: a long ring stands higher, so it is taken back.
    # The curve is 0.7's, where it was written against that version's SIZE knob (0.89 up to the knob's 40, down to
    # 0.63 at 100 and above); here over the decay those settings gave, so a migrated program keeps its room's level
    d = room_figure(seconds)
    q = max(0.0, (d * 32768.0 - 12000.0) * 16384.0 / 19500.0) ** 0.5
    return 7300 - max(0.0, min(60.0, q - 40.0)) * 35.0


def cut_hz(v):              # CUTOFF, 0 .. 254: half a semitone a step from MIDI note 8 (13 Hz)
    return min(hz(8 + v / 2.0), 0.45 * FS)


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
    out += table("RW_RISE", "uint32_t", [rc(time_ms(v) / 1000 / math.log(1.3 / 0.3), 1 << 24) for v in range(201)])
    out += table("RW_FALL", "uint32_t", [rc(time_ms(v) / 1000 / math.log(20.0), 1 << 24) for v in range(201)])
    out += ["/* the same times as the panel shows them, in 1/10 ms */"]
    out += table("RW_TIME_MS10", "uint32_t", [round(time_ms(v) * 10) for v in range(201)])
    out += ["/* GLIDE's share per block, Q16 (95 % of the way in the knob's time), and that time in ms */"]
    out += table("RW_GLIDE", "uint16_t", [0] + [rc(glide_ms(v) / 1000 / math.log(20.0), 1 << 16) for v in range(1, 101)], 10)
    out += table("RW_GLIDE_MS", "uint16_t", [0] + [round(glide_ms(v)) for v in range(1, 101)], 10)
    out += ["/* the LFO's phase step per block, its rate in 1/100 Hz, its fade-in delay in blocks */"]
    out += table("RW_LFO_STEP", "uint32_t", [lfo_hz(v) * BLK / FS * 2.0 ** 32 for v in range(201)])
    out += table("RW_LFO_CHZ", "uint16_t", [round(lfo_hz(v) * 100) for v in range(201)], 10)
    out += table("RW_LFO_WAIT", "uint16_t", [round(lfo_wait_ms(v) / 1000 * FS / BLK) for v in range(101)], 10)
    out += ["/* a mixer level 0 .. 100 (half a decibel a step, 0 off), 1008 = 0 dB */"]
    out += table("RW_LEVEL", "uint16_t", [round(1008 * level_gain(v)) for v in range(101)], 10)
    out += ["/* the LFO's depth on a pitch for 0 .. 127, in 1/256 semitone (3 cents .. an octave) */"]
    out += table("RW_DEPTH", "uint16_t", [round(depth_q8(v)) for v in range(128)], 10)
    out += ["/* CUTOFF 0 .. 254 in Hz, for the panel */"]
    out += table("RW_CUT_HZ", "uint16_t", [round(cut_hz(v)) for v in range(255)], 10)
    out += ["/* the chorus's phase step per frame for RATE 0 .. 100 */"]
    out += table("RW_CHO_STEP", "uint32_t", [chorus_hz(v) / FS * 2.0 ** 32 for v in range(101)])
    out += table("RW_CHO_CHZ", "uint16_t", [round(chorus_hz(v) * 100) for v in range(101)], 10)
    out += ["/* the echo's low-pass share per frame for TONE 0 .. 100, Q15 (100: open) */"]
    out += table("RW_ECHO_TONE", "uint16_t", [round(32768 * (1 - math.exp(-2 * math.pi * echo_tone_hz(v) / FS))) for v in range(100)] + [32768], 10)
    out += table("RW_ECHO_HZ", "uint16_t", [round(echo_tone_hz(v)) for v in range(101)], 10)
    out += ["/* the room for DECAY 0 .. 127: log2 of what is left after 4400 frames of travel (Q16, negative: stored positive),",
            " * its level (Q13), the decay in 1/10 s for the panel */"]
    out += table("RW_ROOM_LOG", "uint32_t", [round(-65536 * math.log2(room_figure(room_seconds(v)))) for v in range(128)])
    out += table("RW_ROOM_LEVEL", "uint16_t", [round(room_level(room_seconds(v))) for v in range(128)], 10)
    out += table("RW_ROOM_DS", "uint16_t", [round(room_seconds(v) * 10) for v in range(128)], 10)
    out += ["/* cos in steps of 5 degrees, Q8 (the panel's arcs) */"]
    out += table("RW_COS", "int16_t", [round(256 * math.cos(math.radians(5 * i))) for i in range(72)], 12)
    out += ["/* equal-power pan: the right side's gain at position i of 128, Q12 (the left reads 128 - i) */"]
    out += table("RW_PAN", "uint16_t", [round(4096 * math.sin(math.pi / 2 * i / 128.0)) for i in range(129)], 10)
    # the compressor's and the graphs' logarithm: log2(1 + i / 32) and 2^(i / 32)
    out += ["/* 65536 log2(1 + i / 32); 16384 2^(i / 32) */"]
    out += table("RW_LOG2", "uint16_t", [min(65535, round(65536 * math.log2(1 + i / 32.0))) for i in range(33)], 11)
    out += table("RW_EXP2", "uint16_t", [round(16384 * 2.0 ** (i / 32.0)) for i in range(33)], 11)
    # (0.7) the room's DAMPING: every line of the network has a one-pole low-pass in its loop. What the knob takes off
    # the treble per SECOND is the calibration the programs were made with (a low-pass of share 1 - v / 128 once per
    # 0.363 s of travel); a line here comes round every 69 ms on average, so its low-pass is the one whose loss between
    # 0.4 and 3 times that one's corner is nearest to 0.191 of that one's (least squares in dB).
    # (0.8) the knob is 0 .. 100 over the same span, placed so that step 49 is the bank's room
    out += ["/* the room's low-pass share per frame for DAMPING 0 .. 100, Q15 */"]
    out += table("RW_ROOM_DAMP", "uint16_t", [room_damp(v * 62 / 49.0) for v in range(101)], 10)
    Path(path).write_text("\n".join(out) + "\n")
    print("tables:", path)


def lp_db(c, f):
    w = 2 * math.pi * f / FS
    return 10 * math.log10(c * c / (1 - 2 * (1 - c) * math.cos(w) + (1 - c) ** 2))


def room_damp(v, share=3058.5 / 15995.0):
    if v <= 0: return 32768 - 1
    fc = -math.log(v / 128.0) * FS / (2 * math.pi)     # that low-pass's corner; the fit is around it, 0.4 .. 3 x
    fs = [min(10000.0, max(400.0, fc * 0.4 * 7.5 ** (i / 7.0))) for i in range(8)]
    want = [share * lp_db(1 - v / 128.0, f) for f in fs]
    best = min(range(200, 32768, 8), key=lambda q: sum((lp_db(q / 32768.0, f) - t) ** 2 for f, t in zip(fs, want)))
    return best


if __name__ == "__main__":
    main(sys.argv[1] if len(sys.argv) > 1 else "firmware/gen/rw_tables.h")
