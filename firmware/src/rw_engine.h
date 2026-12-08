/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Rodrigo Albano
 * Rick Wright 0.8 - the instrument's engine room: everything the audio interrupt does besides making a voice sound.
 *
 *   the sounds     four, one per track (live_p); the main loop writes them, the interrupt reads
 *   the notes      main loop -> interrupt through a ring (note_post); the interrupt owns the keys that are down, the
 *                  latch (HOLD), the pedal, the arpeggiators
 *   the clock      one musical clock for the arpeggiators, the loops (rw_seq.h) and the click: TPQ ticks to a quarter,
 *                  counted in sixteenths of a tick per block of RW_BLK frames, from the tempo or from a MIDI clock
 *                  (whose phase it leans towards, a quarter of the error per clock)
 *   the mixer      rw_mix.h: each track through its soft stage, its fader and pan, into four sends; the effects, the
 *                  limiter and the master are rw_fx.h's
 *
 * Fixed point, no division by a 64-bit number. One core: the interrupt runs whole between two instructions of the
 * main loop, so a word written by one side is read whole by the other. */
#ifndef RING_PUBLISH
#define RING_PUBLISH() __asm__ volatile("" ::: "memory")
#endif
#define NV 8u                                   /* voices of the POLY / LEAD engines, shared by the tracks */
#define NTRK 4u
#define NPART NTRK                              /* (the voices' files call a track's sound a part) */
#define NHELD 16u
#define CTL RW_BLK
#define TPQ 96u                                 /* ticks to a quarter note */
#define BAR_TICKS (4u * TPQ)

static sound_t live_p[NTRK];                    /* the four sounds as they play */

/* ---- main loop -> interrupt */
typedef struct { uint8_t on, key, vel, trk; } note_msg_t;
#define NOTE_RING 64u
static note_msg_t note_ring[NOTE_RING];
static volatile uint32_t note_w, note_r;
static void note_post(uint32_t trk, uint32_t on, uint32_t key, uint32_t vel)
{
    note_msg_t *m;
    if (note_w - note_r >= NOTE_RING) return;   /* (full: the interrupt empties it every block) */
    m = &note_ring[note_w % NOTE_RING];
    m->on = (uint8_t)on; m->key = (uint8_t)(key & 127u); m->vel = (uint8_t)vel; m->trk = (uint8_t)(trk % NTRK);
    RING_PUBLISH();
    note_w++;
}
static volatile int32_t ctl_bend;               /* -8192 .. 8191 */
static volatile int32_t ctl_tune8;              /* the master tuning, Q8 semitones */
static volatile uint32_t ctl_pedal, ctl_latch;  /* the sustain pedal; bit t: track t's HOLD */
static volatile uint32_t ctl_cc7 = 127;         /* MIDI volume */
static volatile uint32_t ctl_tempo = 120;       /* BPM, 40 .. 240 */
static volatile uint32_t ctl_ext_quarter;       /* a MIDI clock is followed: its quarter in frames (0: our own tempo) */
static volatile uint32_t ctl_ext_clocks;        /* MIDI clocks counted since its START (24 to a quarter) */
static volatile uint32_t ctl_free_q8;           /* (0.11) the tempo a FREE loop gave: its quarter in frames, Q8 (0: ctl_tempo) */
static volatile uint32_t sq_free_q8;            /* the same from the interrupt, from the take's end until the main loop has it */
static volatile uint32_t ctl_panic;
static volatile uint32_t ctl_click;             /* the click sounds on every beat of a running transport */
static volatile uint32_t ctl_fx_trk;            /* the track whose program shapes the effects (the panel's) */
static int32_t tun16[128];                      /* each key's distance from equal temperament, Q16 semitones (rw_scale.h) */
#define NOTE16(n) (((int32_t)(n) << 16) + tun16[(n) & 127u])

/* ---- interrupt -> main loop */
static volatile int32_t ui_vlevel[NV];
static volatile uint8_t ui_vnote[NV];
static volatile uint32_t ui_keys_down;          /* keys held on all tracks together (the prism) */

