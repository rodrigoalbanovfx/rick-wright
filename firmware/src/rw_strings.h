/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Rodrigo Albano
 * Rick Wright - the STRINGS engine: a string ensemble in the manner of the Solina / ARP String Ensemble, written
 * from scratch (it uses obv_dsp.h's pitch table and obv_engine.h's envelope, Copyright (C) 2026 zvenson).
 *
 *   divide-down      twelve master oscillators (one per pitch class) per track; every key is one of them shifted by
 *                    octaves, so all the octaves of a note are phase-locked, as on a top-octave divider board. A key
 *                    costs two sawtooths (8' and 4', levels X1 and X2), anti-aliased with a two-sample polyBLEP
 *   keying           paraphonic: each key has its own attack / release envelope (the patch's AMP ENV attack and
 *                    release), STR_KEYS keys per track at once, outside the eight shared voice cards
 *   tone             the sum through one 12 dB low-pass (CUTOFF) and a fixed 110 Hz high-pass
 *   ensemble         one delay line, three taps modulated by two three-phase LFOs (0.63 Hz and 6.1 Hz, the taps
 *                    120 degrees apart): the BBD chorus that makes the sound. X3 fades from dry to the three taps;
 *                    tap 1 left, tap 3 right, tap 2 in the middle
 *
 * The delay and LFO figures are the usual published description of that ensemble circuit (three bucket-brigade lines
 * of a few ms, a slow and a fast three-phase modulation), chosen by ear; nothing here is copied from another program.
 * Fixed point, integers only; the lines are int32 in .pool (1 KiB per track). */
#define STR_KEYS 12u
#define STR_DLEN 256u                           /* samples, a power of two: 5.8 ms */
#define STR_BASE_Q8 (176 << 8)                  /* the taps' rest delay: 4.0 ms */
#define STR_SLOW_Q8 (53 << 8)                   /* +-1.2 ms at 0.63 Hz */
#define STR_FAST_Q8 (5 << 8)                    /* +-0.11 ms at 6.1 Hz */
#define STR_SLOW_INC 981700u                    /* per control block (CTL frames): 2^32 * 0.63 * CTL / FS */
#define STR_FAST_INC 9505400u                   /* 6.1 Hz */
#define STR_TAIL 20u                            /* control blocks the line rings after the last key */

typedef struct {
    env_t e;
    int32_t amp0, amp1;                         /* Q15 at the block's start and end */
    uint32_t seq;
    uint8_t note, vel, gate, pad;
} strkey_t;
typedef struct {
    strkey_t k[STR_KEYS];
    uint32_t top[12], inc[12];                  /* the master oscillators, kept at octave 0 (MIDI 0..11) */
    uint32_t lfo_s, lfo_f, w, tail;
    int32_t d[3];                               /* the taps' delays now, Q8 samples */
    int32_t lp1, lp2, hp;
} strpart_t;
static strpart_t strp[NPART];
static int32_t str_line[NPART][STR_DLEN] __attribute__((section(".pool")));

/* a sine for the LFOs: the parabola through the same zeros and peaks, +-32768 */
static inline int32_t rw_sin(uint32_t ph)
{
    int32_t x = (int32_t)ph >> 16, a = x < 0 ? -x : x;
    return (x * (32768 - a)) >> 13;
}

static void str_note_on(uint32_t p, uint32_t note, uint32_t vel)
{
    strpart_t *s = &strp[p];
    uint32_t k, pick = 0, best = 0xFFFFFFFFu, score, bs = 0xFFFFFFFFu;
    for (k = 0; k < STR_KEYS; k++) {            /* its own slot (a key struck again), an idle one, a released one, the oldest */
        const strkey_t *q = &s->k[k];
        if (q->note == note && (q->gate || q->e.stage != E_IDLE)) score = 0;
        else if (q->e.stage == E_IDLE && !q->gate) score = 1;
        else if (!q->gate) score = 2;
        else score = 3;
        if (score < bs || (score == bs && q->seq < best)) { bs = score; best = q->seq; pick = k; }
    }
    s->k[pick].note = (uint8_t)note;
    s->k[pick].vel = (uint8_t)vel;
    s->k[pick].gate = 1;
    s->k[pick].seq = ++vseq;
    s->k[pick].e.stage = E_ATT;                 /* (from the level it has: a key struck again does not click) */
}

