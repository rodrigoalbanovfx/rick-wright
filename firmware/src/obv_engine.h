/* SPDX-License-Identifier: GPL-3.0-only */
/* Rick Wright changes: Copyright (C) 2026 Rodrigo Albano. 2026-12-05: one engine per track (SP_ENGINE).
 * 0.6: the voices are Rick Wright's own (rw_dsp.h, rw_poly.h, rw_lead.h, rw_strings.h, rw_drums.h); the two-oscillator
 * voice this file had (its cards, envelopes, LFO, allocation) is gone. What is left here: the note events, the held
 * keys, the arpeggiator, the click, the mixer and the output. 0.7: the mixer runs each track through Rick Wright's
 * soft stage and the sum through its effects, its limiter and its master (rw_fx.h); sends that are closed are skipped. */
/* The engine: 8 voices for four sounds (one per track) in the audio ISR, as the originals' eight voice cards. The main
 * loop sends note events through a ring and writes the live patches and the controllers; the ISR owns the voices, the
 * held-note lists, the arpeggiators and the sustain. */
#ifndef RING_PUBLISH                            /* (one core: the ISR runs whole between two main-loop instructions) */
#define RING_PUBLISH() __asm__ volatile("" ::: "memory")
#endif
#ifndef RING_TAKE
#define RING_TAKE() __asm__ volatile("" ::: "memory")
#endif
#define NV 8u
#define NPART 4u                               /* the four tracks' sounds */
#define NHELD 16u
/* four sounds, one per track (A's also sets the effects). The main loop writes, the ISR reads. */
static sound_t live_p[NPART];
#define live (live_p[0])                        /* track A's sound: the effects' settings are its */
/* the mixer (main loop writes): per track a level 0..127, a pan -64..64, a send into the effects 0..127; muted: bit t */
static volatile uint8_t ctl_mix_lvl[NPART] = {100, 100, 100, 100};
static volatile uint8_t ctl_mix_cho[NPART] = {127, 127, 127, 127}, ctl_mix_dly[NPART] = {127, 127, 127, 127}, ctl_mix_rev[NPART] = {127, 127, 127, 127};   /* (VIBE) the three sends */
static volatile int8_t ctl_mix_pan[NPART];
static volatile uint8_t ctl_mix_drv[NPART];   /* (VIBE) the 4th send: DRIVE */
static volatile uint32_t ctl_mix_off;           /* bit t: track t silent (muted, or another one soloed) */
/* the next pattern's mixer, drive and master, prepared by the main loop with the pattern (pat_q), taken by the ISR on
 * the downbeat it swaps the pattern in: the mix changes with the first note, not a frame later */
typedef struct { uint8_t lvl[NPART], cho[NPART], dly[NPART], rev[NPART], drv[NPART]; int8_t pan[NPART]; uint32_t off;
                 uint8_t dv_type, dv_amt, dv_tone, dv_mix, m_vol, m_dj, m_drive, m_comp; } mxq_t;
static mxq_t mx_q;
static volatile uint32_t ctl_mx_swap;

/* main loop -> ISR: note events */
typedef struct { uint8_t type, note, vel, part; } nev_t;   /* type 1 on, 0 off; part: the track's sound */
#define NQ 64u
static nev_t nq[NQ];
static volatile uint32_t nq_w, nq_r;
static void note_event_p(uint32_t part, uint32_t on, uint32_t note, uint32_t vel)
{
    if (nq_w - nq_r >= NQ) return;              /* a flood: drop (the ISR drains 64 per block) */
    nq[nq_w % NQ].part = (uint8_t)part;
    nq[nq_w % NQ].type = (uint8_t)on;
    nq[nq_w % NQ].note = (uint8_t)note;
    nq[nq_w % NQ].vel = (uint8_t)vel;
    RING_PUBLISH();
    nq_w++;
}
static void note_event(uint32_t on, uint32_t note, uint32_t vel) { note_event_p(0, on, note, vel); }

