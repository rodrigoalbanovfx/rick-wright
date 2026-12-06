/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Rodrigo Albano
 * Rick Wright 0.8 - the loops' screens and controls (the design: ui_seq/SEQ_NOTES.md, round 2; the engine: rw_seq.h).
 *
 *   PHRASE      one track's loop as an orbit: its length, the bar it is in, the pass being written
 *   PLAY OVER   the four tracks as bands: what plays, what is muted, the track under the keys
 * SEQ goes from one to the other. On both: PLAY starts and stops, REC arms a pass on the track under the keys (and
 * ends it, or takes the arm back), SELECT changes that track, KNOB 1-4 mute the four loops (left: muted), SEL opens
 * the loop picker, EDIT the loop's set-up (again: FEEL; held: LOOP TOOLS), GLO the tempo, SAVE the library.
 * Red is only ever a pass being written.
 * (0.11) LOOP SET's LENGTH begins with FREE (rw_seq.h, rw_free.h): REC arms, the first note starts the loop, REC
 * ends it and the tempo is what the loop turned out to be; PLAY instead of a note starts the transport at the
 * tempo there is, and the pass is then FREE as every later one (whole bars at REC). */
enum { SV_PHRASE, SV_OVER, SV_SET, SV_FEEL, SV_TOOLS, SV_CLEAR, SV_FIX1, SV_FIX2, SV_LIB, SV_PICK, SV_TEMPO, SV_MUTE, SV_ARM, SV_LAYERS, SV_LDEL };
enum { TOOL_UNDO, TOOL_LAYERS, TOOL_CLEAR, TOOL_FIX, TOOL_LIB, NTOOL };
static uint32_t sv = SV_PHRASE, sv_main = SV_PHRASE;
static uint32_t tool_at, fix_at, lib_n, lib_act, lib_ask, pick_trk, pick_n, sv_edit_t, sv_full_t;
static uint8_t q_no[NTRK], loop_edited[NTRK];   /* the library entry a queued loop is (+ 1); the loop differs from the library's */

static uint32_t loop_bars(uint32_t t) { return lp_now[t]->n ? lp_now[t]->bars : set.new_bars; }   /* 0: FREE */
static char fr_msg[24];                         /* 96 BPM / 2 BARS */
static void bars_text(char *s, uint32_t n) { if (!n) { s[0] = 0; scat(s, "FREE"); return; } fmt_u(s, n); scat(s, n == 1u ? " BAR" : " BARS"); }
/* a FREE loop armed now would set the tempo: no loop in the session, the transport stands, no MIDI clock is followed */
static uint32_t free_first(void)
{
    uint32_t t;
    if (set.new_bars || sq_run || sq_start || ctl_ext_quarter) return 0;
    for (t = 0; t < NTRK; t++) if (lp_now[t]->n) return 0;
    return 1;
}
static void loop_changed(uint32_t t) { loop_edited[t] = 1; store_mark(ST_LOOP0 << t); }

/* ---- (0.13) LAYERS from the keys: HOME + OP2 mutes the selected layer, HOME + OP3 solos it */
static char lay_msg[28];
static void lay_text(const char *a, uint32_t y, const char *b)
{
    lay_msg[0] = 0; scat(lay_msg, a); fmt_u(lay_msg + slen(lay_msg), y + 1u); scat(lay_msg, b);
    say(lay_msg);
}
static void lay_toggle(uint32_t t, uint32_t solo)
{
    uint32_t n = loop_layers(lp_now[t]), y = lay_sel[t], bit;
    if (!n) { say("NO LAYERS YET"); return; }
    if (y >= n) y = lay_sel[t] = (uint8_t)(n - 1u);
    bit = 1u << y;
    if (solo) { lay_solo[t] ^= (uint16_t)bit; lay_text("LAYER ", y, lay_solo[t] & bit ? " SOLO" : " SOLO OFF"); }
    else { lay_mute[t] ^= (uint16_t)bit; lay_text("LAYER ", y, lay_mute[t] & bit ? " MUTED" : " ON"); }
    lay_apply(t);
}

/* ---- (0.13) held: REC for 1 s takes the last pass back; PLAY and REC together for 1.5 s clear every loop and
 * the tempo. A press acts at once as it always did; the hold then undoes what the press began (an arm, a pass) */
static uint32_t hold_rec_t, hold_both_t, hold_both_done, hold_discard, hold_drop;
static void rec_pressed(void) { hold_rec_t = fm1_ms | 1u; }
static void rec_held(void)
{
    fm1_irq_off();
    if (sq_rec == RS_ARMED && sq_free != FR_TAKE) { sq_free = FR_OFF; sq_rec = RS_OFF; sq_rec_fit = 0; }
    else if (sq_rec == RS_WRITING && sq_free == FR_OFF) { hold_discard = 1; sq_rec_end = 1; }   /* (a pass that began while held: not kept) */
    fm1_irq_on();
    if (sv == SV_ARM) sv = sv_main;
    hold_drop = 1u + TRK;                       /* the last pass goes as soon as nothing is being written (loops_poll) */
}
static void clear_all(void)
{
    uint32_t t, k;
    fm1_irq_off();
    for (k = 0; k < 128u; k++) take_open[k] = 0;
    take_n = 0; sq_rec = RS_OFF; sq_free = FR_OFF; sq_rec_end = 0; sq_rec_fit = 0; sq_queue = 0; sq_start = 0;
    ui_sq_done = 0; ui_fr_done = 0; ui_sq_full = 0;
    fm1_irq_on();
    sq_stop = 1;
    hold_discard = hold_drop = 0; sq_free_q8 = 0;
    for (t = 0; t < NTRK; t++) {
        q_no[t] = 0;
        if (lp_now[t]->n) { seq_clear(t); loop_changed(t); } else lay_reset(t);
    }
    set_fq_put(0); set.tempo = 120; set_changed();
    if (sv != SV_PHRASE && sv != SV_OVER) sv = sv_main;
    say("ALL LOOPS CLEARED");
}
static void holds_poll(void)
{
    uint32_t bt = fm1_in.buttons, play = bt >> BTN_PLAY & 1u, rec = bt >> BTN_REC & 1u, now = fm1_ms | 1u;
    if (play && rec) {
        hold_rec_t = 0;
        if (!hold_both_done) {
            if (!hold_both_t) hold_both_t = now;
            else if (now - hold_both_t >= 1500u) { hold_both_t = 0; hold_both_done = 1; clear_all(); }
        }
        return;
    }
    hold_both_t = 0;
    if (!play && !rec) hold_both_done = 0;
    if (!rec || hold_both_done) { hold_rec_t = 0; return; }
    if (hold_rec_t && now - hold_rec_t >= 1000u) { hold_rec_t = 0; rec_held(); }
}