/* ---- the keys of a track: in the order they went down; `down`: a finger is on it (else the pedal or HOLD keeps it) */
static struct { uint8_t note, vel, phys; } held[NTRK][NHELD];
static uint32_t nheld[NTRK];
static uint32_t eng_rnd = 0x1B873593u;

#include "rw_dsp.h"
#include "rw_poly.h"

static void key_drop(uint32_t t, uint32_t note)
{
    uint32_t i, j;
    for (i = j = 0; i < nheld[t]; i++)
        if (held[t][i].note != note) held[t][j++] = held[t][i];
    nheld[t] = j;
}
static int key_is_held(uint32_t t, uint32_t note)
{
    uint32_t i;
    for (i = 0; i < nheld[t]; i++)
        if (held[t][i].note == note) return 1;
    return 0;
}

/* ---- the clock */
#include "rw_free.h"
static volatile uint32_t eng_frames;           /* frames rendered since power-on (the MIDI clock is timed in them) */
static uint32_t clk_tick, clk_frac;             /* ticks since power-on and the part of the next one, Q16 */
static int32_t clk_lean;                        /* what the MIDI clock's phase still asks for, Q16 ticks */
static uint32_t clk_ext_seen;
static uint32_t tempo_quarter(void)             /* a quarter note in frames */
{
    uint32_t bpm = ctl_tempo < 40u ? 40u : ctl_tempo > 240u ? 240u : ctl_tempo, f8 = sq_free_q8 ? sq_free_q8 : ctl_free_q8;
    return ctl_ext_quarter ? ctl_ext_quarter : f8 ? (f8 + 128u) >> 8 : 60u * FS / bpm;
}
static int32_t click_level;
static uint32_t click_phase, click_step;
static void click_strike(uint32_t one)          /* the bar's first beat higher and louder */
{
    click_level = one ? 9000 : 6000;
    click_phase = 0;
    click_step = one ? 233739600u : 155826400u; /* 2400 / 1600 Hz */
}

/* the loops (rw_seq.h): one tick of the clock; a note from the keys or MIDI as the interrupt takes it */
static void seq_on_tick(void);
static void seq_on_block(void);
static void seq_on_note(uint32_t t, uint32_t on, uint32_t note, uint32_t vel);
static int32_t seq_grid(void);                  /* the transport runs: ticks since its bar 1 (else -1) */

/* ---- the arpeggiators: one per track, on its own keys. A step is a whole number of ticks; with the transport running
 * the steps stand on its grid, else on the first key's own */
typedef struct { uint32_t on, origin, idx, sounding, note, left, wait; } arp_t;
static arp_t arp[NTRK];
static volatile uint32_t ui_arp_steps;
static void arp_release(uint32_t t)
{
    if (arp[t].sounding) { rw_note_off(t, arp[t].note, 1); arp[t].sounding = 0; }
}
static void arp_play(uint32_t t)
{
    const uint8_t *sv = live_p[t].v;
    arp_t *a = &arp[t];
    uint8_t order[NHELD];
    uint32_t n = nheld[t], i, j, range = sp_in(sv, SP_ARP_RANGE, 4), kind = sv[SP_ARP], span, k, key, vel = 100;
    if (!n) return;
    if (range < 1u) range = 1;
    for (i = 0; i < n; i++) order[i] = held[t][i].note;
    if (kind != AR_PLAYED)                      /* by pitch */
        for (i = 1; i < n; i++) {
            uint8_t x = order[i];
            for (j = i; j && order[j - 1u] > x; j--) order[j] = order[j - 1u];
            order[j] = x;
        }
    span = n * range;
    if (kind == AR_RANDOM) k = rw_rand(&eng_rnd) % span;
    else if (kind == AR_UPDOWN && span > 2u) {  /* up and back, the ends once */
        uint32_t round = 2u * span - 2u;
        k = a->idx % round;
        if (k >= span) k = round - k;
        a->idx = (a->idx + 1u) % round;
    } else {
        k = a->idx % span;
        a->idx = (k + 1u) % span;
        if (kind == AR_DOWN) k = span - 1u - k;
    }
    key = order[k % n];
    for (i = 0; i < n; i++) if (held[t][i].note == key) vel = held[t][i].vel;
    key += 12u * (k / n);
    if (key > 127u) key = 127;
    arp_release(t);
    a->note = key; a->sounding = 1;
    rw_note_on(t, key, vel);
    ui_arp_steps++;
}
static void arp_on_tick(uint32_t t)
{
    const uint8_t *sv = live_p[t].v;
    arp_t *a = &arp[t];
    uint32_t period = TPQ / STEP_PER_QUARTER[sv[SP_ARP_STEP] % NSTEP], gate = sp_in(sv, SP_ARP_GATE, 100), at;
    int32_t grid = seq_grid();
    if (sv[SP_ARP] == AR_OFF) {
        if (a->on) { arp_release(t); a->on = 0; }
        return;
    }
    if (!a->on) { rw_notes_off_track(t); a->on = 1; a->idx = 0; a->wait = 1; }
    if (!nheld[t]) { arp_release(t); a->idx = 0; a->wait = 1; return; }
    if (grid >= 0) at = (uint32_t)grid % period;
    else {
        if (a->wait) a->origin = clk_tick;      /* stopped: the first key is the grid */
        at = (clk_tick - a->origin) % period;
    }
    if (a->wait && grid >= 0 && at > period / 4u) return;   /* running: a key that came late waits for the next line */
    if (at == 0u || a->wait) {
        if (a->wait && at) a->left = period - at; else a->left = period;
        a->wait = 0;
        arp_play(t);
        a->left = gate >= 100u ? 0u : (a->left * gate + 99u) / 100u;   /* ticks the note sounds; 0: until the next one */
        return;
    }
    if (a->sounding && a->left && !--a->left) arp_release(t);
}

