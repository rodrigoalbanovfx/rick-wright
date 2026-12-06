/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Rodrigo Albano
 * Rick Wright 0.8 - the loops: a phrase recorder, not a step sequencer (the design: ui_seq/SEQ_NOTES.md, round 2).
 *
 * Four tracks, one loop each, stacked: a loop is 1 .. 16 bars of 4/4 and a list of notes as they were played - where
 * each begins (in ticks, 96 to a quarter), how long it is held, its key and its velocity. Chords, long notes and
 * timing stay as played; nothing is cut into steps.
 *
 *   playing     the interrupt, per tick of the engine's clock (rw_engine.h): every track's place in its own loop, the
 *               notes that begin there, the notes that end. A muted loop keeps its place and plays nothing. Loop
 *               notes go straight to the voices: they never feed an arpeggiator and never touch the keys' own notes
 *   recording   one pass of the loop's length on one track. The interrupt writes the keys' notes (as it takes them
 *               from the ring, at the tick it is on) into the take; when the pass is over the main loop merges the
 *               take into the loop (seq_commit: its starts moved towards the grid by the quantize amount), and the
 *               loop before it is kept for one undo. A loop without notes takes its length from the arm
 *   changing    a track owns three buffers: the loop that plays, a spare, the undo. The main loop writes the spare
 *               and either shows it to the interrupt at once (an edit: seq_publish) or leaves it to be taken on the
 *               next bar line (a loop queued from the library: seq_queue). The interrupt only ever swaps a pointer
 *
 * The count-in is the transport running before its bar 1 (a negative place): the click, the keys live, no loop.
 *
 * (0.11) FREE, a length a new loop can have (LOOP SET): the player ends the loop, not a count of bars.
 *   the first   no loop in the session, the transport standing, no MIDI clock: nothing runs and nothing clicks.
 *               The take begins on the first note (FR_WAIT -> FR_TAKE) and ends when REC is pressed; its places
 *               are kept in frames. The interrupt then reads the length as bars and a tempo (rw_free.h), writes
 *               the loop in ticks of that tempo, and starts the transport on the loop's bar 1 in the same block:
 *               what was played L frames ago sounds again now, and every L frames after
 *   later ones  a tempo exists: the pass begins on a bar line as any pass, runs until REC, and is then the nearest
 *               whole number of bars (seq_fit): pressed early it goes on to the bar line, pressed late what was
 *               played past the line is not kept */
#define LOOP_EV 512u                            /* notes a loop holds */
#define LOOP_BARS 16u
_Static_assert(LOOP_BARS == FREE_BARS, "rw_free.h reads a FREE take as up to LOOP_BARS bars");
#define TAKE_EV 384u                            /* notes one pass can add */
#define SEQ_SOUNDING 12u                        /* loop notes sounding at once, per track */
typedef struct { uint16_t at, len; uint8_t note, vel; } lev_t;      /* at, len: ticks (and the layer, EV_*) */
typedef struct { uint8_t bars, pad; uint16_t n; lev_t ev[LOOP_EV]; } loop_t;   /* sorted by `at`; n 0: empty */
_Static_assert(sizeof(loop_t) == 4u + 6u * LOOP_EV, "loop_t is stored as it is");
/* (0.13) LAYERS: every pass that adds notes is a layer of its loop, 16 at most, numbered from 0 in the order they were
 * played. A note's layer rides in the bits its ticks never reach (a loop is 6144 ticks at most: 13 bits), so a loop
 * stored by an older firmware is one layer, the first, and the stored form did not change: `at` keeps the layer's
 * low three bits over bit 13, `len` the fourth. Each track's layers can be muted or soloed; deleting one moves the
 * ones above it down a place */