/* the controllers (main loop writes) */
static volatile int32_t ctl_bend;               /* -8192..8191 */
static volatile uint32_t ctl_sustain, ctl_hold, ctl_cc7 = 127;   /* ctl_hold: bit p = sound p's HOLD */
#if BOARD_SMK37
static volatile int32_t ctl_vib;                /* the SMK-37's mod wheel 0..127: a vibrato from the LFO, up to +-1/2 semitone */
#endif
static volatile int32_t ctl_tune8;              /* global tune, Q8 semitones */
static int32_t tun16[128];                      /* (3.6) TUNING: each key's offset from 12-TET, Q16 semitones (obv_scale.h fills it) */
#define NOTE16(n) (((int32_t)(n) << 16) + tun16[(n) & 127u])
static volatile uint32_t ctl_tempo = 120, ctl_ext_quarter;   /* MIDI clock: frames per quarter, 0 = none */
static volatile uint32_t ctl_ext_lock, ctl_ext_beats;   /* the transport came from the clock's START (its phase is locked
                                                 * on), and the master's quarters counted since (24 clocks each) */
static volatile uint32_t ctl_arp_restart, ctl_panic;

/* ISR -> main loop */
static volatile int32_t ui_vlevel[NV];          /* each voice's amp envelope, Q15 */
static volatile uint8_t ui_vnote[NV];
static volatile uint32_t ui_render_us, ui_arp_step;

/* ---- the held notes (ISR): in order of pressing, physically down or held by the pedal / latch */
static struct { uint8_t note, vel, phys; } held[NPART][NHELD];   /* per sound: its keys */
static uint32_t nheld[NPART];
static uint32_t rnd_state = 0x9E3779B9u;

static inline int64_t clampi64(int64_t v) { return v < -1000000 ? -1000000 : v > 1000000 ? 1000000 : v; }

static void held_remove(uint32_t p, uint32_t note)
{
    uint32_t i, j;
    for (i = j = 0; i < nheld[p]; i++)
        if (held[p][i].note != note) held[p][j++] = held[p][i];
    nheld[p] = j;
}

#include "rw_dsp.h"                            /* (0.6) Rick Wright's own voices: the blocks, */
#include "rw_poly.h"                           /* the POLY engine (and in it the LEAD) */

static int seq_phase(uint32_t *ph);             /* the sequencer (its file): running, and where in the beat (frames) */
static int seq_starting(void);                  /* the transport starts (or starts over) in this block */
static void seq_tick(void);                     /* the step sequencer (obv_seq.h): per block, after the arp */

/* the click (main: ctl_click on / off) and a one-bar count-in before a recording (main: ctl_count) */
static volatile uint32_t ctl_click, ctl_count, ui_seq_count;
static int32_t click_amp;
static uint32_t click_ph, click_inc;
static void click_start(uint32_t accent)        /* beat 1 higher and louder */
{
    click_amp = accent ? 9000 : 6000;
    click_ph = 0;
    click_inc = accent ? 233739600u : 155826400u;   /* 2400 / 1600 Hz in 2^32 / 44100 steps */
}

/* ---- the arpeggiators (per block, 0.36 ms steps): one per sound, each on its own keys and its own ARP settings */
typedef struct { uint32_t cnt, period, gate_at, pos, dir, sounding, note, was_on; } arp_t;
static arp_t arp[NPART];

/* ISR -> main loop: the notes the arps play (REC records them, not the keys that feed them), each with the key's
 * velocity and where its track was when it played (step * 256 + how far into it): REC puts it exactly there, however
 * late the main loop takes it */
#define AQ 64u
typedef struct { uint8_t on, note, part, vel; uint32_t q8; } arpev_t;
static arpev_t arp_q[AQ];
static volatile uint32_t arp_qw, arp_qr;
static uint32_t seq_q8_now(uint32_t t);         /* (obv_seq.h) where track t is in this block, 0xFFFFFFFF: not running */
static void arp_post(uint32_t p, uint32_t on, uint32_t note, uint32_t vel)
{
    arpev_t *e;
    if (arp_qw - arp_qr >= AQ) return;
    e = &arp_q[arp_qw % AQ];
    e->on = (uint8_t)on; e->note = (uint8_t)note; e->part = (uint8_t)p; e->vel = (uint8_t)vel;
    e->q8 = seq_q8_now(p);
    RING_PUBLISH();
    arp_qw++;
}

