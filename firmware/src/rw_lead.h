/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Rodrigo Albano
 * Rick Wright - the LEAD engine: a mono lead in the manner of the Minimoog (Model D), written from scratch. Since
 * 0.6 it stands on Rick Wright's own blocks (rw_dsp.h) and is a voice of rw_poly.h with two things added.
 *
 *   three oscillators   OSC 1 and OSC 2 as the patch sets them (wave, pulse width, level, SEMI, FINE); OSC 3 takes
 *                       OSC 1's wave an octave below, with its own level (X1) and detune (X2: 0 .. +25 cents)
 *   mixer               the three and the noise; FEEDBK (X3) returns the output into the mixer, as a cable from
 *                       the original's output to its external input: thicker, then overdriven. AC coupled here
 *   filter              always the 24 dB ladder, with less bass make-up than the poly voice's (1 + k/8 instead of
 *                       1 + k/2), so the low end thins as the resonance rises, as a transistor ladder does
 *   voice               one voice, last-note priority, legato (a held key: no retrigger), GLIDE: the engine
 *                       forces MONO (rw_poly.h part_mode)
 *
 * No sync and no cross-mod here (the original has neither). Everything else (envelopes, LFO, key tracking, velocity,
 * bend, vintage) is the voice's control code in rw_poly.h. Fixed point, integers only. */

/* per control block, after pv_control set OSC 1 / 2 and the ladder: p1 = OSC 1's pitch, Q8 semitones */
static void lead_control(pvoice_t *v, const part_t *g, int32_t p1)
{
    v->step[2] = rw_pitch(p1 - 12 * 256 + g->o3_off8);
    v->ladk.lift = 4096 + (v->ladk.fb >> 1);    /* 1 + k/8 */
}

/* the frames of the lead voice: three oscillators -> mixer (+ feedback) -> input stage -> ladder -> amp -> pan */
static void lead_render(pvoice_t *v, int32_t *out)
{
    const part_t *g = &pt[v->track];
    uint32_t i, s1 = v->step[0], s2 = v->step[1], s3 = v->step[2], pw1 = v->pw[0], pw2 = v->pw[1];
    uint32_t sh1 = g->shape[0], sh2 = g->shape[1], sh3 = g->shape[0] ? g->shape[0] : RW_SAW;
    int32_t m1 = g->mix[0], m2 = g->mix[1], m3 = g->mix[2], mn = g->mix_noise, push = g->push, back = g->loop_q;
    int32_t gain = v->gain_from, slope = v->gain_to - v->gain_from, left = v->left, right = v->right;
    int32_t loop = v->loop, dc = v->loop_dc;
    for (i = 0; i < RW_BLK; i++) {
        int32_t x, y;
        x = rw_osc_run(&v->osc[0], s1, pw1, sh1) * m1 + rw_osc_run(&v->osc[1], s2, pw2, sh2) * m2
          + rw_osc_run(&v->osc[2], s3, pw1, sh3) * m3;   /* (+-98304 * 1008 * 3: inside 32 bits) */
        if (mn) x += ((int32_t)rw_noise(&v->seed) - 32768) * mn;
        x >>= 10;
        x += (loop * back * 3) >> 9;            /* up to 0.75 of the output back in */
        x = rw_lim(x, -200000, 200000);         /* (the product below stays in 32 bits at full DRIVE) */
        y = rw_knee(rw_lad_run(&v->ladk, &v->lad, rw_into_filter(((x >> 3) * push) >> 9)));
        dc += (y - dc) >> 8;                    /* the feedback path's coupling capacitor: ~27 Hz */
        loop = y - dc;
        y = (y * (gain + ((slope * (int32_t)i) >> 4))) >> 15;   /* (one voice for the whole track: 6 dB above a poly voice) */
        out[2u * i] += (y * left) >> 12;
        out[2u * i + 1u] += (y * right) >> 12;
    }
    v->loop = loop;
    v->loop_dc = dc;
}