#define EV_T 0x1FFFu
#define NLAYER 16u
_Static_assert(LOOP_BARS * BAR_TICKS <= EV_T, "a loop's ticks fit under the layer's bits");
static uint32_t ev_at(const lev_t *e) { return e->at & EV_T; }
static uint32_t ev_len(const lev_t *e) { return e->len & EV_T; }
static uint32_t ev_layer(const lev_t *e) { return (uint32_t)(e->at >> 13) | (uint32_t)(e->len >> 13 & 1u) << 3; }
static void ev_put(lev_t *e, uint32_t at, uint32_t len, uint32_t layer)
{
    e->at = (uint16_t)((at & EV_T) | (layer & 7u) << 13);
    e->len = (uint16_t)((len & EV_T) | (layer >> 3 & 1u) << 13);
}
static volatile uint32_t lay_play[NTRK] = {0xFFFFu, 0xFFFFu, 0xFFFFu, 0xFFFFu};   /* bit l: layer l of the loop sounds */
static uint16_t lay_mute[NTRK], lay_solo[NTRK];
static uint8_t lay_sel[NTRK];                   /* the layer HOME + OP2 / OP3 and LAYERS act on */
/* (0.13) the layers a loop has: one above its highest */
static uint32_t loop_layers(const loop_t *l)
{
    uint32_t i, top = 0;
    for (i = 0; i < l->n; i++) { uint32_t y = ev_layer(&l->ev[i]) + 1u; if (y > top) top = y; }
    return top;
}
static uint32_t layer_notes(const loop_t *l, uint32_t y)
{
    uint32_t i, c = 0;
    for (i = 0; i < l->n; i++) if (ev_layer(&l->ev[i]) == y) c++;
    return c;
}
/* what of track t sounds: the soloed layers if there are, else all but the muted */
static void lay_apply(uint32_t t) { lay_play[t] = lay_solo[t] ? lay_solo[t] : 0xFFFFu & ~(uint32_t)lay_mute[t]; }
static void lay_reset(uint32_t t) { lay_mute[t] = lay_solo[t] = 0; lay_sel[t] = 0; lay_apply(t); }
static uint16_t lay_drop_bit(uint16_t m, uint32_t y) { return (uint16_t)((m & ((1u << y) - 1u)) | (m >> (y + 1u)) << y); }

static loop_t lp_mem[NTRK][3] __attribute__((section(".pool")));
static loop_t *volatile lp_now[NTRK] = {&lp_mem[0][0], &lp_mem[1][0], &lp_mem[2][0], &lp_mem[3][0]};
static loop_t *lp_spare[NTRK] = {&lp_mem[0][1], &lp_mem[1][1], &lp_mem[2][1], &lp_mem[3][1]};
static loop_t *lp_undo[NTRK] = {&lp_mem[0][2], &lp_mem[1][2], &lp_mem[2][2], &lp_mem[3][2]};
static uint8_t lp_undo_ok[NTRK];                /* 1: the undo holds the loop before the last change; 2: after an undo (redo) */

/* ---- main loop -> interrupt */
static volatile uint32_t sq_start, sq_stop;     /* requests; sq_start: 1 + the count-in in ticks */
static volatile uint32_t sq_mute;               /* bit t: loop t plays nothing */
static volatile uint32_t sq_queue;              /* bit t: lp_spare[t] is taken on the next bar line */
enum { RS_OFF, RS_ARMED, RS_WRITING };
static volatile uint32_t sq_rec, sq_rec_trk, sq_rec_len, sq_rec_end;   /* the pass: its state, track, length in ticks; end it now */
enum { FR_OFF, FR_WAIT, FR_TAKE };
#define FREE_UNIT (2u * CTL)                    /* a FREE take's places and lengths: this many frames (30 s in 16 bits) */
static volatile uint32_t sq_free;               /* (0.11) the pass is a session's first FREE loop: waiting for its note, taking */
static volatile uint32_t sq_rec_fit;            /* the pass is FREE at a tempo that exists: REC makes it whole bars */
static volatile uint32_t fr_frames;             /* frames since the FREE take's first note */
static volatile uint32_t ui_fr_done, ui_fr_bars;   /* interrupt -> main loop: a FREE take ended (1 + FREE_*), its bars */
/* ---- interrupt -> main loop */
static volatile uint32_t sq_run;
static volatile int32_t sq_pos;                 /* ticks since the transport's bar 1 (negative: the count-in) */
static volatile uint32_t ui_sq_done, ui_sq_full, ui_sq_taken;   /* a pass ended (merge it); the take is full; bit t: its queued loop began */
static volatile uint32_t ui_sq_beats;           /* counts every beat (the screen) */
static uint32_t sq_origin[NTRK];                /* the transport's tick at which the track's loop began its bar 1 */
static volatile uint32_t ui_sq_origin[NTRK];