static volatile uint32_t eng_t;                 /* frames the engine has made (the MIDI clock is measured in them) */

/* a quarter in frames. The internal tempo rounded to 48 frames (~1 ms): the beat (counted in blocks of CTL) and every
 * step length (q / 1, 2, 3, 4, 6, 8, 12) come out whole, so the arp, the tracks and the bar stay locked forever (else
 * at 121 BPM the tracks slid off the beat). The tempo is off by at most 0.1 % for it. */
static uint32_t tempo_quarter(void)             /* the tempo's quarter: the MIDI clock's, else ours */
{
    if (ctl_ext_quarter) return ctl_ext_quarter;
    return (60u * FS / (uint32_t)clampi((int32_t)ctl_tempo, 40, 240) + 24u) / 48u * 48u;
}
/* the transport's: one quarter latched on each beat (obv_seq.h, with the MIDI clock's phase correction in it), so a
 * tempo that changes inside a beat cannot put the steps already counted off it; 0 = stopped */
static uint32_t seq_q;
static uint32_t quarter_len(void) { return seq_q ? seq_q : tempo_quarter(); }

static void arp_stop_note(uint32_t p)
{
    arp_t *a = &arp[p];
    if (a->sounding) { rw_note_off(p, a->note, 1); a->sounding = 0; arp_post(p, 0, a->note, 0); }
}

static void arp_step(uint32_t p)
{
    const uint8_t *pv = pt[p].p->v;
    arp_t *a = &arp[p];
    uint8_t sorted[NHELD];
    uint32_t i, j, n = nheld[p], oct = clampi(pv[SP_ARP_RANGE], 1, 4), len, k, mode = pv[SP_ARP], idx;
    for (i = 0; i < n; i++) sorted[i] = held[p][i].note;
    if (mode != AR_PLAYED)
        for (i = 1; i < n; i++) {               /* insertion sort: 16 at most */
            uint8_t t = sorted[i];
            for (j = i; j && sorted[j - 1u] > t; j--) sorted[j] = sorted[j - 1u];
            sorted[j] = t;
        }
    len = n * oct;
    if (mode == AR_RANDOM)
        k = rw_rand(&rnd_state) % len;
    else if (mode == AR_UPDOWN && len > 2u) {
        if (a->pos >= 2u * len - 2u) a->pos = 0;
        k = a->pos < len ? a->pos : 2u * len - 2u - a->pos;
        a->pos++;
    } else {
        if (a->pos >= len) a->pos = 0;
        k = mode == AR_DOWN ? len - 1u - a->pos : a->pos;
        a->pos++;
    }
    idx = k % n;
    a->note = (uint32_t)clampi((int32_t)sorted[idx] + 12 * (int32_t)(k / n), 0, 127);
    for (i = 0; i < n; i++)                     /* the velocity of that key */
        if (held[p][i].note == sorted[idx]) break;
    rw_note_on(p, a->note, i < n ? held[p][i].vel : 100u);
    arp_post(p, 1, a->note, i < n ? held[p][i].vel : 100u);
    a->sounding = 1;
    ui_arp_step++;
}