/* ---- a note as the interrupt takes it */
static inline uint32_t trk_kept(uint32_t t) { return ctl_pedal || (ctl_latch >> t & 1u); }
static void key_down(uint32_t t, uint32_t note, uint32_t vel)
{
    uint32_t i, arp_on = live_p[t].v[SP_ARP] != AR_OFF;
    if (arp_on && trk_kept(t)) {                /* latched: a new chord after every finger left starts over */
        for (i = 0; i < nheld[t]; i++) if (held[t][i].phys) break;
        if (i == nheld[t]) { nheld[t] = 0; arp[t].idx = 0; arp[t].wait = 1; }
    }
    key_drop(t, note);
    if (nheld[t] == NHELD) key_drop(t, held[t][0].note);
    held[t][nheld[t]].note = (uint8_t)note; held[t][nheld[t]].vel = (uint8_t)vel; held[t][nheld[t]].phys = 1;
    nheld[t]++;
    if (!arp_on) rw_note_on(t, note, vel);
    else if (nheld[t] == 1u) { arp[t].idx = 0; arp[t].wait = 1; }   /* (stopped: its first step in this block, engine_notes) */
}
static void key_up(uint32_t t, uint32_t note)
{
    uint32_t i;
    for (i = 0; i < nheld[t]; i++) if (held[t][i].note == note) held[t][i].phys = 0;
    str_key_up(t, note);
    if (trk_kept(t)) return;
    key_drop(t, note);
    if (live_p[t].v[SP_ARP] == AR_OFF) rw_note_off(t, note, 0);
}
static void keys_unkeep(uint32_t t)             /* the pedal or HOLD let go: what no finger holds ends */
{
    uint32_t i, j, n = nheld[t], arp_on = live_p[t].v[SP_ARP] != AR_OFF;
    uint8_t gone[NHELD], ng = 0;
    for (i = j = 0; i < n; i++) {
        if (held[t][i].phys) held[t][j++] = held[t][i];
        else gone[ng++] = held[t][i].note;
    }
    nheld[t] = j;
    if (arp_on) return;
    for (i = 0; i < ng; i++) rw_note_off(t, gone[i], 0);
    str_sustain_up(t);
}
static void trk_silence(uint32_t t)
{
    nheld[t] = 0;
    arp_release(t); arp[t].on = 0;
    rw_notes_off_track(t);
}
static uint32_t kept_before;
static void engine_notes(void)
{
    uint32_t kept = 0, t, n = 0;
    for (t = 0; t < NTRK; t++) kept |= trk_kept(t) << t;
    if (ctl_panic) { ctl_panic = 0; for (t = 0; t < NTRK; t++) trk_silence(t); rw_notes_off(); }
    for (t = 0; t < NTRK; t++) if ((kept_before & ~kept) >> t & 1u) keys_unkeep(t);
    kept_before = kept;
    while (note_r != note_w) {
        note_msg_t m = note_ring[note_r % NOTE_RING];
        note_r++;
        seq_on_note(m.trk, m.on, m.key, m.vel);
#ifdef RW_HOST
        if (host_trace && m.on) printf("trace key %u %u %u\n", eng_frames, (uint32_t)m.trk, (uint32_t)m.key);
#endif
        if (m.on) key_down(m.trk, m.key, m.vel); else key_up(m.trk, m.key);
    }
    if (seq_grid() < 0)                         /* stopped: a new chord's first step now, with every key that came with it */
        for (t = 0; t < NTRK; t++) if (arp[t].wait && nheld[t] && live_p[t].v[SP_ARP] != AR_OFF) arp_on_tick(t);
    for (t = 0; t < NTRK; t++) n += nheld[t];
    ui_keys_down = n;
}