static lev_t take[TAKE_EV] __attribute__((section(".pool")));
static volatile uint32_t take_n;
static uint32_t take_first;                     /* the pass is a loop's first: nothing of it plays yet */
static uint16_t take_open[128];                 /* a key down in this pass: its take entry + 1 */
static uint32_t take_since[128], sq_ticks;      /* when it went down (sq_ticks: every tick of a running transport) */

static struct { uint8_t note; uint16_t left; } sq_snd[NTRK][SEQ_SOUNDING];
static uint32_t sq_next[NTRK];                  /* the next note of each loop */
static const loop_t *sq_seen[NTRK];

static int32_t seq_grid(void) { return sq_run && sq_pos >= 0 ? sq_pos : -1; }
static uint32_t loop_ticks(const loop_t *l) { return (uint32_t)(l->bars ? l->bars : 1u) * BAR_TICKS; }

static void seq_notes_off(uint32_t t)           /* the loop's notes that sound (a key that holds the same note keeps it) */
{
    uint32_t i;
    for (i = 0; i < SEQ_SOUNDING; i++)
        if (sq_snd[t][i].left) {
            sq_snd[t][i].left = 0;
            if (!key_is_held(t, sq_snd[t][i].note)) rw_note_off(t, sq_snd[t][i].note, 1);
        }
}
static void seq_note_play(uint32_t t, const lev_t *e)
{
    uint32_t i, at = 0, least = 0xFFFFu;
    for (i = 0; i < SEQ_SOUNDING; i++) {        /* the same key again, a free place, else the one that ends first */
        if (sq_snd[t][i].left && sq_snd[t][i].note == e->note) { at = i; least = 0; break; }
        if (sq_snd[t][i].left < least) { least = sq_snd[t][i].left; at = i; }
    }
    if (sq_snd[t][at].left && !key_is_held(t, sq_snd[t][at].note)) rw_note_off(t, sq_snd[t][at].note, 1);
    sq_snd[t][at].note = e->note; sq_snd[t][at].left = ev_len(e) ? ev_len(e) : 1u;
#ifdef RW_HOST
    if (host_trace) printf("trace loop %u %u %u\n", eng_frames - CTL, t, (uint32_t)e->note);   /* (the block's frame: the clock has counted it) */
#endif
    rw_note_on(t, e->note, e->vel);
}
static void take_close(void)                    /* the pass ends: keys still down are held to here */
{
    uint32_t k;
    for (k = 0; k < 128u; k++)
        if (take_open[k]) {
            uint32_t len = sq_ticks - take_since[k];
            take[take_open[k] - 1u].len = (uint16_t)(len ? len > sq_rec_len ? sq_rec_len : len : 1u);
            take_open[k] = 0;
        }
}
static void seq_pass_end(void)
{
    take_close();
    sq_rec = RS_OFF; sq_rec_end = 0; sq_rec_fit = 0;
    ui_sq_done = 1;
}
/* (0.11) a FREE pass at a tempo that exists is over (REC, or the transport stopped): the nearest whole bars */
static void seq_fit(void)
{
    uint32_t bars = (sq_ticks - take_first + BAR_TICKS / 2u) / BAR_TICKS, n = take_n, k;
    bars = bars < 1u ? 1u : bars > LOOP_BARS ? LOOP_BARS : bars;
    sq_rec_len = bars * BAR_TICKS; sq_rec_fit = 0;
    while (n && take[n - 1u].at >= sq_rec_len) n--;   /* played past its last bar line: heard, not kept */
    if (n != take_n) {
        for (k = 0; k < 128u; k++) if (take_open[k] > n) take_open[k] = 0;
        take_n = n;
    }
}