static void arp_tick(uint32_t p)
{
    const uint8_t *pv = pt[p].p->v;
    arp_t *a = &arp[p];
    uint32_t mode = pv[SP_ARP], div = STEP_PER_QUARTER[pv[SP_ARP_STEP] % NSTEP], q;
    if (mode == AR_OFF) {
        if (a->was_on) { arp_stop_note(p); a->was_on = 0; }
        return;
    }
    if (!a->was_on) { rw_notes_off_track(p); a->was_on = 1; a->pos = 0; a->cnt = 0xFFFFFFFFu; }
    if (!nheld[p]) { arp_stop_note(p); a->pos = 0; a->cnt = 0xFFFFFFFFu; return; }
    q = quarter_len();
    a->period = q / div;
    if (a->period < CTL) a->period = CTL;
    a->gate_at = a->period * sp_in(pv, SP_ARP_GATE, 100) / 100u;   /* GATE in percent of the step; 100: tied */
    {                                           /* the transport running: on its grid (the first key: at once if just
                                                 * after a line, else on the next one), as a DAW's arp */
        uint32_t ph;
        if (seq_starting()) {                   /* the transport starts in this block: the downbeat */
            if (a->sounding && a->cnt != 0xFFFFFFFFu && a->cnt < a->period / 4u) { a->cnt = 0; return; }   /* (its note
                                                 * just came, e.g. the one that started REC: it is the downbeat's) */
            a->cnt = 0; arp_stop_note(p); arp_step(p); return;
        }
        if (seq_phase(&ph)) {
            if (ph / a->period >= div) return;  /* (the last sliver of a beat: its line is the next beat's start) */
            ph %= a->period;
            if (ph < CTL || (a->cnt == 0xFFFFFFFFu && ph < a->period / 4u)) { a->cnt = ph; arp_stop_note(p); arp_step(p); return; }
            if (a->cnt == 0xFFFFFFFFu) return;  /* (waiting for the line) */
            a->cnt = ph;
            if (a->sounding && a->cnt >= a->gate_at && pv[SP_ARP_GATE] < 100u) arp_stop_note(p);
            return;
        }
    }
    if (a->cnt == 0xFFFFFFFFu || a->cnt + CTL >= a->period) {
        a->cnt = a->cnt == 0xFFFFFFFFu ? 0 : a->cnt + CTL - a->period;
        arp_stop_note(p);
        arp_step(p);
    } else {
        a->cnt += CTL;
        if (a->sounding && a->cnt >= a->gate_at && pv[SP_ARP_GATE] < 100u) arp_stop_note(p);
    }
}

/* ---- note events (ISR), per sound: its held keys, its arp, its HOLD; the pedal holds them all */
static uint32_t sus_was;                        /* bit p: sound p was held */
static inline uint32_t part_sus(uint32_t p) { return ctl_sustain || (ctl_hold >> p & 1u); }
static void ev_note_on(uint32_t p, uint32_t note, uint32_t vel)
{
    uint32_t i, arp_on = pt[p].p->v[SP_ARP] != AR_OFF, sus = part_sus(p);
    if (arp_on && sus) {                        /* latch: a new chord after all keys were up starts over */
        for (i = 0; i < nheld[p]; i++)
            if (held[p][i].phys) break;
        if (i == nheld[p]) { nheld[p] = 0; arp[p].pos = 0; arp[p].cnt = 0xFFFFFFFFu; }
    }
    held_remove(p, note);
    if (nheld[p] == NHELD) { for (i = 1; i < NHELD; i++) held[p][i - 1u] = held[p][i]; nheld[p]--; }
    held[p][nheld[p]].note = (uint8_t)note;
    held[p][nheld[p]].vel = (uint8_t)vel;
    held[p][nheld[p]].phys = 1;
    nheld[p]++;
    if (arp_on) {
        if (nheld[p] == 1u) { arp[p].pos = 0; arp[p].cnt = 0xFFFFFFFFu; }   /* the first key: a step right away */
        return;
    }
    rw_note_on(p, note, vel);
}

static void ev_note_off(uint32_t p, uint32_t note)
{
    uint32_t i;
    for (i = 0; i < nheld[p]; i++)
        if (held[p][i].note == note) held[p][i].phys = 0;
    str_key_up(p, note);                        /* (Rick Wright) STRINGS knows its own keys: more than NHELD may be down */
    if (part_sus(p)) return;                    /* the pedal / its HOLD keeps it */
    held_remove(p, note);
    if (pt[p].p->v[SP_ARP] != AR_OFF) return;
    rw_note_off(p, note, 0);
}

static void ev_sustain_up(uint32_t p)           /* the pedal / its HOLD let go: what no key holds is released */
{
    uint32_t i, j;
    {
        uint8_t gone[NHELD], ng = 0;
        for (i = j = 0; i < nheld[p]; i++)
            if (held[p][i].phys) held[p][j++] = held[p][i];
            else gone[ng++] = held[p][i].note;
        nheld[p] = j;
        if (pt[p].p->v[SP_ARP] != AR_OFF) return;
        for (i = 0; i < ng; i++) rw_note_off(p, gone[i], 0);
        str_sustain_up(p);                      /* (Rick Wright) and the STRINGS keys the list of NHELD no longer had */
    }
}