static void str_note_off(uint32_t p, uint32_t note)
{
    uint32_t k;
    for (k = 0; k < STR_KEYS; k++)
        if (strp[p].k[k].gate && strp[p].k[k].note == note) strp[p].k[k].gate = 0;
}

static void str_release_part(uint32_t p)
{
    uint32_t k;
    for (k = 0; k < STR_KEYS; k++) strp[p].k[k].gate = 0;
}

static int str_quiet(void)
{
    uint32_t p, k;
    for (p = 0; p < NPART; p++) {
        if (strp[p].tail) return 0;
        for (k = 0; k < STR_KEYS; k++)
            if (strp[p].k[k].gate || strp[p].k[k].e.stage != E_IDLE) return 0;
    }
    return 1;
}

/* one sawtooth sample at phase ph (already advanced by inc; d = inc >> 15), +-32768, with the polyBLEP of a wrap just
 * behind (ph < inc) or just ahead (ph + inc wraps): the same two corrections as obv_dsp.h's osc_event, without its
 * one-sample delay (nothing here resets a phase, so the next wrap is known) */
static inline __attribute__((always_inline)) int32_t str_saw(uint32_t ph, uint32_t inc, uint32_t d)
{
    int32_t v = (int32_t)(ph >> 16) - 32768, t;
    if (ph < inc) {
        t = 32767 - (int32_t)(ph / d);
        if (t < 0) t = 0;
        v += (t * t) >> 15;
    } else if ((uint32_t)(ph + inc) < inc) {
        t = (int32_t)((uint32_t)(ph + inc) / d);
        if (t > 32767) t = 32767;
        v -= (t * t) >> 15;
    }
    return v;
}