/* a key or a MIDI note, as the interrupt takes it from the ring: into the take while a pass is written */
static void seq_on_note(uint32_t t, uint32_t on, uint32_t note, uint32_t vel)
{
    note &= 127u;
    if (sq_free != FR_OFF && t == sq_rec_trk) { /* (0.11) a first FREE loop: no clock yet, its places are frames */
        if (sq_free == FR_WAIT) {
            uint32_t i;
            if (!on) return;
            for (i = 0; i < 128u; i++) take_open[i] = 0;
            take_n = 0; ui_sq_full = 0; fr_frames = 0;
            sq_rec = RS_WRITING; sq_free = FR_TAKE;   /* the first note: the take begins on it */
        }
        if (on) {
            lev_t *e;
            if (take_open[note]) return;
            if (take_n >= TAKE_EV) { ui_sq_full = 1; return; }
            e = &take[take_n];
            e->at = (uint16_t)(fr_frames / FREE_UNIT); e->len = 0; e->note = (uint8_t)note; e->vel = (uint8_t)(vel ? vel : 1u);
            take_open[note] = (uint16_t)(take_n + 1u); take_since[note] = fr_frames;
            take_n++;
        } else if (take_open[note]) {
            uint32_t len = (fr_frames - take_since[note]) / FREE_UNIT;
            take[take_open[note] - 1u].len = (uint16_t)(len ? len : 1u);
            take_open[note] = 0;
        }
        return;
    }
    if (sq_rec != RS_WRITING || t != sq_rec_trk) return;
    if (on) {
        lev_t *e;
        uint32_t at;
        if (take_open[note]) return;
        if (take_n >= TAKE_EV || lp_now[t]->n + take_n >= LOOP_EV) { ui_sq_full = 1; return; }
        at = ((uint32_t)sq_pos - sq_origin[t] + (clk_frac >= 32768u ? 1u : 0u)) % sq_rec_len;
        e = &take[take_n];
        e->at = (uint16_t)at; e->len = 0; e->note = (uint8_t)note; e->vel = (uint8_t)(vel ? vel : 1u);
        take_open[note] = (uint16_t)(take_n + 1u); take_since[note] = sq_ticks;
        take_n++;
    } else if (take_open[note]) {
        uint32_t len = sq_ticks - take_since[note];
        take[take_open[note] - 1u].len = (uint16_t)(len ? len > sq_rec_len ? sq_rec_len : len : 1u);
        take_open[note] = 0;
    }
}

/* one tick of a running transport, past its count-in: what every loop plays here */
static void seq_play(void)
{
    uint32_t t, i;
    { static uint32_t muted; uint32_t m = sq_mute; for (t = 0; t < NTRK; t++) if ((m & ~muted) >> t & 1u) seq_notes_off(t); muted = m; }
    for (t = 0; t < NTRK; t++) {
        const loop_t *l = lp_now[t];
        uint32_t len = loop_ticks(l), at = ((uint32_t)sq_pos - sq_origin[t]) % len;
        for (i = 0; i < SEQ_SOUNDING; i++)      /* what ends here */
            if (sq_snd[t][i].left && !--sq_snd[t][i].left && !key_is_held(t, sq_snd[t][i].note)) rw_note_off(t, sq_snd[t][i].note, 1);
        if (l != sq_seen[t]) {                  /* the main loop showed another buffer: find the place in it */
            sq_seen[t] = l;
            for (i = 0; i < l->n && ev_at(&l->ev[i]) < at; i++) ;
            sq_next[t] = i;
        }
        if (at == 0u) sq_next[t] = 0;
        while (sq_next[t] < l->n && ev_at(&l->ev[sq_next[t]]) <= at) {
            const lev_t *e = &l->ev[sq_next[t]];
            if (ev_at(e) == at && !(sq_mute >> t & 1u) && (lay_play[t] >> ev_layer(e) & 1u)) seq_note_play(t, e);
            sq_next[t]++;
        }
    }
}

/* ---- (0.11) a session's first FREE loop */
static void seq_free_stop(uint32_t why)         /* the take is not kept */
{
    uint32_t k;
    for (k = 0; k < 128u; k++) take_open[k] = 0;
    take_n = 0;
    sq_free = FR_OFF; sq_rec = RS_OFF; sq_rec_end = 0; sq_rec_fit = 0;
    ui_fr_done = 1u + why;
}
/* REC: the take is the loop. `fr_frames` is its length - unless a note began in the last 60 ms: REC was meant with
 * that note, which is the next pass's first, so the loop ends on it and the note (heard as played) is not kept.
 * The loop goes into the track's spare buffer here, in the interrupt (the main loop leaves the spare alone while a
 * pass is on, seq_busy), so that it can play from this very block */