static void parts_off(uint32_t p)               /* a panic: its keys, its arp, its notes */
{
    nheld[p] = 0;
    arp_stop_note(p);
    arp[p].was_on = 0;
    rw_notes_off_track(p);
}

static void engine_events(void)
{
    uint32_t sus = 0, p;
    for (p = 0; p < NPART; p++) sus |= part_sus(p) << p;
    if (ctl_panic) { ctl_panic = 0; for (p = 0; p < NPART; p++) parts_off(p); rw_notes_off(); }
    for (p = 0; p < NPART; p++)                 /* each sound on its own: A's HOLD off never touches B */
        if ((sus_was & ~sus) >> p & 1u) ev_sustain_up(p);
    sus_was = sus;
    while (nq_r != nq_w) {
        nev_t e;
        RING_TAKE();
        e = nq[nq_r % NQ];
        p = e.part % NPART;
        nq_r++;
        if (e.type) ev_note_on(p, e.note, e.vel);
        else ev_note_off(p, e.note);
    }
}

static int32_t vol_q12;                         /* the output stage: CC 7 (each sound's VOLUME is in its voices) */

#include "rw_fx.h"                             /* (0.7) the limiter, the effects and the master */
#include "rw_strings.h"                        /* the STRINGS engine */
#include "rw_drums.h"                          /* (0.5) the DRUMS engine */

/* the mixer: each sound into its own bus, then by its level and pan to the output, and by its three sends into the
 * effects (VIBE: chorus, delay, reverb side by side, as return tracks; their MIX = the return's level) */
static int32_t bus[NPART][2u * HALF_FRAMES], snd_c[HALF_FRAMES], snd_d[HALF_FRAMES], snd_r[HALF_FRAMES], snd_v[HALF_FRAMES];
static volatile int32_t ui_out_gr = 65536;      /* (0.7) the smallest gain the output's limiter used, Q16 (the UI takes it) */
static volatile uint32_t ui_trk_peak[NPART];   /* (VIBE) each track's peak after its fader, for the mixer's meters (the UI takes it) */
static int32_t mix_g[NPART];                    /* the level as it moves (Q12, slewed per block: no zipper) */

static int32_t mix_b[NPART] = {4096, 4096, 4096, 4096};   /* (Rick Wright 0.3) the track's boost as it moves, Q12 */