/* ---- the transport */
static void tr_play(void)
{
    uint32_t taking;
    if (sq_run) { sq_stop = 1; return; }
    fm1_irq_off();                              /* (0.11) a first FREE loop: PLAY ends its take as REC does; before its */
    taking = sq_free == FR_TAKE;                /* first note PLAY starts the transport at the tempo there is */
    if (taking) sq_rec_end = 1; else sq_free = FR_OFF;
    fm1_irq_on();
    if (taking) return;
    sq_start = 1u + (sq_rec == RS_ARMED ? (uint32_t)set.count_in * BAR_TICKS : 0u);
}
static void tr_arm(void)
{
    uint32_t t = TRK;
    if (sq_queue >> t & 1u) { say("A LOOP IS QUEUED"); return; }
    uint32_t first = free_first() && !lp_now[t]->n;
    sq_rec_trk = t; sq_rec_end = 0;
    sq_rec_fit = !lp_now[t]->n && !set.new_bars;    /* FREE: as long as it is played, to LOOP_BARS */
    sq_rec_len = (sq_rec_fit ? LOOP_BARS : loop_bars(t)) * BAR_TICKS;
    sq_rec = RS_ARMED;
    sq_free = first ? FR_WAIT : FR_OFF;
}
static void tr_rec(void)
{
    if (page != PG_SEQ) { page = PG_SEQ; sv = sv_main; }
    if (sq_rec == RS_WRITING) { sq_rec_end = 1; return; }
    if (sq_rec == RS_ARMED) {
        fm1_irq_off();
        if (sq_free != FR_TAKE) { sq_free = FR_OFF; sq_rec = RS_OFF; sq_rec_fit = 0; }
        fm1_irq_on();
        if (sv == SV_ARM) sv = sv_main;
        return;
    }
    if (sv == SV_OVER) { sv = SV_ARM; return; }  /* over a backing: asked first */
    tr_arm();
    if (sv == SV_ARM) sv = sv_main;
}
/* every pass of the main loop: what the interrupt reports */
static void loops_poll(void)
{
    uint32_t t, tk;
    ctl_click = set.click == CLICK_ON || (set.click == CLICK_REC && sq_rec != RS_OFF && sq_free == FR_OFF);
    holds_poll();
    if (ui_fr_done) {                           /* (0.11) a first FREE loop ended: the interrupt made the loop and its tempo */
        uint32_t why = ui_fr_done - 1u;
        ui_fr_done = 0;
        t = sq_rec_trk % NTRK;
        if (why == FREE_OK) {
            uint32_t q8 = sq_free_q8, bpm = (free_bpm10(q8) + 5u) / 10u, bars = ui_fr_bars;
            loop_copy(lp_undo[t], lp_spare[t]); lp_undo_ok[t] = 1;   /* (the spare: what the track had, nothing) */
            loop_changed(t); lay_reset(t);
            set_fq_put(q8); set.tempo = (uint8_t)clampi((int32_t)bpm, 40, 240);
            set_changed();                      /* the engine now has the tempo from the settings: the same number */
            sq_free_q8 = 0;
            fmt_tempo(fr_msg); scat(fr_msg, " BPM / "); fmt_u(fr_msg + slen(fr_msg), bars); scat(fr_msg, bars == 1u ? " BAR" : " BARS");
            say(fr_msg);
        } else say(why == FREE_SHORT ? "UNDER 1 S: NOT KEPT" : "OVER 30 S: NOT KEPT");
        if (ui_sq_full) { ui_sq_full = 0; sv_full_t = fm1_ms | 1u; }
    }
    if (ui_sq_done) {                           /* a pass ended: its notes into the loop */
        ui_sq_done = 0;
        t = sq_rec_trk % NTRK;
        if (hold_discard) { hold_discard = 0; take_n = 0; }
        else if (seq_commit(t, sq_rec_len / BAR_TICKS, GRID_TICKS[set.grid % NGRID], set.quant)) {
            loop_changed(t); lay_sel[t] = (uint8_t)(loop_layers(lp_now[t]) - 1u);   /* (0.13) the new layer is the selected one */
        }
        if (ui_sq_full) { ui_sq_full = 0; sv_full_t = fm1_ms | 1u; }
    }
    if (!sq_run && !sq_start && sq_queue)       /* stopped before the bar line came: the queued loops are taken now */
        for (t = 0; t < NTRK; t++)
            if (sq_queue >> t & 1u) { seq_unqueue(t); seq_publish(t); ui_sq_taken |= 1u << t; }
    fm1_irq_off();
    tk = ui_sq_taken; ui_sq_taken = 0;
    fm1_irq_on();
    for (t = 0; t < NTRK; t++)
        if (tk >> t & 1u) {                     /* a queued loop began: the one before it is the undo */
            loop_copy(lp_undo[t], lp_spare[t]); lp_undo_ok[t] = 1;
            lay_reset(t);
            if (q_no[t]) { set.loop_no[t] = (uint8_t)(q_no[t] - 1u); q_no[t] = 0; }
            loop_edited[t] = 0;
            store_mark(ST_SET | (ST_LOOP0 << t));
        }
    if (hold_drop && !ui_sq_done && !ui_fr_done) {   /* (0.13) REC held: the last pass, once nothing is being written */
        t = (hold_drop - 1u) % NTRK;
        if (sq_queue >> t & 1u) { hold_drop = 0; say("A LOOP IS QUEUED"); }
        else if (!seq_busy(t)) {
            uint32_t n = loop_layers(lp_now[t]);
            hold_drop = 0;
            if (!n) say("NOTHING TO UNDO");
            else { seq_layer_delete(t, n - 1u); loop_changed(t); lay_text("PASS ", n - 1u, " TAKEN BACK"); }
        }
    }
    if (sv_full_t && (fm1_ms | 1u) - sv_full_t > 2500u) sv_full_t = 0;
    if (page == PG_SEQ && sv_edit_t && (fm1_in.buttons >> BTN_EDIT & 1u) && (fm1_ms | 1u) - sv_edit_t >= 600u) {   /* EDIT held */
        sv_edit_t = 0; sv = SV_TOOLS; tool_at = 0;
    }
}

