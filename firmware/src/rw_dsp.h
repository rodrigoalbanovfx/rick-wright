/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Rodrigo Albano
 * Rick Wright - the signal blocks of its own voices (0.6), written from the textbook models. Fixed point, integers
 * only: the chip has no FPU and no 64-bit division.
 *
 *   shapers      tanh from a table; the three places it stands in a voice (the mixer's output into the filter, the
 *                ladder's loop, the knee after the filter)
 *   pitch        Q8 semitones to a phase step: one octave in 1/32 semitones, the lower octaves by a shift
 *   oscillator   a phase counter read as a sawtooth and / or a pulse, each edge rounded with the two-sample
 *                polynomial band-limited step (polyBLEP; Valimaki and Huovilainen, "Antialiasing oscillators in
 *                subtractive synthesis", 2007). The output runs one frame late, so the sample before an edge is still
 *                open when the edge is found: the same code then serves a wrap, a pulse edge and a hard-sync reset
 *   12 dB filter the state-variable filter integrated with the trapezoidal rule, solved without a delay in the loop
 *                (Zavalishin, "The art of VA filter design"; the reduced form with three products per output is
 *                Simper's, "Linear trapezoidal integrated SVF", 2013)
 *   24 dB filter four trapezoidal one-pole stages with the resonance around all four, the loop solved for the linear
 *                case and a tanh at its input (Zavalishin's ladder, chapter 5)
 *   noise        a linear congruential generator, its high bits */
#include "rw_tables.h"

static inline int32_t rw_lim(int32_t v, int32_t lo, int32_t hi) { return v < lo ? lo : v > hi ? hi : v; }
#define clampi rw_lim                           /* (the instrument's shell still writes it so, until 0.8) */

/* 32767 tanh(x / 32768) */
static inline __attribute__((always_inline)) int32_t rw_tanh(int32_t x)
{
    uint32_t a = (uint32_t)(x < 0 ? -x : x), i = a >> 8;
    int32_t y = i >= 384u ? RW_TANH[384] : RW_TANH[i] + (((RW_TANH[i + 1u] - RW_TANH[i]) * (int32_t)(a & 255u)) >> 8);
    return x < 0 ? -y : y;
}
/* the mixer into the filter: 3 tanh(x / 3) on the scale 32768 = 1 (a chord of two sawtooths passes almost straight) */
static inline __attribute__((always_inline)) int32_t rw_into_filter(int32_t x)
{
    return 3 * rw_tanh((x >> 2) + (x >> 4) + (x >> 6) + (x >> 8));
}
/* the ladder's loop: 2 tanh(x / 2) */
static inline __attribute__((always_inline)) int32_t rw_loop(int32_t x) { return rw_tanh(x >> 1) << 1; }
/* after the filter: straight to +-1, a tanh above, never beyond +-2 */
static inline __attribute__((always_inline)) int32_t rw_knee(int32_t x)
{
    if ((uint32_t)(x + 32768) <= 65536u) return x;
    return x < 0 ? -32768 - rw_tanh(-x - 32768) : 32768 + rw_tanh(x - 32768);
}

static inline uint32_t rw_noise(uint32_t *s) { *s = *s * 1664525u + 1013904223u; return *s >> 16; }   /* 0 .. 65535 */
static inline uint32_t rw_rand(uint32_t *s) { *s = *s * 1664525u + 1013904223u; return *s >> 8; }     /* 24 bits, for a choice (x % n) */

/* Q8 semitones (0 = MIDI note 0) -> the phase step per frame */
static inline uint32_t rw_pitch(int32_t p8)
{
    uint32_t p = (uint32_t)rw_lim(p8, 0, 132 * 256 - 1), oct = p / 3072u, r = p - oct * 3072u, i = r >> 3;
    uint32_t a = RW_PITCH[i];
    return (a + (((RW_PITCH[i + 1u] - a) >> 3) * (r & 7u))) >> (10u - oct);
}

/* ---- the oscillator */
#define RW_SAW 1u
#define RW_PLS 2u
typedef struct {
    uint32_t ph;                                /* the phase: 2^32 is one cycle */
    int32_t late;                               /* the last frame's value, held back one frame */
} rw_osc_t;

/* the wave as drawn, edges sharp: the sawtooth -32768 .. 32767; the pulse high for the last pw of the cycle, around
 * its own mean (low -w, high 65536 - w with w = pw / 65536); both: their sum */
static inline __attribute__((always_inline)) int32_t rw_wave(uint32_t ph, uint32_t pw, uint32_t shape)
{
    int32_t y = 0;
    if (shape & RW_SAW) y = (int32_t)(ph >> 16) - 32768;
    if (shape & RW_PLS) y += (ph + pw < pw ? 65536 : 0) - (int32_t)(pw >> 16);
    return y;
}
/* what a wrap of the phase does to the wave: every part of it falls by a full swing */
static inline int32_t rw_wrap_fall(uint32_t shape) { return (shape & RW_SAW ? -65536 : 0) + (shape & RW_PLS ? -65536 : 0); }

/* an edge of height h that happened `since` of a frame ago (Q15) lies between the frame held back and this one:
 * the polynomial step rounds both */
static inline __attribute__((always_inline)) void rw_edge(int32_t *before, int32_t *after, int32_t h, uint32_t since)
{
    int32_t f = since > 32767u ? 32767 : (int32_t)since, r = 32767 - f, e = h >> 4;
    *before += (e * ((f * f) >> 15)) >> 12;    /* + h/2 f^2 */
    *after -= (e * ((r * r) >> 15)) >> 12;     /* - h/2 (1 - f)^2 */
}

/* one frame, the phase running freely */
static inline __attribute__((always_inline)) int32_t rw_osc_run(rw_osc_t *o, uint32_t step, uint32_t pw, uint32_t shape)
{
    uint32_t was = o->ph, ph = was + step, unit = step >> 15;   /* unit: the phase covered in 1/32768 of a frame */
    int32_t now = rw_wave(ph, pw, shape), out = o->late;
    if (unit) {
        if (ph < was) rw_edge(&out, &now, rw_wrap_fall(shape), ph / unit);
        if ((shape & RW_PLS) && ph + pw < was + pw) rw_edge(&out, &now, 65536, (ph + pw) / unit);
    }
    o->ph = ph;
    o->late = now;
    return out;
}
/* one frame in which the master wrapped `since` of a frame ago (Q15): the phase runs to that instant, starts again at
 * zero and runs the rest. Edges: its own on the way there, then the drop from where it was to the start of the wave */
static inline __attribute__((always_inline)) int32_t rw_osc_reset(rw_osc_t *o, uint32_t step, uint32_t pw, uint32_t shape, uint32_t since)
{
    uint32_t was = o->ph, unit = step >> 15, there = was + step - unit * since;   /* the phase at the reset */
    uint32_t ph = unit * since;
    int32_t now = rw_wave(ph, pw, shape), out = o->late;
    if (unit) {
        if (there < was) rw_edge(&out, &now, rw_wrap_fall(shape), there / unit + since);
        if ((shape & RW_PLS) && there + pw < was + pw) rw_edge(&out, &now, 65536, (there + pw) / unit + since);
    }
    rw_edge(&out, &now, rw_wave(0, pw, shape) - rw_wave(there, pw, shape), since);
    o->ph = ph;
    o->late = now;
    return out;
}

/* ---- the 12 dB state-variable filter */
typedef struct { int32_t a, b, c, damp; } rw_sv_k;   /* per block: Q13 products, the damping 2R in Q12 */
typedef struct { int32_t s1, s2; } rw_sv_s;          /* the two integrators */

static inline int32_t rw_tang(int32_t cut8)     /* Q8 semitones -> tan(pi f / fs), Q12 */
{
    int32_t i, g;
    cut8 = rw_lim(cut8, 0, 136 << 8);
    i = cut8 >> 8;
    g = RW_TANG[i];
    return g + (((RW_TANG[i + 1] - g) * (cut8 & 255)) >> 8);
}
/* damp: 2R in Q12 (8192: no resonance; 0 and below: it sings by itself) */
static inline void rw_sv_set(rw_sv_k *k, int32_t cut8, int32_t damp)
{
    int32_t g = rw_tang(cut8), den = 4096 + ((g * (g + damp)) >> 12);
    if (den < 64) den = 64;
    k->a = (int32_t)((4096u << 13) / (uint32_t)den);   /* 1 / (1 + g (g + 2R)) */
    k->b = (k->a * g) >> 12;
    k->c = (k->b * g) >> 12;
    k->damp = damp;
}
/* one frame: low, band and high out. The band integrator is rounded off above 3/4 of full scale, so a resonance
 * that sings settles at a level instead of growing. Inputs within +-150000 */
static inline __attribute__((always_inline)) void rw_sv_run(const rw_sv_k *k, rw_sv_s *s, int32_t x, int32_t *lo, int32_t *band, int32_t *hi)
{
    int32_t e = x - s->s2;
    int32_t bp = (k->a * s->s1 + k->b * e) >> 13;
    int32_t lp = s->s2 + ((k->b * s->s1 + k->c * e) >> 13);
    int32_t n = 2 * bp - s->s1;
    if ((uint32_t)(n + 24576) >= 49152u) n = rw_loop(n);   /* beyond +-0.75: 2 tanh(n / 2), never beyond +-2 */
    s->s1 = n;
    s->s2 = 2 * lp - s->s2;
    *lo = lp;
    *band = bp;
    *hi = x - ((k->damp * bp) >> 12) - lp;
}

/* ---- the 24 dB ladder */
typedef struct { int32_t g1, g2, g3, g4, fb, solve, lift; } rw_lad_k;   /* G and its powers Q12; fb Q10 (4.0 sings) */
typedef struct { int32_t z[4]; } rw_lad_s;

/* fb: the resonance, Q10. lift_shift: the input is raised by 1 + fb * 2^(lift_shift) / 4096 as the resonance rises,
 * which keeps the bass (1: k/2, a polysynth's chip; -1: k/8, a transistor ladder that thins) */
static inline void rw_lad_set(rw_lad_k *k, int32_t cut8, int32_t fb, int32_t lift_shift)
{
    int32_t g = rw_tang(cut8), G = (int32_t)(((uint32_t)g << 12) / (uint32_t)(4096 + g));
    k->g1 = G;
    k->g2 = (G * G) >> 12;
    k->g3 = (k->g2 * G) >> 12;
    k->g4 = (k->g3 * G) >> 12;
    k->fb = fb;
    k->solve = (int32_t)((4096u << 12) / (uint32_t)(4096 + ((fb * k->g4) >> 10)));   /* 1 / (1 + k G^4) */
    k->lift = 4096 + (lift_shift >= 0 ? fb << lift_shift : fb >> -lift_shift);
}
static inline __attribute__((always_inline)) int32_t rw_lad_run(const rw_lad_k *k, rw_lad_s *s, int32_t in)
{
    int32_t G = k->g1, *z = s->z, x = (in * k->lift) >> 12, v, y, est;
    /* what the four stages would give with no new input (each state through the stages after it) */
    int32_t r1 = z[0] - ((G * z[0]) >> 12), r2 = z[1] - ((G * z[1]) >> 12), r3 = z[2] - ((G * z[2]) >> 12), r4 = z[3] - ((G * z[3]) >> 12);
    int32_t rest = ((k->g3 * r1 + k->g2 * r2 + G * r3) >> 12) + r4;
    est = (int32_t)(((int64_t)(((k->g4 * x) >> 12) + rest) * k->solve) >> 12);   /* the output, were the loop linear */
    y = rw_loop(x - ((k->fb * rw_lim(est, -131072, 131071)) >> 10));
    v = ((y - z[0]) * G) >> 12; y = v + z[0]; z[0] = y + v;
    v = ((y - z[1]) * G) >> 12; y = v + z[1]; z[1] = y + v;
    v = ((y - z[2]) * G) >> 12; y = v + z[2]; z[2] = y + v;
    v = ((y - z[3]) * G) >> 12; y = v + z[3]; z[3] = y + v;
    return y;
}

/* ---- log2 and 2^x, for the compressor and the graphs (rw_curves.h) */
static int32_t rw_log2(uint32_t x)              /* x > 0 -> log2(x), Q16 */
{
    int32_t e = 31;
    uint32_t m, i;
    if (!x) return -(32 << 16);
    while (!(x >> e)) e--;
    m = e >= 16 ? x >> (e - 16) : x << (16 - e);   /* 1 .. 2 in Q16 */
    m -= 65536u; i = m >> 11;
    return (e << 16) + (int32_t)RW_LOG2[i] + (int32_t)((((uint32_t)RW_LOG2[i + 1u] - RW_LOG2[i]) * (m & 2047u)) >> 11);
}
static int32_t rw_exp2(int32_t l)               /* 2^(l / 65536) in Q14, l within +-14 */
{
    int32_t e = l >> 16;
    uint32_t f = (uint32_t)l & 0xFFFFu, i = f >> 11;
    int32_t m = (int32_t)RW_EXP2[i] + (int32_t)((((uint32_t)RW_EXP2[i + 1u] - RW_EXP2[i]) * (f & 2047u)) >> 11);
    return e >= 0 ? (e > 14 ? 0x7FFFFFFF : m << e) : (e < -14 ? 0 : m >> -e);
}