/* one control block (CTL frames) of track p's strings into its bus; 0: silent, nothing added */
static int str_render(uint32_t p, int32_t *out)
{
    strpart_t *s = &strp[p];
    const part_t *g = &pt[p];
    const uint8_t *pv = g->p->v;
    int32_t acc[CTL], l8, l4, velk = pv[P_VEL_AMP], mod, G, ens, gain, t[3], dd[3], *line = str_line[p];
    uint32_t i, k, any = 0, pcs = 0, on = g->eng == ENG_STRINGS;
    for (k = 0; k < STR_KEYS; k++)
        if (s->k[k].gate || s->k[k].e.stage != E_IDLE) { any = 1; pcs |= 1u << (s->k[k].note % 12u); }
    if (any) s->tail = STR_TAIL;
    else if (!s->tail) return 0;
    else s->tail--;
    for (i = 0; i < CTL; i++) acc[i] = 0;
    /* the master oscillators' pitch: bend, tune, the LFO's vibrato and the wheel's, all keys together */
    mod = g->bend8 + ctl_tune8 + ((g->lfo_val * g->lfo_pd * 24) >> 15) + ((g->lfo_val * g->wheel_q * 4) >> 15);
    for (k = 0; k < 12u; k++)
        if (pcs >> k & 1u) s->inc[k] = pitch_inc((int32_t)(60u + k) * 256 + (tun16[60u + k] >> 8) + mod) >> 5;
    l8 = pv[P_X1]; l8 = (l8 * l8) >> 7;
    l4 = pv[P_X2]; l4 = (l4 * l4) >> 7;
    for (k = 0; k < STR_KEYS; k++) {
        strkey_t *q = &s->k[k];
        uint32_t pc, o8, o4, inc, inc8, inc4, d8, d4, ph;
        int32_t amp0, da, velg;
        if (!q->gate && q->e.stage == E_IDLE) continue;
        if (!on) q->gate = 0;                   /* (the track's engine changed under a held key) */
        env_tick(&q->e, pv[P_AA], 0, ENV_ONE, pv[P_AR], q->gate, 0);
        velg = 32767 - ((((127 - (int32_t)q->vel) * velk) >> 7) * 258);
        q->amp0 = q->amp1;
        q->amp1 = (int32_t)(((int64_t)(q->e.level >> 9) * velg) >> 15);
        amp0 = q->amp0; da = q->amp1 - q->amp0;
        pc = q->note % 12u; o8 = q->note / 12u; o4 = o8 + 1u;
        inc = s->inc[pc]; ph = s->top[pc];
        while (o8 && (inc << o8) >= 0x60000000u) o8--;   /* above ~16 kHz: an octave down, as an organ folds back */
        while (o4 && (inc << o4) >= 0x60000000u) o4--;
        inc8 = inc << o8; inc4 = inc << o4;
        d8 = inc8 >> 15; d4 = inc4 >> 15;
        if (!d8 || !d4) continue;
        for (i = 0; i < CTL; i++) {
            int32_t m;
            ph += inc;
            m = (str_saw(ph << o8, inc8, d8) * l8 + str_saw(ph << o4, inc4, d4) * l4) >> 8;
            acc[i] += (((m * (amp0 + ((da * (int32_t)i) >> 4))) >> 15) * 3) >> 2;   /* (a key: 3/4 of a poly voice; chords are many) */
        }
    }
    for (k = 0; k < 12u; k++)
        if (pcs >> k & 1u) s->top[k] += s->inc[k] * CTL;
    /* tone: CUTOFF as the low-pass's corner (the slewed value the voices use), Q11 */
    {
        int32_t cut = clampi(g->cut_sm + 8 * 256, 0, 136 << 8), ci = cut >> 8, gg = SVF_G[ci];
        if (ci < 136) gg += ((SVF_G[ci + 1] - gg) * (cut & 255)) >> 8;
        G = (int32_t)(((uint32_t)gg << 11) / (uint32_t)(4096 + gg));
    }
    /* the ensemble's three taps: where they are at the end of this block */
    s->lfo_s += STR_SLOW_INC;
    s->lfo_f += STR_FAST_INC;
    for (k = 0; k < 3u; k++) {
        uint32_t off = k * 0x55555555u;         /* 120 degrees */
        int32_t target = STR_BASE_Q8 + ((rw_sin(s->lfo_s + off) * (STR_SLOW_Q8 >> 8)) >> 7)
                       + ((rw_sin(s->lfo_f + off) * (STR_FAST_Q8 >> 8)) >> 7);
        if (!s->d[k]) s->d[k] = target;         /* (the first block) */
        dd[k] = (target - s->d[k]) / (int32_t)CTL;
    }
    ens = pv[P_X3];
    gain = g->gain_q12;
    for (i = 0; i < CTL; i++) {
        int32_t x = clampi(acc[i], -262144, 262143), l, r;
        s->lp1 += ((x - s->lp1) * G) >> 11;
        s->lp2 += ((s->lp1 - s->lp2) * G) >> 11;
        s->hp += (s->lp2 - s->hp) >> 6;
        x = s->lp2 - s->hp;
        line[s->w & (STR_DLEN - 1u)] = x;
        for (k = 0; k < 3u; k++) {
            uint32_t pos = (s->w << 8) - (uint32_t)s->d[k], ix = (pos >> 8) & (STR_DLEN - 1u);
            int32_t a = line[ix], b = line[(ix + 1u) & (STR_DLEN - 1u)];
            t[k] = a + (((b - a) * (int32_t)(pos & 255u)) >> 8);
            s->d[k] += dd[k];
        }
        s->w++;
        l = ((t[0] + (t[1] >> 1)) * 171) >> 8;  /* (x 2/3: three taps' worth on two sides) */
        r = ((t[2] + (t[1] >> 1)) * 171) >> 8;
        l = (x * (127 - ens) + l * ens) >> 7;
        r = (x * (127 - ens) + r * ens) >> 7;
        out[2u * i] += (clampi(l, -262144, 262143) * gain) >> 12;
        out[2u * i + 1u] += (clampi(r, -262144, 262143) * gain) >> 12;
    }
    return 1;
}