static void seq_free_end(void)
{
    uint32_t t = sq_rec_trk % NTRK, len = fr_frames, n = take_n, i = n, k, bars, q8, why, total, late, e = 0, frac = 0;
    uint64_t ratio;
    loop_t *d = lp_spare[t], *was;
    while (i > 1u && len - (uint32_t)take[i - 1u].at * FREE_UNIT <= FREE_LATE_FRAMES) i--;
    if (i < n && (uint32_t)take[i].at * FREE_UNIT >= FREE_MIN_FRAMES) { len = (uint32_t)take[i].at * FREE_UNIT; n = i; }
    for (k = 0; k < 128u; k++)
        if (take_open[k]) {                     /* keys still down are held to the end */
            if (take_open[k] <= n) {
                uint32_t l = (len - take_since[k]) / FREE_UNIT;
                take[take_open[k] - 1u].len = (uint16_t)(l ? l : 1u);
            }
            take_open[k] = 0;
        }
    why = free_fit(len, &bars, &q8);
    if (why != FREE_OK) { seq_free_stop(why); return; }
    total = bars * BAR_TICKS;
    ratio = free_ratio(total, len / CTL);
    d->bars = (uint8_t)bars; d->pad = 0;
    for (i = 0; i < n; i++) {                   /* frames -> ticks of the tempo the take turned out to have */
        uint32_t at = free_tick(take[i].at, ratio), l = free_tick(take[i].len, ratio);
        d->ev[i] = take[i];
        ev_put(&d->ev[i], at >= total ? total - 1u : at, l < 1u ? 1u : l > total ? total : l, 0);
    }
    d->n = (uint16_t)n;
    was = lp_now[t]; lp_now[t] = d; lp_spare[t] = was;
    take_n = 0;
    sq_free = FR_OFF; sq_rec = RS_OFF; sq_rec_end = 0; sq_rec_fit = 0;
    sq_free_q8 = q8; ui_fr_bars = bars; ui_fr_done = 1u + FREE_OK;
    late = fr_frames - len;                     /* (the end was a note a moment ago: the loop is already this far in) */
    if (late) {
        uint64_t tk = free_div((uint64_t)late * TPQ << 24, q8, 0);   /* ticks, Q16 */
        e = (uint32_t)(tk >> 16); frac = (uint32_t)(tk & 0xFFFFu);
    }
    sq_stop = 0; sq_start = 0;                  /* the transport: bar 1 is the loop's first note */
    sq_run = 1; sq_ticks = 0; sq_pos = (int32_t)e;
    clk_frac = frac;
    for (k = 0; k < NTRK; k++) { sq_origin[k] = ui_sq_origin[k] = 0; sq_next[k] = 0; sq_seen[k] = e ? 0 : lp_now[k]; }
    if (!e) { ui_sq_beats++; if (ctl_click) click_strike(1); }
    seq_play();
}
/* every block of the engine, after its ticks */
static void seq_on_block(void)
{
    if (sq_free != FR_TAKE) return;
    if (sq_rec_end) { seq_free_end(); return; }
    fr_frames += CTL;
    if (fr_frames > FREE_MAX_FRAMES) seq_free_stop(FREE_LONG);
}