static int32_t mix_m[HALF_FRAMES] __attribute__((section(".pool")));   /* (0.7) a track after its fader, both sides as one: what the sends take */
static uint32_t eng_sounding;                  /* (0.7) the last call: a track held sound */
static volatile uint32_t ctl_fx_trk;            /* (0.5.2) the track whose program shapes the effects (the panel's) */
static uint16_t fx_r[NPART][3];                 /* each track's own MIX against the returns' level, Q8 */
static void engine_audio(int32_t *out, uint32_t n)
{
    uint32_t b, i, p, used = 0, sent = 0;
    /* (Rick Wright 0.5.2) The effects are each program's own, and there is one chain. Its returns stand at the largest
     * MIX among the four tracks' programs and every track is sent in by its own MIX against that (a track at the
     * largest: as it was, to the bit); the echo's time, feedback and tone, the reverb's size, damping and pre-delay
     * and the chorus's rate and depth are those of the track the panel is on (ctl_fx_trk) */
    {
        static const uint8_t MP[3] = {SP_CHO_MIX, SP_ECHO_MIX, SP_ROOM_MIX};
        uint8_t mx[3];
        for (i = 0; i < 3u; i++) {
            mx[i] = 0;
            for (p = 0; p < NPART; p++) if (live_p[p].v[MP[i]] > mx[i]) mx[i] = live_p[p].v[MP[i]];
            for (p = 0; p < NPART; p++) fx_r[p][i] = (uint16_t)(live_p[p].v[MP[i]] == mx[i] ? 256u : (uint32_t)live_p[p].v[MP[i]] * 256u / mx[i]);
        }
        rw_fx_set(&live_p[ctl_fx_trk % NPART], mx, tempo_quarter());   /* (the delay: not each beat's phase correction, its tape slew would wobble) */
    }
    vol_q12 = (int32_t)((ctl_cc7 * ctl_cc7) >> 2);
    for (p = 0; p < NPART; p++)
        for (i = 0; i < 2u * n; i++) bus[p][i] = 0;
    for (i = 0; i < n; i++) snd_c[i] = snd_d[i] = snd_r[i] = snd_v[i] = 0;
    for (b = 0; b < n; b += CTL) {
        engine_events();
        eng_t += CTL;
        if (ctl_arp_restart) { ctl_arp_restart = 0; for (p = 0; p < NPART; p++) { arp[p].pos = 0; arp[p].cnt = 0xFFFFFFFFu; } }
        for (p = 0; p < NPART; p++) arp_tick(p);
        seq_tick();                             /* (may swap the pattern in) */
        for (p = 0; p < NPART; p++) part_prepare(&pt[p]);
        used |= pv_run(bus, b);                 /* (0.6) the eight voices: rw_poly.h */
        for (p = 0; p < NPART; p++)             /* (Rick Wright) the STRINGS engines: per track, outside the cards */
            if (str_render(p, bus[p] + 2u * b)) used |= 1u << p;
        for (p = 0; p < NPART; p++)             /* (0.5) and the DRUMS */
            if (dr_render(p, bus[p] + 2u * b)) used |= 1u << p;
    }
    eng_sounding = used;
    for (p = 0; p < NPART; p++) {               /* the mixer */
        int32_t lvl = ctl_mix_off >> p & 1u ? 0 : (int32_t)ctl_mix_lvl[p], target = (lvl * lvl * 4096 / 10000 * pt[p].trim_q12) >> 12, g0 = mix_g[p], gl, gr, sc, sd, sr, sv;   /* 100 = unity */
        uint32_t pos = (uint32_t)(clampi(ctl_mix_pan[p], -64, 64) + 64);
        int32_t b0 = mix_b[p], bt = pt[p].boost_q12;
        if (!(used >> p & 1u)) { mix_g[p] = target; mix_b[p] = bt; continue; }
        mix_g[p] += (target - g0) / 2;
        mix_b[p] += (bt - b0) / 2;
        gl = RW_PAN[128u - pos] * 4096 / 2896; /* (centre = unity: the pan law's -3 dB taken back) */
        gr = RW_PAN[pos] * 4096 / 2896;
        gl = gl > 4096 ? 4096 : gl; gr = gr > 4096 ? 4096 : gr;
        sc = ctl_mix_cho[p]; sd = ctl_mix_dly[p]; sr = ctl_mix_rev[p]; sv = ctl_mix_drv[p];
        if (fx_r[p][0] != 256u) sc = (sc * fx_r[p][0]) >> 8;   /* (0.5.2) the program's own MIX */
        if (fx_r[p][1] != 256u) sd = (sd * fx_r[p][1]) >> 8;
        if (fx_r[p][2] != 256u) sr = (sr * fx_r[p][2]) >> 8;
        {
        int32_t g = g0 << 8, dg = ((mix_g[p] - g0) << 8) / (int32_t)n;   /* (the level glides over the half, Q8) */
        int32_t bq = b0 << 8, db = ((mix_b[p] - b0) << 8) / (int32_t)n;   /* (and VOLUME's boost with it) */
        uint32_t pk = 0;
        if (b0 != 4096 || mix_b[p] != 4096)     /* VOLUME's boost (over 100 only), */
            for (i = 0; i < n; i++, bq += db) {
                bus[p][2u * i] = (int32_t)clampi64(((int64_t)bus[p][2u * i] * (bq >> 8)) >> 12);
                bus[p][2u * i + 1u] = (int32_t)clampi64(((int64_t)bus[p][2u * i + 1u] * (bq >> 8)) >> 12);
            }
#ifdef OBV_HOST
        for (i = 0; i < 2u * n; i++) { int32_t a = bus[p][i] < 0 ? -bus[p][i] : bus[p][i]; if (a > host_pre_pk[p]) host_pre_pk[p] = a; }
#endif
        for (i = 0; i < n; i++, g += dg) {      /* the soft stage, the fader and the pan */
            int32_t sl = rw_track_knee(bus[p][2u * i]), sr2 = rw_track_knee(bus[p][2u * i + 1u]);
            int32_t l = (int32_t)(((int64_t)sl * (g >> 8) >> 12) * gl >> 12), r = (int32_t)(((int64_t)sr2 * (g >> 8) >> 12) * gr >> 12);
            uint32_t al = (uint32_t)(l < 0 ? -l : l), ar = (uint32_t)(r < 0 ? -r : r);
            if (al > pk) pk = al;
            if (ar > pk) pk = ar;
            out[2u * i] += l; out[2u * i + 1u] += r;
            mix_m[i] = (l + r) >> 1;
        }
        if (sc) { sent |= 1u; for (i = 0; i < n; i++) snd_c[i] += (mix_m[i] * sc) >> 7; }   /* and the sends: only those that are open */
        if (sd) { sent |= 2u; for (i = 0; i < n; i++) snd_d[i] += (mix_m[i] * sd) >> 7; }
        if (sr) { sent |= 4u; for (i = 0; i < n; i++) snd_r[i] += (mix_m[i] * sr) >> 7; }
        if (sv) { sent |= 8u; for (i = 0; i < n; i++) snd_v[i] += (mix_m[i] * sv) >> 7; }
        if (pk > ui_trk_peak[p]) ui_trk_peak[p] = pk;
        }
    }
    for (i = 0; i < n; i++) {                   /* the output stage: a gentle tanh, never a hard clip */
        int32_t l = rw_tanh((clampi(out[2u * i], -262144, 262143) >> 2) * vol_q12 >> 10);
        int32_t r = rw_tanh((clampi(out[2u * i + 1u], -262144, 262143) >> 2) * vol_q12 >> 10);
        out[2u * i] = l;
        out[2u * i + 1u] = r;
    }
    {                                           /* the sends at the output's scale (the effects work after the output stage) */
        int32_t *const sn[4] = {snd_c, snd_d, snd_r, snd_v};
        for (p = 0; p < 4u; p++)
            if (sent >> p & 1u)
                for (i = 0; i < n; i++) sn[p][i] = rw_fit16((clampi(sn[p][i], -262144, 262143) >> 2) * vol_q12 >> 10);
    }
    rw_fx_run(out, snd_c, snd_d, snd_r, n);
    if ((sent & 8u) || (uint32_t)(dv_tone_z + 8) > 16u) rw_send_drive(out, snd_v, n);   /* (while it is sent to, and until its tone's low-pass is at rest) */
    else rw_drive_rest();
    if (used || echo_on || rv_on) {             /* (0.7) the limiter, 1.1 ms ahead of the peak; then the master */
        int32_t low = rw_limit(&rw_out_lim, out, n, RW_OUT_TOP);
        if (low < ui_out_gr) ui_out_gr = low;
#ifdef OBV_HOST
        if (low < host_gr[0]) host_gr[0] = low;
#endif
    } else rw_lim_rest(&rw_out_lim);
    rw_master(out, n);
    for (i = 0; i < n && click_amp; i++) {     /* the click: after the effects, never recorded */
        int32_t c;
        click_ph += click_inc;
        c = click_ph & 0x80000000u ? click_amp : -click_amp;
        out[2u * i] += c;
        out[2u * i + 1u] += c;
        click_amp -= (click_amp >> 8) + 1;      /* ~6 ms */
        if (click_amp < 64) click_amp = 0;
    }
}

static int engine_quiet(void)                   /* nothing sounds: a flash erase is safe */
{
    if (!pv_quiet() || !str_quiet() || !dr_quiet()) return 0;
    return nq_r == nq_w;
}

static void engine_init(void)
{
    pv_init();
    rw_fx_init();
}