/* ---- the buttons and the knobs on the loops' page. Returns 1 if the button was the page's */
static void loop_mute_turn(uint32_t t, int32_t e)
{
    if (e < 0) set.loop_mute |= (uint8_t)(1u << t); else set.loop_mute &= (uint8_t)~(1u << t);
    set_changed();
}
static void fix_change(uint32_t which, int32_t e)
{
    uint32_t t = TRK;
    lev_t ev;
    int32_t len = (int32_t)loop_ticks(lp_now[t]);
    if (seq_busy(t) || fix_at >= lp_now[t]->n) return;
    ev = lp_now[t]->ev[fix_at];
    if (which == 0u) ev.note = (uint8_t)clampi((int32_t)ev.note + e, 0, 127);
    else if (which == 1u) ev_put(&ev, (uint32_t)(((int32_t)ev_at(&ev) + e * (int32_t)(TPQ / 8u) + len * 4) % len), ev_len(&ev), ev_layer(&ev));
    else if (which == 2u) ev_put(&ev, ev_at(&ev), (uint32_t)clampi((int32_t)ev_len(&ev) + e * (int32_t)(TPQ / 8u), (int32_t)(TPQ / 8u), len), ev_layer(&ev));
    else ev.vel = (uint8_t)clampi((int32_t)ev.vel + e * 4, 1, 127);
    fix_at = seq_edit(t, fix_at, &ev, 0);
    loop_changed(t);
}
static void lib_go(void)                        /* SAVE on the library's screen */
{
    uint32_t t = TRK;
    if (lib_act == 0u) {
        if (!lp_now[t]->n) { say("NOTHING TO SAVE"); return; }
        if (lib_bars[lib_n][t] && !lib_ask) { lib_ask = 1; return; }
        if (!lib_save(lib_n, t)) { say("WAIT: STILL WRITING"); return; }
        set.loop_no[t] = (uint8_t)lib_n; loop_edited[t] = 0; store_mark(ST_SET);
        say(sq_run ? "SAVED: WRITES AFTER STOP" : "SAVED");
    } else {
        if (!lib_bars[lib_n][t]) { say("EMPTY"); return; }
        if (seq_busy(t)) { say("FINISH THE PASS"); return; }
        if (loop_edited[t] && lp_now[t]->n && !lib_ask) { lib_ask = 1; return; }
        lib_load(lib_n, t);
        q_no[t] = (uint8_t)(lib_n + 1u);
        seq_queue(t);
        sv = sv_main;
    }
    lib_ask = 0;
}
static void loops_button(uint32_t b, uint32_t rel)
{
    uint32_t t = TRK, main = sv == SV_PHRASE || sv == SV_OVER;
    if (b >> BTN_SEQ & 1u) { if (main) sv = sv_main = sv == SV_PHRASE ? SV_OVER : SV_PHRASE; else sv = sv_main; }
    if (b >> BTN_HOME & 1u) {
        if (main) page = PG_PERFORM;
        else sv = sv == SV_LDEL ? SV_LAYERS : sv == SV_FIX1 || sv == SV_FIX2 || sv == SV_CLEAR || sv == SV_LAYERS || (sv == SV_LIB && tool_at == TOOL_LIB) ? SV_TOOLS : sv_main;
        lib_ask = 0;
    }
    if (b >> BTN_GLO & 1u) sv = sv == SV_TEMPO ? sv_main : SV_TEMPO;
    if (b >> BTN_EDIT & 1u) {
        if (sv == SV_FIX1 || sv == SV_FIX2) sv = sv == SV_FIX1 ? SV_FIX2 : SV_FIX1;
        else if (sv == SV_OVER) sv = SV_MUTE;
        else sv_edit_t = fm1_ms | 1u;           /* a tap or a hold: decided when it is let go (loops_poll: held) */
    }
    if ((rel >> BTN_EDIT & 1u) && sv_edit_t) {
        sv_edit_t = 0;
        sv = sv == SV_SET ? SV_FEEL : sv == SV_FEEL ? sv_main : SV_SET;
    }
    if (b >> BTN_SAVE & 1u) {
        if (sv == SV_LIB) lib_go();
        else { sv = SV_LIB; tool_at = 0; lib_n = set.loop_no[t] % NLIB; lib_act = 0; lib_ask = 0; }
    }
    if (b >> BTN_SEL & 1u) {
        switch (sv) {
        case SV_PHRASE: case SV_OVER: case SV_MUTE: sv = SV_PICK; pick_trk = t; pick_n = set.loop_no[t] % NLIB; break;
        case SV_PICK:
            if (sq_queue >> pick_trk & 1u) { seq_unqueue(pick_trk); q_no[pick_trk] = 0; }
            else if (sq_rec != RS_OFF && sq_rec_trk == pick_trk) say("FINISH THE PASS");
            else if (!lib_bars[pick_n][pick_trk]) say("EMPTY");
            else { lib_load(pick_n, pick_trk); q_no[pick_trk] = (uint8_t)(pick_n + 1u); seq_queue(pick_trk); if (!sq_run) sv = sv_main; }
            break;
        case SV_TOOLS:
            if (tool_at == TOOL_UNDO) say(!seq_undo(t) ? "NOTHING TO UNDO" : lp_undo_ok[t] == 2u ? "UNDONE  SEL: REDO" : "REDONE");
            else if (tool_at == TOOL_LAYERS) { uint32_t n = loop_layers(lp_now[t]); if (lay_sel[t] >= n) lay_sel[t] = (uint8_t)(n ? n - 1u : 0u); sv = SV_LAYERS; }
            else if (tool_at == TOOL_CLEAR) sv = SV_CLEAR;
            else if (tool_at == TOOL_FIX) {
                if (!lp_now[t]->n) say("NO NOTES");
                else if (seq_busy(t)) say("FINISH THE PASS");
                else { seq_keep(t); fix_at = 0; sv = SV_FIX1; }
            } else { sv = SV_LIB; lib_n = set.loop_no[t] % NLIB; lib_act = 0; lib_ask = 0; }
            if (tool_at == TOOL_UNDO) loop_changed(t);
            break;
        case SV_LAYERS:
            if (!loop_layers(lp_now[t])) say("NO LAYERS YET");
            else if (seq_busy(t)) say("FINISH THE PASS");
            else sv = SV_LDEL;
            break;
        case SV_LDEL: {
            uint32_t y = lay_sel[t];
            if (seq_busy(t)) say("FINISH THE PASS");
            else if (seq_layer_delete(t, y)) { loop_changed(t); lay_text("LAYER ", y, " DELETED"); }
            sv = SV_LAYERS;
            break;
        }
        case SV_CLEAR:
            if (seq_busy(t)) say("FINISH THE PASS"); else { seq_clear(t); loop_changed(t); say("CLEARED  UNDO BRINGS IT BACK"); }
            sv = SV_TOOLS;
            break;
        case SV_FIX1: case SV_FIX2:
            if (!seq_busy(t) && fix_at < lp_now[t]->n) { fix_at = seq_edit(t, fix_at, 0, 1); loop_changed(t); if (!lp_now[t]->n) sv = SV_TOOLS; }
            break;
        default: break;
        }
    }
}
static void loops_knobs(void)
{
    uint32_t t = TRK, i;
    int32_t e;
    if ((e = fm1_enc_take(ENC_SELECT)) != 0) {
        if (sv == SV_TOOLS) tool_at = (uint32_t)clampi((int32_t)tool_at + e, 0, NTOOL - 1);
        else if (sv == SV_LAYERS) { uint32_t n = loop_layers(lp_now[t]); if (n) lay_sel[t] = (uint8_t)clampi((int32_t)lay_sel[t] + e, 0, (int32_t)n - 1); }
        else if (sv == SV_FIX1 || sv == SV_FIX2) { if (lp_now[t]->n) fix_at = (uint32_t)clampi((int32_t)fix_at + e, 0, (int32_t)lp_now[t]->n - 1); }
        else if (sv == SV_LIB) { lib_act = e > 0; lib_ask = 0; }
        else if (sv == SV_PICK) pick_n = (uint32_t)clampi((int32_t)pick_n + e, 0, (int32_t)NLIB - 1);
        else if (sq_rec != RS_OFF) say("FINISH THE PASS");
        else { set.trk = (uint8_t)clampi((int32_t)set.trk + e, 0, (int32_t)NTRK - 1); set_changed(); }
    }
    if ((e = fm1_enc_take(ENC_ALGORITHM)) != 0 && sv == SV_PICK && !(sq_queue >> pick_trk & 1u)) {
        pick_trk = (uint32_t)clampi((int32_t)pick_trk + e, 0, (int32_t)NTRK - 1);
        pick_n = set.loop_no[pick_trk] % NLIB;
    }
    for (i = 0; i < 4u; i++) {
        if (!(e = fm1_enc_take(ENC_KNOB1 + i))) continue;
        switch (sv) {
        case SV_PHRASE: case SV_OVER: case SV_MUTE: loop_mute_turn(i, e); break;
        case SV_SET:
            if (i == 0u) set_step(&set.new_bars, e, 0, LOOP_BARS); else if (i == 1u) set_step(&set.count_in, e, 0, 2);
            set_changed();
            break;
        case SV_FEEL:
            if (i == 0u) set_step(&set.grid, e, 0, NGRID - 1); else if (i == 1u) set_step(&set.quant, e * 5, 0, 100);
            set_changed();
            break;
        case SV_LAYERS: {                       /* K1 mutes the layer (left), K2 solos it (right) */
            uint32_t n = loop_layers(lp_now[t]), bit = 1u << (lay_sel[t] & 15u);
            if (!n || i > 1u) break;
            if (i == 0u) { if (e < 0) lay_mute[t] |= (uint16_t)bit; else lay_mute[t] &= (uint16_t)~bit; }
            else { if (e > 0) lay_solo[t] |= (uint16_t)bit; else lay_solo[t] &= (uint16_t)~bit; }
            lay_apply(t);
            break;
        }
        case SV_FIX1: if (i < 2u) fix_change(i, e); break;
        case SV_FIX2: if (i < 2u) fix_change(2u + i, e); break;
        case SV_LIB: if (i == 0u) { lib_n = (uint32_t)clampi((int32_t)lib_n + e, 0, (int32_t)NLIB - 1); lib_ask = 0; } break;
        case SV_TEMPO: if (i == 0u && !ctl_ext_quarter) { set_step(&set.tempo, e, 40, 240); set_fq_put(0); set_changed(); } break;
        default: break;
        }
    }
    fm1_enc_take(ENC_PRESETS);
}