static void seq_on_tick(void)
{
    uint32_t t, i, beat;
    if (sq_stop) {
        sq_stop = 0;
        if (sq_run) {
            for (t = 0; t < NTRK; t++) seq_notes_off(t);
            if (sq_rec == RS_WRITING) { if (sq_rec_fit) seq_fit(); seq_pass_end(); }
            sq_run = 0;
        }
    }
    if (sq_start) {
        sq_pos = 1 - (int32_t)sq_start;
        sq_start = 0; sq_run = 1; sq_ticks = 0;
        for (t = 0; t < NTRK; t++) { sq_origin[t] = ui_sq_origin[t] = 0; sq_next[t] = 0; sq_seen[t] = lp_now[t]; }
    } else if (sq_run) { sq_pos++; sq_ticks++; }
    if (!sq_run) return;
    beat = (uint32_t)(sq_pos + (int32_t)(LOOP_BARS * BAR_TICKS)) % TPQ == 0u;
    if (beat) {
        ui_sq_beats++;
        /* (0.11) the count-in clicks as the click is set: CLICK OFF counts on the screen only. (REC and ON have
         * ctl_click up through a count-in: there is one only before an armed pass) */
        if (ctl_click) click_strike((uint32_t)(sq_pos + (int32_t)(LOOP_BARS * BAR_TICKS)) % BAR_TICKS == 0u);
    }
    if (sq_pos < 0) return;
    if (sq_rec == RS_WRITING && sq_rec_end && sq_rec_fit) { seq_fit(); sq_rec_end = 0; }
    if (sq_rec == RS_WRITING && (sq_rec_end || sq_ticks - take_first >= sq_rec_len)) seq_pass_end();
    if ((uint32_t)sq_pos % BAR_TICKS == 0u) {   /* a bar line: the queued loops begin, an armed pass begins */
        uint32_t q = sq_queue;
        for (t = 0; t < NTRK; t++)
            if (q >> t & 1u) {
                loop_t *was = lp_now[t];
                seq_notes_off(t);
                lp_now[t] = lp_spare[t]; lp_spare[t] = was;
                sq_origin[t] = ui_sq_origin[t] = (uint32_t)sq_pos; sq_next[t] = 0; sq_seen[t] = lp_now[t];
            }
        if (q) { sq_queue &= ~q; ui_sq_taken |= q; }
        if (sq_rec == RS_ARMED) {
            t = sq_rec_trk % NTRK;
            if (!lp_now[t]->n) sq_origin[t] = ui_sq_origin[t] = (uint32_t)sq_pos;   /* a first pass: its bar 1 is here */
            for (i = 0; i < 128u; i++) take_open[i] = 0;
            take_n = 0; take_first = sq_ticks; ui_sq_full = 0;
            sq_rec = RS_WRITING;
        }
    }
    seq_play();
}

/* ================= the main loop's side ================= */
static int seq_busy(uint32_t t) { return (sq_queue >> t & 1u) || (sq_rec != RS_OFF && sq_rec_trk == t); }
/* where track t is: its bar (0-based), the beat in it, the loop's bars; 0 when the transport is not past its bar 1 */
static int seq_where(uint32_t t, uint32_t *bar, uint32_t *beat, uint32_t *bars)
{
    const loop_t *l = lp_now[t];
    uint32_t at;
    *bars = l->bars ? l->bars : 1u; *bar = *beat = 0;
    if (!sq_run || sq_pos < 0) return 0;
    at = ((uint32_t)sq_pos - ui_sq_origin[t]) % loop_ticks(l);
    *bar = at / BAR_TICKS; *beat = at % BAR_TICKS / TPQ;
    return 1;
}
static void loop_copy(loop_t *d, const loop_t *s) { memcpy(d, s, 4u + 6u * (uint32_t)(s->n > LOOP_EV ? LOOP_EV : s->n)); if (d->n > LOOP_EV) d->n = LOOP_EV; }
static void seq_keep(uint32_t t) { loop_copy(lp_undo[t], lp_now[t]); lp_undo_ok[t] = 1; }   /* before a change */
/* the spare holds the loop's next form: the interrupt plays it from its next tick on */
static void seq_publish(uint32_t t)
{
    loop_t *was = lp_now[t];
    lp_now[t] = lp_spare[t];                    /* (one word: the interrupt sees the old or the new) */
    lp_spare[t] = was;
}
/* the spare holds another loop: at once when stopped, else on the next bar line */
static void seq_queue(uint32_t t)
{
    if (sq_run) { sq_queue |= 1u << t; return; }
    seq_publish(t);
    ui_sq_taken |= 1u << t;
}
static void seq_unqueue(uint32_t t) { sq_queue &= ~(1u << t); }
static int seq_undo(uint32_t t)                 /* the loop and its undo change places (an undo, or its redo) */
{
    if (!lp_undo_ok[t] || seq_busy(t)) return 0;
    loop_copy(lp_spare[t], lp_undo[t]);
    loop_copy(lp_undo[t], lp_now[t]);
    seq_publish(t);
    lp_undo_ok[t] = lp_undo_ok[t] == 1u ? 2u : 1u;
    lay_reset(t);                               /* (0.13: its layers may not be the ones that were) */
    return 1;
}
static void seq_clear(uint32_t t)
{
    seq_keep(t);
    lp_spare[t]->bars = lp_now[t]->bars; lp_spare[t]->pad = 0; lp_spare[t]->n = 0;
    seq_publish(t);
    lay_reset(t);
}
static void loop_insert(loop_t *l, const lev_t *e)   /* in its place by `at` (after the ones already there) */
{
    uint32_t i = l->n;
    if (l->n >= LOOP_EV) return;
    while (i && ev_at(&l->ev[i - 1u]) > ev_at(e)) { l->ev[i] = l->ev[i - 1u]; i--; }
    l->ev[i] = *e;
    l->n++;
}
/* layer y out of the loop: its notes go, the ones above move down a place. Returns the notes taken out */
static uint32_t seq_layer_delete(uint32_t t, uint32_t y)
{
    loop_t *d = lp_spare[t];
    const loop_t *s = lp_now[t];
    uint32_t i, k = 0, gone = 0;
    if (seq_busy(t) || !layer_notes(s, y)) return 0;
    seq_keep(t);
    d->bars = s->bars; d->pad = 0;
    for (i = 0; i < s->n; i++) {
        lev_t e = s->ev[i];
        uint32_t l = ev_layer(&e);
        if (l == y) { gone++; continue; }
        if (l > y) ev_put(&e, ev_at(&e), ev_len(&e), l - 1u);
        d->ev[k++] = e;
    }
    d->n = (uint16_t)k;
    lay_mute[t] = lay_drop_bit(lay_mute[t], y); lay_solo[t] = lay_drop_bit(lay_solo[t], y);
    if (lay_sel[t] && lay_sel[t] >= y) lay_sel[t]--;
    lay_apply(t);
    seq_publish(t);
    return gone;
}
/* the take into the loop. grid: ticks (0 none); amount 0 .. 100: how far a start moves towards its line. A loop
 * without notes becomes `bars` long. Returns the notes added */
