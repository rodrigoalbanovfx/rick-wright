/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Rodrigo Albano
 * Rick Wright - the LEAD engine: a mono lead in the manner of the Minimoog (Model D), written from scratch on
 * OberVave's DSP blocks (obv_dsp.h, Copyright (C) 2026 zvenson).
 *
 *   three oscillators   OSC 1 and OSC 2 as the patch sets them (wave, pulse width, level, SEMI, FINE); OSC 3 takes
 *                       OSC 1's wave an octave below, with its own level (X1) and detune (X2: 0 .. +25 cents)
 *   mixer               the three and the noise; FEEDBK (X3) returns the output into the mixer, as a cable from
 *                       the original's output to its external input: thicker, then overdriven. AC coupled here
 *   filter              always the 24 dB ladder (obv_dsp.h), with less bass make-up than the poly voice's, so the
 *                       low end thins as the resonance rises, as a transistor ladder does
 *   voice               one voice, last-note priority, legato (a held key: no retrigger), GLIDE: the engine
 *                       forces MONO (obv_engine.h part_mode)
 *
 * No sync and no cross-mod here (the original has neither). Everything else (envelopes, LFO, key tracking, velocity,
 * bend, vintage) is the shared per-voice control code in obv_engine.h. Fixed point, integers only. */

/* per control block, after voice_block set OSC 1 / 2 and the ladder: p1 = OSC 1's pitch, Q8 semitones */
static void lead_block(voice_t *v, const part_t *g, int32_t p1)
{
    v->inc3 = pitch_inc(p1 - 12 * 256 + g->det3_8);
    v->lc.gin = 4096 + (v->lc.k >> 1);          /* 1 + k/8 instead of 1 + k/2 */
}

/* the samples of the lead voice: three oscillators -> mixer (+ feedback) -> input stage -> ladder -> amp -> pan */
static void lead_render(voice_t *v, int32_t *out)
{
    uint32_t i, inc1 = v->inc1, inc2 = v->inc2, inc3 = v->inc3, pw1 = v->pw1, pw2 = v->pw2;
    uint32_t d1 = inc1 >> 15, d2 = inc2 >> 15, d3 = inc3 >> 15;
    int32_t amp0 = v->amp0, da = v->amp1 - v->amp0, gl = v->gl, gr = v->gr;
    const part_t *g = &pt[v->part];
    int32_t l1 = g->lvl1, l2 = g->lvl2, l3 = g->lvl3, ln = g->lvln, drv = g->drive_q12, fb = g->fb_q;
    int32_t fbz = v->fbz, fbdc = v->fbdc;
    uint32_t ww1 = g->w1, ww2 = g->w2, ww3 = g->w1 ? g->w1 : OSC_SAW;
    int32_t hw1 = (ww1 & OSC_SAW ? -65536 : 0) + (ww1 & OSC_PLS ? -65536 : 0);
    int32_t hw2 = (ww2 & OSC_SAW ? -65536 : 0) + (ww2 & OSC_PLS ? -65536 : 0);
    int32_t hw3 = (ww3 & OSC_SAW ? -65536 : 0) + (ww3 & OSC_PLS ? -65536 : 0);
    for (i = 0; i < CTL; i++) {
        int32_t s1, s2, s3, mix, y, amp;
        s1 = osc_step(&v->o1, inc1, d1, pw1, ww1, hw1, -1);
        s2 = osc_step(&v->o2, inc2, d2, pw2, ww2, hw2, -1);
        s3 = osc_step(&v->o3, inc3, d3, pw1, ww3, hw3, -1);
        mix = s1 * l1 + s2 * l2 + s3 * l3;      /* (+-98304 * 126 * 3: inside 32 bits) */
        if (ln) mix += ((int32_t)(xorshift(&v->noise) >> 16) - 32768) * ln;
        mix >>= 7;
        mix += (fbz * fb * 3) >> 9;             /* up to 0.75 of the output back in */
        mix = clampi(mix, -200000, 200000);     /* (the product below stays in 32 bits at full DRIVE) */
        mix = sat_in(((mix >> 3) * drv) >> 9);
        y = sat_knee(lad_step(&v->lc, &v->lad, mix));
        fbdc += (y - fbdc) >> 8;                /* the feedback path's coupling capacitor: ~27 Hz */
        fbz = y - fbdc;
        amp = amp0 + ((da * (int32_t)i) >> 4);
        y = (y * amp) >> 15;                    /* (one voice for the whole track: 6 dB above a poly voice) */
        out[2u * i] += (y * gl) >> 12;
        out[2u * i + 1u] += (y * gr) >> 12;
    }
    v->fbz = fbz;
    v->fbdc = fbdc;
}