/* ================= the screens ================= */
static const strip_t ORBIT_STRIPS[] = {{0, 32, 0}, {32, 24, 0}, {56, 120, 1}, {176, 44, 0}, {220, 20, 0}};
static const strip_t BAND_STRIPS[] = {{0, 32, 0}, {32, 32, 0}, {64, 34, 0}, {98, 34, 0}, {132, 34, 0}, {166, 34, 0}, {200, 20, 0}, {220, 20, 0}};
static const strip_t SUB_STRIPS[] = {{0, 32, 0}, {32, 94, 0}, {126, 94, 0}, {220, 20, 0}};

/* where the pass or the loop of track t is: ticks into it, and its length */
static uint32_t loop_place(uint32_t t, uint32_t *len)
{
    *len = sq_rec != RS_OFF && sq_rec_trk == t && !lp_now[t]->n ? sq_rec_len : loop_ticks(lp_now[t]);
    if (!*len) *len = BAR_TICKS;
    if (!sq_run || sq_pos < 0) return 0;
    return ((uint32_t)sq_pos - ui_sq_origin[t]) % *len;
}
static const char *state_word(uint16_t *c)
{
    uint32_t t = TRK;
    if (sq_rec == RS_WRITING) { *c = RW_RED; return lp_now[sq_rec_trk % NTRK]->n ? "OVERDUB" : "RECORDING"; }
    if (sq_run && sq_pos < 0) { *c = RW_ORANGE; return "COUNT IN"; }
    if (sq_rec == RS_ARMED) { *c = RW_ORANGE; return "ARMED"; }
    if (!sq_run) { *c = RW_CREAM; return "STOPPED"; }
    *c = sv == SV_OVER ? RW_CREAM : TRK_C[t];
    return sv != SV_OVER && (set.loop_mute >> t & 1u) ? "MUTED" : "PLAYING";
}
static void pips(int32_t y, uint16_t c)         /* the four beats of the bar */
{
    uint32_t i, beat = 4;
    if (sq_run) beat = (uint32_t)(sq_pos + (int32_t)(LOOP_BARS * BAR_TICKS)) % BAR_TICKS / TPQ;
    for (i = 0; i < 4u; i++) g_rect(68 + (int32_t)i * 28, y, 18, 3, i == beat ? c : RW_RULE);
}
static void queue_text(char *s, uint32_t t)     /* 01 > 02 */
{
    fmt_nn(s, set.loop_no[t] % NLIB + 1u, 2); scat(s, " > "); fmt_nn(s + 5, q_no[t] ? q_no[t] : 0u, 2);
}
static void scene_orbit(void)
{
    uint32_t t = TRK, len, at = loop_place(t, &len), seg = 0, k, writing = sq_rec == RS_WRITING && sq_rec_trk == t;
    uint16_t sc, tc = TRK_C[t], rc;
    const char *w = state_word(&sc), *lab = "LENGTH";
    char r[28], v[12], h[40];
    r[0] = TRK_L[t]; r[1] = '/'; r[2] = 0; scat(r, ENGINE_NAME[sp_engine(cur()->v)]);
    scat(r, "  LOOP "); fmt_nn(r + slen(r), set.loop_no[t] % NLIB + 1u, 2);
    if (loop_edited[t]) scat(r, "*");
    frame_head("PHRASE", tc, r);
    g_centre(38, &FONT_S, w, sc);
    v[0] = h[0] = 0;
    rc = writing ? RW_RED : tc;
    if (sq_free == FR_TAKE) {                   /* (0.11) a first FREE loop: no bars yet, the time it has run */
        uint32_t f = fr_frames, s10 = f * 10u / FS;
        lab = "SECONDS"; fmt_u(v, s10 / 10u); scat(v, "."); fmt_u(v + slen(v), s10 % 10u);
        seg = f / (FREE_MAX_FRAMES / 72u) + 1u; rc = RW_RED;
        scat(h, "REC: CLOSE THE LOOP");
    } else if (sq_run && sq_pos < 0) {
        uint32_t total = (uint32_t)set.count_in * BAR_TICKS, left = (uint32_t)-sq_pos;
        lab = "BEATS"; fmt_u(v, (left + TPQ - 1u) / TPQ);
        seg = total ? (total - left) * 72u / total : 0u; rc = RW_ORANGE;
        scat(h, "KEYS LIVE / WAIT");
    } else if (sq_run) {
        lab = "BAR"; fmt_u(v, at / BAR_TICKS + 1u);
        if (sq_rec_fit && sq_rec != RS_OFF && sq_rec_trk == t) { len = BAR_TICKS; at %= BAR_TICKS; }   /* (0.11) FREE: no last bar yet, the ring is the bar */
        else { scat(v, "/"); fmt_u(v + slen(v), len / BAR_TICKS); }
        seg = at * 72u / len + 1u;
        if (writing && sq_rec_fit) scat(h, "FREE / REC: END ON THE BAR");
        else if (writing) scat(h, lp_now[t]->n ? "ADDING / REC: END PASS" : "FIRST PASS / KEYS WRITE");
        else if (sq_rec == RS_ARMED) scat(h, "STARTS ON THE NEXT BAR");
        else if (sq_queue >> t & 1u) { queue_text(h, t); scat(h, " / NEXT BAR"); }
        else if (set.loop_mute >> t & 1u) { h[0] = TRK_L[t]; h[1] = 0; scat(h, " LOOP OFF / KEYS LIVE"); }
        else scat(h, lp_now[t]->n ? "REC: ADD A PASS" : "REC: RECORD A LOOP");
    } else {
        if (loop_bars(t)) fmt_u(v, loop_bars(t)); else scat(v, "FREE");
        if (sq_free == FR_WAIT) scat(h, "PLAY A NOTE: IT STARTS");
        else if (sq_rec == RS_ARMED) scat(h, set.count_in ? "PLAY: BEGIN COUNT" : "PLAY: BEGIN");
        else { scat(h, "REC: ARM / "); bars_text(h + slen(h), loop_bars(t)); }
    }
    if (sv_full_t) { h[0] = 0; scat(h, "FULL / PASS KEPT"); }
    if (g_own(72, 108, seg * 131u + rc))
        for (k = 0; k < 72u; k++) {             /* the ring from its top, clockwise; a gap at every quarter */
            uint32_t a0 = (k + 54u) % 72u, a1 = (k + 55u) % 72u;
            int32_t rr;
            if (k % 18u == 0u) continue;
            for (rr = 52; rr >= (k < seg ? 51 : 52); rr--)
                cv_line(120 + ((rr * RW_COS[a0] + 128) >> 8), 127 + ((rr * RW_COS[(a0 + 54u) % 72u] + 128) >> 8),
                        120 + ((rr * RW_COS[a1] + 128) >> 8), 127 + ((rr * RW_COS[(a1 + 54u) % 72u] + 128) >> 8), k < seg ? rc : RW_RULE);
        }
    g_centre(98, &FONT_S, lab, RW_MUTED);
    g_centre(114, &FONT_L, v, RW_CREAM);
    pips(188, writing ? RW_RED : sq_run && sq_pos < 0 ? RW_ORANGE : tc);
    g_centre(198, &FONT_S, h, writing || sv_full_t ? RW_RED : RW_MUTED);
    frame_foot(sq_free == FR_TAKE ? "THE LOOP SETS THE TEMPO" : sq_run ? "PLAY: STOP  EDIT: MORE" : "PLAY: GO  EDIT: MORE");
}
static void scene_bands(void)
{
    uint32_t t = TRK, i, k;
    uint16_t sc;
    const char *w = state_word(&sc);
    char r[28], l[40];
    r[0] = 0; scat(r, "LIVE "); r[5] = TRK_L[t]; r[6] = 0; scat(r, " / "); scat(r, ENGINE_NAME[sp_engine(cur()->v)]);
    frame_head("PLAY OVER", TRK_C[t], r);
    g_centre(40, &FONT_S, w, sc);
    for (i = 0; i < NTRK; i++) {
        const loop_t *lp = lp_now[i];
        int32_t y = 72 + 34 * (int32_t)i;
        uint32_t len, at = loop_place(i, &len), muted = set.loop_mute >> i & 1u, writing = sq_rec == RS_WRITING && sq_rec_trk == i;
        uint16_t c = TRK_C[i], lc = RW_CREAM;
        char lt[2] = {TRK_L[i], 0};
        g_text(16, y, &FONT_S, lt, c);
        l[0] = 0;
        if (writing) { scat(l, lp->n ? "DUB" : "REC"); lc = RW_RED; }
        else if (sq_queue >> i & 1u) { fmt_nn(l, q_no[i], 2); scat(l, " NEXT"); }
        else if (muted && lp->n) { scat(l, "MUTED"); lc = RW_MUTED; }
        else { sound_name(l, live_p[i].v); if (i == t) lc = c; }
        g_text(38, y, &FONT_S, l, lc);
        if (i == t) g_rect(8, y + 2, 2, 12, c);
        if (!lp->n) g_rect(140, y + 8, 84, 1, i == t ? c : RW_RULE);   /* no loop: the keys' own line */
        else if (muted) { g_rect(140, y + 8, 84, 1, RW_RULE); g_line(176, y + 4, 188, y + 12, RW_MUTED); }
        else {
            uint8_t col[28];
            uint32_t tl = loop_ticks(lp);
            for (k = 0; k < 28u; k++) col[k] = 0;
            for (k = 0; k < lp->n; k++) { uint32_t s = ev_at(&lp->ev[k]) * 28u / tl; if (s < 28u && col[s] < 5u) col[s]++; }
            g_rect(140, y + 8, 84, 2, c);
            for (k = 0; k < 28u; k++) if (col[k]) g_rect(140 + (int32_t)k * 3, y + 8 - 2 * col[k], 1, 2 * col[k], c);
            if (sq_run && sq_pos >= 0) g_rect(140 + (int32_t)(at / TPQ * 84u / (len / TPQ)), y + 3, 2, 12, RW_CREAM);
        }
    }
    l[0] = 0;
    if (sv_full_t) scat(l, "FULL / PASS KEPT");
    else if (sq_free == FR_TAKE) { uint32_t s10 = fr_frames * 10u / FS; scat(l, "FREE / "); fmt_u(l + slen(l), s10 / 10u); scat(l, "."); fmt_u(l + slen(l), s10 % 10u); scat(l, " S / REC: CLOSE"); }
    else if (sq_free == FR_WAIT) { l[0] = TRK_L[sq_rec_trk % NTRK]; l[1] = 0; scat(l, " ARMED / PLAY A NOTE"); }
    else if (sq_run && sq_pos < 0) { fmt_u(l, ((uint32_t)-sq_pos + TPQ - 1u) / TPQ); scat(l, " BEATS TO RECORD"); }
    else if (sq_run) { scat(l, "BAR "); fmt_u(l + slen(l), (uint32_t)sq_pos / BAR_TICKS + 1u); scat(l, " / BEAT "); fmt_u(l + slen(l), (uint32_t)sq_pos % BAR_TICKS / TPQ + 1u); }
    else if (sq_rec == RS_ARMED) { l[0] = TRK_L[sq_rec_trk % NTRK]; l[1] = 0; scat(l, " ARMED / PLAY: COUNT"); }
    else scat(l, "KEYS LIVE / REC OFF");
    g_centre(202, &FONT_S, l, RW_MUTED);
    frame_foot("K1-4: MUTE  SEL: LOOPS");
}
/* a labelled value of a set-up screen: slot 0 above, 1 below */
static void sub_value(uint32_t i, const char *label, const char *v)
{
    int32_t y = 44 + (int32_t)i * 62;
    char l[28];
    l[0] = (char)('1' + i); l[1] = ' '; l[2] = 0; scat(l, label);
    g_text(14, y, &FONT_S, l, RW_MUTED);
    g_text(14, y + 18, &FONT_L, v, RW_CREAM);
}
static void scene_sub(void)
{
    static const char *const TOOL[NTOOL] = {"UNDO PASS", "LAYERS", "CLEAR LOOP", "FIX NOTES", "LOOP LIBRARY"};
    uint32_t t = TRK, i;
    uint16_t tc = TRK_C[t];
    const loop_t *lp = lp_now[t];
    char r[28], a[28], b[40];
    const char *foot = "HOME: BACK";
    r[0] = TRK_L[t]; r[1] = 0; scat(r, " / LOOP "); fmt_nn(r + slen(r), set.loop_no[t] % NLIB + 1u, 2);
    if (loop_edited[t]) scat(r, " *");
    a[0] = b[0] = 0;
    switch (sv) {
    case SV_SET:
        frame_head("LOOP SET", tc, r);
        bars_text(a, set.new_bars); sub_value(0, "LENGTH", a);
        if (set.count_in) bars_text(b, set.count_in); else scat(b, "OFF");
        sub_value(1, "COUNT IN", b);
        if (lp->n) { a[0] = 0; scat(a, "THIS LOOP HAS "); bars_text(a + slen(a), lp->bars); g_text(14, 176, &FONT_S, a, RW_MUTED); g_text(14, 194, &FONT_S, "CLEAR IT FOR A NEW LENGTH", RW_MUTED); }
        else if (!set.new_bars) {               /* (0.11) */
            g_text(14, 176, &FONT_S, free_first() ? "FIRST NOTE STARTS, REC ENDS" : "REC ENDS IT ON THE BAR", RW_MUTED);
            g_text(14, 194, &FONT_S, free_first() ? "THE LOOP SETS THE TEMPO" : "AT THE TEMPO THERE IS", RW_MUTED);
        }
        foot = "EDIT: FEEL   HOME: BACK";
        break;
    case SV_FEEL:
        frame_head("FEEL", tc, "NEXT PASS");
        sub_value(0, "GRID", GRID_NAME[set.grid % NGRID]);
        fmt_u(a, set.quant); scat(a, "%"); sub_value(1, "QUANTIZE AMOUNT", a);
        g_text(14, 186, &FONT_S, "0% FREE / 100% ON GRID", RW_MUTED);
        foot = "EDIT: BACK   HOME: BACK";
        break;
    case SV_TOOLS:
        frame_head("LOOP TOOLS", tc, r);
        for (i = 0; i < NTOOL; i++) {
            if (i == tool_at) g_rect(14, 52 + (int32_t)i * 32, 3, 12, tc);
            g_text(26, 50 + (int32_t)i * 32, &FONT_S, TOOL[i], i == tool_at ? RW_CREAM : RW_MUTED);
        }
        foot = "SELECT: TOOL   SEL: OPEN";
        break;
    case SV_CLEAR:
        a[0] = 0; scat(a, "CLEAR "); a[6] = TRK_L[t]; a[7] = '?'; a[8] = 0;
        frame_head(a, tc, r);
        bars_text(b, lp->bars ? lp->bars : 1u); g_centre(70, &FONT_S, b, RW_CREAM);
        g_centre(110, &FONT_S, "ONLY THIS LOOP", RW_MUTED);
        g_centre(150, &FONT_S, "SEL: CLEAR / HOME: KEEP", RW_CREAM);
        break;
    case SV_LAYERS: {                           /* (0.13) five rows around the selected one */
        uint32_t n = loop_layers(lp), y0, y;
        frame_head("LAYERS", tc, r);
        if (!n) { g_centre(96, &FONT_S, "NO LAYERS YET", RW_MUTED); g_centre(122, &FONT_S, "EVERY PASS IS ONE", RW_MUTED); foot = "HOME: BACK"; break; }
        y0 = lay_sel[t] < 2u ? 0u : lay_sel[t] - 2u;
        if (n > 5u && y0 > n - 5u) y0 = n - 5u;
        if (n <= 5u) y0 = 0;
        for (y = y0; y < n && y < y0 + 5u; y++) {
            int32_t row = 50 + (int32_t)(y - y0) * 30;
            uint32_t sel = y == lay_sel[t], m = lay_mute[t] >> y & 1u, so = lay_solo[t] >> y & 1u;
            uint32_t heard = lay_play[t] >> y & 1u;
            if (sel) g_rect(14, row + 2, 3, 12, tc);
            a[0] = 'L'; fmt_nn(a + 1, y + 1u, 2);
            g_text(26, row, &FONT_S, a, sel ? RW_CREAM : RW_MUTED);
            fmt_u(b, layer_notes(lp, y)); scat(b, " NOTES");
            g_text(70, row, &FONT_S, b, heard ? (sel ? RW_CREAM : RW_MUTED) : RW_RULE);
            if (so || m) g_right(226, row, &FONT_S, so ? "SOLO" : "MUTE", so ? tc : RW_MUTED);
        }
        foot = "K1: MUTE  K2: SOLO  SEL: DEL";
        break;
    }
    case SV_LDEL:
        a[0] = 0; scat(a, "DELETE L"); fmt_nn(a + slen(a), lay_sel[t] + 1u, 2); scat(a, "?");
        frame_head(a, tc, r);
        fmt_u(b, layer_notes(lp, lay_sel[t])); scat(b, " NOTES"); g_centre(70, &FONT_S, b, RW_CREAM);
        g_centre(110, &FONT_S, "THE ONES ABOVE MOVE DOWN", RW_MUTED);
        g_centre(150, &FONT_S, "SEL: DELETE / HOME: KEEP", RW_CREAM);
        break;
    case SV_FIX1: case SV_FIX2: {
        uint32_t len = loop_ticks(lp);
        fmt_u(r, fix_at + 1u); scat(r, "/"); fmt_u(r + slen(r), lp->n); scat(r, sv == SV_FIX1 ? "   1/2" : "   2/2");
        frame_head("FIX NOTES", tc, r);
        if (fix_at < lp->n) {
            const lev_t *e = &lp->ev[fix_at];
            if (sv == SV_FIX1) {
                fmt_note(a, e->note); sub_value(0, "PITCH", a);
                fmt_u(b, ev_at(e) / BAR_TICKS + 1u); scat(b, "."); fmt_u(b + slen(b), ev_at(e) % BAR_TICKS / TPQ + 1u); scat(b, "."); fmt_nn(b + slen(b), ev_at(e) % TPQ, 2);
                sub_value(1, "START", b);
            } else {
                static const uint16_t NV_T[5] = {TPQ / 4u, TPQ / 2u, TPQ, 2u * TPQ, 4u * TPQ};
                static const char *const NV_N[5] = {"1/16", "1/8", "1/4", "1/2", "1 BAR"};
                for (i = 0; i < 5u && NV_T[i] != ev_len(e); i++) ;
                if (i < 5u) scat(a, NV_N[i]);
                else { uint32_t h = ev_len(e) * 100u / TPQ; fmt_u(a, h / 100u); scat(a, "."); fmt_nn(a + slen(a), h % 100u, 2); }
                sub_value(0, i < 5u ? "DURATION" : "DURATION / BEATS", a);
                fmt_u(b, e->vel); sub_value(1, "VELOCITY", b);
            }
            g_rect(14, 180, 212, 1, RW_RULE);     /* where it is in the loop */
            g_rect(14 + (int32_t)(ev_at(e) * 212u / len), 177, (int32_t)(ev_len(e) * 212u / len) + 2, 4, tc);
        }
        foot = "SELECT: NOTE   SEL: DELETE";
        break;
    }
    case SV_LIB:
        frame_head("LIBRARY", tc, r);
        fmt_nn(a, lib_n + 1u, 2); sub_value(0, "SLOT", a);
        if (lib_bars[lib_n][t]) bars_text(b, lib_bars[lib_n][t]); else scat(b, "EMPTY");
        g_right(226, 70, &FONT_S, b, RW_MUTED);
        g_text(14, 106, &FONT_S, "SELECT: ACTION", RW_MUTED);
        g_text(14, 124, &FONT_L, lib_act ? "LOAD" : "SAVE", lib_ask ? RW_ORANGE : RW_CREAM);
        g_text(14, 186, &FONT_S, lib_ask ? (lib_act ? "UNSAVED LOOP / SAVE: REPLACE" : "SAVE AGAIN: OVERWRITE") : lib_act ? "STARTS ON THE NEXT BAR" : "WRITES AFTER STOP", lib_ask ? RW_ORANGE : RW_MUTED);
        foot = "SAVE: DO   HOME: BACK";
        break;
    case SV_PICK: {
        uint16_t pc = TRK_C[pick_trk % NTRK];
        a[0] = 0; scat(a, "LOOP "); a[5] = TRK_L[pick_trk]; a[6] = 0;
        r[0] = 0; scat(r, ENGINE_NAME[sp_engine(live_p[pick_trk].v)]); scat(r, " / LIVE "); i = slen(r); r[i] = TRK_L[t]; r[i + 1u] = 0;
        frame_head(a, pc, r);
        if (sq_queue >> pick_trk & 1u) {
            queue_text(b, pick_trk);
            g_centre(72, &FONT_L, b, RW_CREAM);
            g_centre(118, &FONT_S, "NEXT BAR", pc);
            pips(158, pc);
            foot = "SEL: CANCEL   HOME: BACK";
        } else {
            b[0] = 0; scat(b, "NOW "); fmt_nn(b + 4, set.loop_no[pick_trk] % NLIB + 1u, 2);
            g_text(14, 46, &FONT_S, b, RW_MUTED);
            fmt_nn(a, pick_n + 1u, 2); g_text(14, 68, &FONT_L, a, RW_CREAM);
            b[0] = 0; if (lib_bars[pick_n][pick_trk]) bars_text(b, lib_bars[pick_n][pick_trk]); else scat(b, "EMPTY");
            g_text(14, 112, &FONT_S, b, pc);
            g_text(14, 160, &FONT_S, sq_run ? "SEL: QUEUE ON NEXT BAR" : "SEL: LOAD", RW_MUTED);
            foot = "SELECT: LOOP   ALGO: TRACK";
        }
        break;
    }
    case SV_TEMPO:
        frame_head("TEMPO", tc, ctl_ext_quarter ? "MIDI CLOCK" : set_fq() ? "FROM THE LOOP" : "INTERNAL CLOCK");
        fmt_tempo(a);
        g_centre(72, &FONT_L, a, RW_CREAM);
        g_centre(118, &FONT_S, "BPM", tc);
        pips(158, tc);
        foot = ctl_ext_quarter ? "FOLLOWING   HOME: BACK" : "K1: BPM   HOME: BACK";
        break;
    case SV_MUTE:
        frame_head("MUTE", tc, "LOOPS / KEYS LIVE");
        for (i = 0; i < NTRK; i++) {
            int32_t y = 56 + 36 * (int32_t)i;
            a[0] = (char)('1' + i); a[1] = ' '; a[2] = TRK_L[i]; a[3] = 0;
            g_text(14, y, &FONT_S, a, TRK_C[i]);
            g_text(84, y, &FONT_S, !lp_now[i]->n ? "EMPTY" : set.loop_mute >> i & 1u ? "MUTED" : "ON", set.loop_mute >> i & 1u ? RW_MUTED : RW_CREAM);
        }
        foot = "K1-4: MUTE   HOME: BACK";
        break;
    default:                                    /* SV_ARM */
        a[0] = 0; scat(a, "ARM "); a[4] = TRK_L[t]; a[5] = '?'; a[6] = 0;
        r[0] = 0; scat(r, "LIVE "); r[5] = TRK_L[t]; r[6] = 0;
        frame_head(a, RW_ORANGE, r);
        bars_text(b, loop_bars(t)); g_centre(66, &FONT_L, b, RW_CREAM);
        g_centre(120, &FONT_S, sq_run ? "REC AT NEXT BAR" : free_first() ? "THE FIRST NOTE STARTS IT" : "PLAY STARTS THE COUNT", RW_ORANGE);
        g_centre(160, &FONT_S, "KEYS WILL BE WRITTEN", RW_MUTED);
        foot = "REC: ARM   HOME: KEEP LIVE";
        break;
    }
    frame_foot(foot);
}
static void draw_loops(void)
{
    if (sv == SV_PHRASE) scene_show(scene_orbit, ORBIT_STRIPS, 5);
    else if (sv == SV_OVER) scene_show(scene_bands, BAND_STRIPS, 8);
    else scene_show(scene_sub, SUB_STRIPS, 4);
}