static uint32_t seq_commit(uint32_t t, uint32_t bars, uint32_t grid, uint32_t amount)
{
    loop_t *d = lp_spare[t];
    uint32_t i, n = take_n, len, layer;
    if (!n) return 0;
    seq_keep(t);
    loop_copy(d, lp_now[t]);
    if (!d->n) d->bars = (uint8_t)(bars < 1u ? 1u : bars > LOOP_BARS ? LOOP_BARS : bars);
    len = loop_ticks(d);
    layer = loop_layers(d);                     /* (0.13) the pass is the next layer; past 16 it joins the 16th */
    if (layer >= NLAYER) layer = NLAYER - 1u;
    for (i = 0; i < n; i++) {
        lev_t e = take[i];
        uint32_t at = e.at % len, l = e.len;
        if (grid && amount) {
            uint32_t line = (at + grid / 2u) / grid * grid;
            int32_t move = ((int32_t)line - (int32_t)at) * (int32_t)amount / 100;
            at = (uint32_t)((int32_t)at + move + (int32_t)len) % len;
        }
        if (!l) l = 1;
        if (l > len) l = len;
        ev_put(&e, at, l, layer);
        loop_insert(d, &e);
    }
    take_n = 0;
    seq_publish(t);
    return n;
}
/* one note of a loop changed (FIX NOTES): `i` is its place now; returns its place after (a start moves it) */
static uint32_t seq_edit(uint32_t t, uint32_t i, const lev_t *e, int remove)
{
    loop_t *d = lp_spare[t];
    uint32_t k;
    loop_copy(d, lp_now[t]);
    if (i >= d->n) return 0;
    for (k = i; k + 1u < d->n; k++) d->ev[k] = d->ev[k + 1u];
    d->n--;
    k = i;
    if (!remove) {
        loop_insert(d, e);
        for (k = 0; k < d->n; k++)
            if (d->ev[k].at == e->at && d->ev[k].note == e->note && d->ev[k].len == e->len) break;   /* (the layer too) */
    } else if (k >= d->n && k) k = d->n - 1u;
    seq_publish(t);
    return k;
}
static void seq_init(void)
{
    uint32_t t, k;
    for (t = 0; t < NTRK; t++) for (k = 0; k < 3u; k++) { lp_mem[t][k].bars = 0; lp_mem[t][k].pad = 0; lp_mem[t][k].n = 0; }
}