/* one block of the clock: the ticks that fall in it */
static void engine_clock(void)
{
    uint32_t q = tempo_quarter(), step = CTL * TPQ * 65536u / (q ? q : 1u), t;
    eng_frames += CTL;
    if (ctl_ext_quarter) {                      /* lean towards the MIDI clock: each clock is four ticks */
        uint32_t c = ctl_ext_clocks;
        int32_t grid = seq_grid();
        if (c != clk_ext_seen && grid >= 0) {
            int32_t err = (int32_t)(c * (TPQ / 24u)) - grid;
            clk_ext_seen = c;
            if (err > -(int32_t)TPQ && err < (int32_t)TPQ) clk_lean = (err * 65536 - (int32_t)clk_frac) / 4;
        }
        if (clk_lean) {
            int32_t give = clk_lean > (int32_t)(step / 2u) ? (int32_t)(step / 2u) : clk_lean < -(int32_t)(step / 2u) ? -(int32_t)(step / 2u) : clk_lean;
            clk_lean -= give; step = (uint32_t)((int32_t)step + give);
        }
    } else {
        uint32_t f8 = sq_free_q8 ? sq_free_q8 : ctl_free_q8;
        clk_lean = 0;
        if (f8) {                               /* (0.11) a FREE loop's tempo: counted with its remainder, so the loop
                                                 * stays as long as it was played however often it goes round */
            static uint32_t of, whole, rest, acc;
            if (f8 != of) { of = f8; whole = (uint32_t)free_div((uint64_t)(CTL * TPQ) << 24, f8, &rest); acc = 0; }
            step = whole; acc += rest;
            if (acc >= f8) { acc -= f8; step++; }
        }
    }
    clk_frac += step;
    while (clk_frac >= 65536u) {
        clk_frac -= 65536u; clk_tick++;
        seq_on_tick();
        for (t = 0; t < NTRK; t++) arp_on_tick(t);
    }
    seq_on_block();
}

#include "rw_fx.h"
#include "rw_strings.h"
#include "rw_drums.h"
#include "rw_mix.h"

static int engine_quiet(void)                   /* nothing sounds and nothing waits: the flash may be written */
{
    static uint32_t since;                      /* (0.15.9) when the voices fell quiet: the tails get 8 s at most (an echo */
    static uint8_t armed;                       /* that never ends) */
    uint32_t now;
    if (!(pv_quiet() && str_quiet() && dr_quiet() && note_r == note_w)) { armed = 0; return 0; }
    now = fm1_ms;                               /* (0.15.9-q2) read once; `since` was fm1_ms | 1, a ms ahead on an even ms, */
    if (!armed) { armed = 1; since = now; }     /* so now - since wrapped and the 8 s passed at once: a flash write in a tail */
    return eng_still > 86u || now - since > 8000u;   /* and ~0.5 s of silence out (the echo's and the room's tails) */
}
static void engine_init(void)
{
    pv_init();
    rw_fx_init();
}
