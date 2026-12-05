/* SPDX-License-Identifier: GPL-3.0-only */
/* Rick Wright changes: Copyright (C) 2026 Rodrigo Albano. 2026-12-05 (0.2): OberVave's own panel (the blue-black
 * face, the 7-segment program number, the round knobs, the scope, the voice LEDs, the striped logo) is gone: the
 * screen is Rick Wright's (rw_ui.h, after ui/rick_wright). What stays here is OberVave's sequencer, mixer and MEMORY
 * views (Copyright (C) 2026 zvenson), in their own layout, with the colours below mapped onto the Rick Wright
 * palette: black, cream, the muted grey, and the spectrum's colours for the tracks and the accents. */
#define C_PANEL C_BLACK
#define C_CREAM RGB(242, 236, 228)
#define C_AMBER RGB(252, 164, 76)               /* the accent: the spectrum's orange */
#define C_RED RGB(240, 88, 88)
#define C_DIMT RGB(160, 160, 168)
#define C_RULE RGB(48, 48, 56)
#define C_KNOB RGB(28, 28, 34)
#define C_KNOB_HI RGB(84, 84, 96)
#define C_SCOPE_BG C_BLACK
static const uint16_t STRIPE[3] = {RGB(36, 62, 84), RGB(104, 176, 236), RGB(104, 176, 236)};   /* the playhead: the spectrum's blue, dim and full */

/* a * (1 - t) + b * t for RGB565, t = 0..256 */
static uint16_t blend565(uint16_t a, uint16_t b, uint32_t t)
{
    uint32_t r = ((a >> 11) * (256u - t) + (b >> 11) * t) >> 8;
    uint32_t g = (((a >> 5) & 63u) * (256u - t) + ((b >> 5) & 63u) * t) >> 8;
    uint32_t bl = ((a & 31u) * (256u - t) + (b & 31u) * t) >> 8;
    return (uint16_t)(r << 11 | g << 5 | bl);
}

/* ---- the parts of the screen (the app decides when) */
#define C_GREEN RGB(124, 208, 152)
/* the tracks' colours, everywhere: A yellow, B orange, C green, D violet (the spectrum's) */
static const uint16_t C_TRKC[4] = {RGB(244, 212, 100), RGB(252, 164, 76), RGB(124, 208, 152), RGB(184, 140, 228)};
#include "rw_ui.h"                             /* (Rick Wright) the header, the cards, the band, the footer, the browser, the save dialog, the splash */

/* the sequencer's strip (under the cards, rows 189..238): a line of text, then the 16 steps of track t from w0 (the page the
 * white keys play). A step: its chord as bars by pitch, dim when it plays by chance, grey when switched off, ticks
 * for a ratchet, a bridge to the next for a tie. The playhead's step is blue, the selected one framed in red. */
static void ui_steps(uint32_t t, uint32_t w0, int32_t cursor, int32_t playhead, uint32_t rec, const char *left, const char *right)
{
    uint32_t len = pat.trk[t].len, i, k;
    int32_t lo = 127, hi = 0;
    cv_begin(240, 50, C_SCOPE_BG);
    cv_text(4, 0, &FONT_S, left, C_CREAM);
    if (right) cv_text(236 - text_w(&FONT_S, right), 0, &FONT_S, right, rec ? C_RED : C_AMBER);
    if (!len) {
        cv_text(4, 24, &FONT_S, "TRACK OFF: GIVE IT A LENGTH", C_DIMT);
        cv_blit(0, 189);
        return;
    }
    for (i = 0; i < 16u && w0 + i < len; i++) {   /* the pitch range shown: the window's notes, at least an octave */
        const step_t *st = seq_step(t, w0 + i);
        for (k = 0; k < SEQ_CHORD && st->note[k]; k++) {
            if (st->note[k] < lo) lo = st->note[k];
            if (st->note[k] > hi) hi = st->note[k];
        }
    }
    if (hi < lo) { lo = 48; hi = 72; }
    if (hi - lo < 12) { lo -= (12 - (hi - lo)) / 2; hi = lo + 12; }
    for (i = 0; i < 16u; i++) {
        uint32_t n = w0 + i;
        int32_t x = (int32_t)i * 15, y = 19, h = 29;
        const step_t *st;
        uint16_t bg;
        if (n >= len) break;
        st = seq_step(t, n);
        bg = playhead >= 0 && n == (uint32_t)playhead ? STRIPE[0] : (n & 3u) ? C_KNOB : C_RULE;
        cv_rect(x + 1, y, 13, h, bg);
        if (n % 4u == 0u) cv_rect(x + 1, y, 13, 1, C_KNOB_HI);   /* the beats */
        if (!st->note[0]) cv_rect(x + 6, y + h / 2, 3, 2, C_DIMT);
        else {
            uint16_t c = st->ratch & STEP_OFF ? C_KNOB_HI : st->chance < 100u ? C_DIMT : C_CREAM;
            for (k = 0; k < SEQ_CHORD && st->note[k]; k++) {
                int32_t yy = y + h - 5 - (int32_t)(st->note[k] - lo) * (h - 9) / (hi - lo);
                cv_rect(x + 3, yy, 9, 2, c);
            }
            for (k = 0; k < (st->ratch & 3u); k++) cv_rect(x + 3 + (int32_t)k * 3, y + h - 3, 2, 2, C_AMBER);
            if (st->gate >= GATE_TIE && i < 15u) cv_rect(x + 12, y + h / 2 - 1, 5, 3, C_AMBER);
        }
        if (cursor >= 0 && n == (uint32_t)cursor) {   /* the selected step: a red frame */
            cv_rect(x, y - 1, 15, 2, C_RED); cv_rect(x, y + h - 1, 15, 2, C_RED);
            cv_rect(x, y - 1, 2, h + 1, C_RED); cv_rect(x + 13, y - 1, 2, h + 1, C_RED);
        }
    }
    cv_blit(0, 189);
}

/* a layer's hints (in the band, rows 188..219): what the keys do now, two lines */
static void ui_hints(const char *l1, const char *l2, uint16_t c1)
{
    rw_band(l1, c1, l2, C_DIMT);
}

/* ---- the full-screen sequencer (SEQ tapped), as SLOOP's STEP page but on the whole screen:
 *   0..23     the top line: the track, the view, the pattern, the tempo, PLAY / STOP / REC
 *   24..135   the 16 steps around the cursor as a piano roll (a bar per note: its width the gate, its brightness
 *             the velocity), the cursor framed in red, the playhead blue, step numbers under every beat
 *   136..187  a line (what the step holds, or a message), then up to 64 steps as small cells (the roll's 16 lit)
 *   188..239  the four knobs as label, value and a bar */
/* the tracks' colours, everywhere in the sequencer (the user: "not always clear which track you are in"):
 * C_TRKC above; ui_trk is the track drawn */
static uint32_t ui_trk;
#define C_TRK (C_TRKC[ui_trk % 4u])

static void ui_seq_top(uint32_t t, const char *view, const char *mid, const char *right, uint16_t rc, uint32_t on)
{
    uint32_t i;
    cv_begin(240, 24, C_PANEL);
    for (i = 0; i < 4u; i++) {                  /* the four tracks: the one shown filled, the others a frame (dim: stopped) */
        char tl[2] = {(char)('A' + i), 0};
        int32_t x = 3 + (int32_t)i * 15;
        uint16_t c = C_TRKC[i];
        if (i == t) { cv_rect(x, 3, 13, 17, c); cv_text(x + 7 - text_w(&FONT_S, tl) / 2, 3, &FONT_S, tl, C_PANEL); }
        else {
            uint16_t d = on >> i & 1u ? blend565(C_PANEL, c, 170) : C_KNOB_HI;
            cv_rect(x, 3, 13, 1, d); cv_rect(x, 19, 13, 1, d); cv_rect(x, 3, 1, 17, d); cv_rect(x + 12, 3, 1, 17, d);
            cv_text(x + 7 - text_w(&FONT_S, tl) / 2, 3, &FONT_S, tl, d);
        }
    }
    cv_text(66, 3, &FONT_S, view, C_TRK);
    cv_text(70 + text_w(&FONT_S, view), 3, &FONT_S, mid, C_CREAM);
    cv_text(236 - text_w(&FONT_S, right), 3, &FONT_S, right, rc);
    cv_rect(0, 23, 240, 1, C_RULE);
    cv_blit(0, 0);
}

static uint16_t seq_note_c(const step_t *st)    /* a note's colour: its velocity, dim by chance, grey when off */
{
    if (st->ratch & STEP_OFF) return C_KNOB_HI;
    return blend565(st->chance < 100u ? C_RULE : blend565(C_PANEL, C_TRK, 110), st->chance < 100u ? blend565(C_PANEL, C_TRK, 150) : C_TRK, (uint32_t)st->vel * 2u);
}

static void ui_seq_roll(uint32_t t, uint32_t w0, int32_t cursor, int32_t playhead)
{
    static const int32_t TOP = 4, AH = 88;      /* the notes' area */
    uint32_t len = pat.trk[t].len, i, k;
    int32_t lo = 127, hi = 0;
    cv_begin(240, 112, C_SCOPE_BG);
    cv_rect(0, 0, 240, 1, C_TRK);               /* (the track's colour round the roll) */
    for (i = 0; i < 16u && w0 + i < len; i++) {   /* the pitch range: the window's notes, at least an octave */
        const step_t *st = seq_step(t, w0 + i);
        for (k = 0; k < SEQ_CHORD && st->note[k]; k++) {
            if (st->note[k] < lo) lo = st->note[k];
            if (st->note[k] > hi) hi = st->note[k];
        }
    }
    if (hi < lo) { lo = 54; hi = 66; }
    if (hi - lo < 12) { lo -= (12 - (hi - lo)) / 2; hi = lo + 12; }
    for (i = 0; i < 16u; i++) {
        uint32_t n = w0 + i;
        int32_t x = (int32_t)i * 15;
        const step_t *st;
        if (n >= len) { cv_rect(x + 1, TOP, 13, AH, C_PANEL); continue; }
        st = seq_step(t, n);
        cv_rect(x + 1, TOP, 13, AH, playhead >= 0 && n == (uint32_t)playhead ? STRIPE[0]
                                    : cursor >= 0 && n == (uint32_t)cursor ? C_RULE : n % 4u ? C_KNOB : RGB(44, 52, 68));
        if (n % 4u == 0u) {                     /* the beats: a tick and the step's number */
            char s[4];
            uint32_t v = n + 1u, j = 0;
            if (v >= 100u) s[j++] = (char)('0' + v / 100u);
            if (v >= 10u) s[j++] = (char)('0' + v / 10u % 10u);
            s[j++] = (char)('0' + v % 10u);
            s[j] = 0;
            cv_rect(x + 1, TOP, 13, 1, C_KNOB_HI);
            cv_text(x + 2, TOP + AH + 3, &FONT_S, s, cursor >= 0 && n == (uint32_t)cursor ? C_CREAM : C_DIMT);
        }
        if (!st->note[0]) cv_rect(x + 5, TOP + AH / 2, 5, 2, C_KNOB_HI);
        else {
            uint16_t c = seq_note_c(st);
            int32_t w = st->gate >= GATE_TIE ? 15 : clampi(st->gate * 11 / 120, 3, 11);
            for (k = 0; k < SEQ_CHORD && st->note[k]; k++) {
                int32_t y = TOP + 2 + (hi - st->note[k]) * (AH - 8) / (hi - lo);
                cv_rect(x + 2, y, i == 15u && w > 11 ? 12 : w, 4, c);   /* a tie runs on into the next step */
            }
            for (k = 0; k < (st->ratch & 3u); k++) cv_rect(x + 3 + (int32_t)k * 3, TOP + AH - 4, 2, 2, C_AMBER);
        }
        if (cursor >= 0 && n == (uint32_t)cursor) {   /* the cursor: a red frame */
            cv_rect(x, TOP - 2, 15, 2, C_RED); cv_rect(x, TOP + AH, 15, 2, C_RED);
            cv_rect(x, TOP - 2, 2, AH + 4, C_RED); cv_rect(x + 13, TOP - 2, 2, AH + 4, C_RED);
        }
    }
    cv_blit(0, 24);
}

static void ui_seq_info(uint32_t t, const char *line, uint16_t lc, const char *right, uint32_t w0, int32_t cursor, int32_t playhead)
{
    uint32_t len = pat.trk[t].len, win = w0 / 64u * 64u, i;
    cv_begin(240, 52, C_PANEL);
    cv_text(4, 0, &FONT_S, line, lc);
    if (right) cv_text(236 - text_w(&FONT_S, right), 0, &FONT_S, right, right[0] == 'P' ? C_CREAM : C_DIMT);   /* (PLAYS n: bright) */
    for (i = 0; i < 64u; i++) {                 /* the overview: four rows of 16 */
        uint32_t n = win + i;
        int32_t x = (int32_t)(i % 16u) * 15 + 1, y = 20 + (int32_t)(i / 16u) * 8;
        const step_t *st;
        uint16_t c;
        if (n >= len) break;
        st = seq_step(t, n);
        if (cursor >= 0 && n == (uint32_t)cursor) c = C_RED;
        else if (playhead >= 0 && n == (uint32_t)playhead) c = STRIPE[2];
        else if (st->note[0]) c = seq_note_c(st);
        else c = n / 16u == w0 / 16u ? C_KNOB_HI : C_KNOB;
        cv_rect(x, y, 13, 6, c);
    }
    cv_blit(0, 136);
}

static void ui_seq_knobs(const knob_view_t *k, uint32_t y)   /* (y: 188 in the sequencer, 52 on the mixer's page) */
{
    int32_t i;
    cv_begin(240, 52, C_PANEL);
    cv_rect(0, 0, 240, 1, C_RULE);
    for (i = 0; i < 4; i++) {
        int32_t cx = 30 + 60 * i, f;
        if (!k[i].present) continue;
        cv_text(cx - text_w(&FONT_S, k[i].label) / 2, 3, &FONT_S, k[i].label, C_DIMT);
        cv_text(cx - text_w(&FONT_S, k[i].value) / 2, 19, &FONT_S, k[i].value, C_CREAM);
        cv_rect(cx - 22, 42, 44, 3, C_KNOB);
        if (k[i].max > 0) {
            f = 44 * clampi(k[i].v, 0, k[i].max) / k[i].max;
            if (k[i].bip) { if (f >= 22) cv_rect(cx, 42, f - 22, 3, C_TRK); else cv_rect(cx - 22 + f, 42, 22 - f, 3, C_TRK); }
            else cv_rect(cx - 22, 42, f, 3, C_TRK);
        }
    }
    cv_blit(0, y);
}

/* TRACKS (as SLOOP's): A-D one under the other, 36 px each from y 24, the chosen one lit in its colour. A row: the
 * letter in a tile, the sound (number and name), its state on the right (PLAY, STOP, NEXT: starts on the bar, ENDS:
 * stops on the bar, MUTE), the 16 steps of the page that plays (stopped: the cursor's), the playhead under its step */
static void ui_seq_track_row(uint32_t t, uint32_t sel, const char *title, uint16_t tc, const char *status, uint16_t sc,
                             uint32_t w0, int32_t playhead)
{
    uint32_t len = pat.trk[t].len, i;
    uint16_t c = C_TRKC[t % 4u], dim = blend565(C_PANEL, c, 110);
    char tl[2] = {(char)('A' + t), 0};
    cv_begin(240, 36, sel ? C_KNOB : C_PANEL);
    if (sel) cv_rect(0, 0, 3, 36, c);
    if (sel) { cv_rect(7, 7, 22, 22, c); cv_text(18 - text_w(&FONT_S, tl) / 2, 10, &FONT_S, tl, C_PANEL); }
    else {
        cv_rect(7, 7, 22, 1, dim); cv_rect(7, 28, 22, 1, dim); cv_rect(7, 7, 1, 22, dim); cv_rect(28, 7, 1, 22, dim);
        cv_text(18 - text_w(&FONT_S, tl) / 2, 10, &FONT_S, tl, dim);
    }
    cv_text(36, 2, &FONT_S, title, sel ? tc : blend565(C_PANEL, tc, 170));
    if (status[0]) cv_text(236 - text_w(&FONT_S, status), 2, &FONT_S, status, sc);
    for (i = 0; i < 16u; i++) {
        uint32_t n = w0 + i;
        int32_t x = 36 + (int32_t)i * 12 + (i > 7u ? 2 : 0);
        uint16_t cc;
        if (n >= len) { cv_rect(x, 21, 10, 9, sel ? C_PANEL : C_KNOB); continue; }
        if (seq_step(t, n)->note[0] && !(seq_step(t, n)->ratch & STEP_OFF)) cc = sel ? c : dim;
        else cc = n % 4u ? (sel ? C_PANEL : C_KNOB) : C_KNOB_HI;
        cv_rect(x, 21, 10, 9, cc);
        if (playhead >= 0 && n == (uint32_t)playhead) cv_rect(x, 31, 10, 2, C_CREAM);
    }
    if (len > 16u) {                            /* the whole track under it: a piece per bar, filled up to where it plays */
        uint32_t bars = (len + 15u) / 16u, k, pg = playhead >= 0 ? (uint32_t)playhead / 16u : 0xFFFFu;
        for (k = 0; k < bars; k++) {
            int32_t x0 = 36 + (int32_t)(k * 194u / bars), x1 = 36 + (int32_t)((k + 1u) * 194u / bars) - 2, w = x1 - x0;
            uint32_t in = len - k * 16u < 16u ? len - k * 16u : 16u;
            cv_rect(x0, 33, w, 1, sel ? C_PANEL : C_KNOB);
            if (k < pg) cv_rect(x0, 33, w, 1, dim);
            else if (k == pg) cv_rect(x0, 33, (int32_t)(((uint32_t)playhead - k * 16u + 1u) * (uint32_t)w / in), 1, C_CREAM);
        }
    }
    cv_rect(0, 35, 240, 1, C_RULE);
    cv_blit(0, 24 + (int32_t)t * 36);
}

/* the mixer page's strip (instead of the scope and the voice lights): per track a column with its letter, its level
 * as a bar, its state (PLAY, STOP, NEXT, ENDS), MUTE and SOLO lit; the chosen track framed */
static void ui_mix_strip(const uint8_t *lvl, uint32_t mute, uint32_t solo, const uint32_t *state, uint32_t sel, uint32_t blink,
                         const uint8_t *meter)   /* (VIBE) meter: what each track plays now, 0..44 px */
{
    static const char *const ST[5] = {"STOP", "PLAY", "NEXT", "ENDS", "OFF"};
    uint32_t t;
    cv_begin(240, 94, C_PANEL);
    for (t = 0; t < 4u; t++) {
        int32_t x = (int32_t)t * 60 + 3, h = (int32_t)lvl[t] * 44 / 127;
        uint16_t c = C_TRKC[t], dim = blend565(C_PANEL, c, 90);
        char tl[2] = {(char)('A' + t), 0};
        const char *st = ST[state[t] > 4u ? 4u : state[t]];   /* (4: no length, off) */
        uint16_t stc = state[t] == 1u ? C_GREEN : state[t] == 2u || state[t] == 3u ? (blink ? C_AMBER : C_DIMT) : C_DIMT;
        if (t == sel) { cv_rect(x - 2, 0, 58, 1, c); cv_rect(x - 2, 93, 58, 1, c); cv_rect(x - 2, 0, 1, 94, c); cv_rect(x + 55, 0, 1, 94, c); }
        cv_rect(x + 2, 4, 18, 18, c);
        cv_text(x + 11 - text_w(&FONT_S, tl) / 2, 5, &FONT_S, tl, C_PANEL);
        cv_rect(x + 26, 4, 8, 44, C_KNOB);                    /* the level */
        cv_rect(x + 26, 48 - h, 8, h, mute >> t & 1u || (solo && !(solo >> t & 1u)) ? C_KNOB_HI : c);
        cv_rect(x + 2, 28, 18, 20, dim);
        {   /* (VIBE) the meter beside the level: green, from -6 dB amber, near full red */
            int32_t mh = meter[t] > 44u ? 44 : (int32_t)meter[t], j;
            cv_rect(x + 37, 4, 6, 44, C_KNOB);
            for (j = 0; j < mh; j += 2) cv_rect(x + 37, 46 - j, 6, 1, j >= 40 ? C_RED : j >= 31 ? RGB(255, 200, 40) : C_GREEN);
        }
        cv_text(x + 2, 52, &FONT_S, st, stc);
        cv_rect(x + 2, 72, 24, 18, mute >> t & 1u ? C_RED : C_KNOB);
        cv_text(x + 14 - text_w(&FONT_S, "M") / 2, 73, &FONT_S, "M", mute >> t & 1u ? C_PANEL : C_DIMT);
        cv_rect(x + 30, 72, 24, 18, solo >> t & 1u ? RGB(255, 210, 60) : C_KNOB);
        cv_text(x + 42 - text_w(&FONT_S, "S") / 2, 73, &FONT_S, "S", solo >> t & 1u ? C_PANEL : C_DIMT);
    }
    cv_blit(0, 104);
}

static void ui_seq_tline(const char *l, uint16_t c)   /* TRACKS: the line under the four rows */
{
    cv_begin(240, 20, C_PANEL);
    cv_text((240 - text_w(&FONT_S, l)) / 2, 2, &FONT_S, l, c);
    cv_blit(0, 168);
}

/* MEMORY: eight tiles as two columns of four (selected: framed in red; the one loaded: a blue bar, '*' when it has
 * unsaved changes). base: the first tile's number - 1 (the slots 1-8, or SOUND's programs eight at a time) */
static void ui_seq_slots(const char *const *txt, uint32_t used, uint32_t sel, uint32_t now, uint32_t now_edited, uint32_t base)
{
    uint32_t i;
    cv_begin(240, 112, C_PANEL);
    for (i = 0; i < 8u; i++) {
        int32_t x = (int32_t)(i % 2u) * 120 + 2, y = (int32_t)(i / 2u) * 28 + 2;
        uint32_t v = base + i + 1u;
        char num[4], *q = num;
        if (v >= 10u) *q++ = (char)('0' + v / 10u);
        *q++ = (char)('0' + v % 10u);
        if (i == now && now_edited) *q++ = '*';
        *q = 0;
        cv_rect(x, y, 116, 24, i == sel ? C_RULE : C_KNOB);
        if (i == now) cv_rect(x, y, 4, 24, STRIPE[1]);
        cv_text(x + 10, y + 4, &FONT_S, num, i == now ? C_AMBER : C_CREAM);
        cv_text(x + 34, y + 4, &FONT_S, txt[i], used >> i & 1u ? C_CREAM : C_DIMT);
        if (i == sel) {
            cv_rect(x - 2, y - 2, 120, 2, C_RED); cv_rect(x - 2, y + 24, 120, 2, C_RED);
            cv_rect(x - 2, y - 2, 2, 28, C_RED); cv_rect(x + 116, y - 2, 2, 28, C_RED);
        }
    }
    cv_blit(0, 24);
}

/* MEMORY's lines: the message, the actions as tabs (the chosen one lit), the hint */
static void ui_mem_lines(const char *l1, uint16_t c1, const char *const *act, uint32_t nact, uint32_t chosen, uint32_t asking, const char *l3)
{
    uint32_t i, w = 240u / nact;
    cv_begin(240, 52, C_PANEL);
    cv_text(4, 0, &FONT_S, l1, c1);
    for (i = 0; i < nact; i++) {
        int32_t x = (int32_t)(i * w);
        uint16_t bg = i == chosen ? (asking ? C_RED : C_AMBER) : C_KNOB;
        cv_rect(x + 1, 17, (int32_t)w - 2, 16, bg);
        cv_text(x + ((int32_t)w - text_w(&FONT_S, act[i])) / 2, 18, &FONT_S, act[i], i == chosen ? C_PANEL : C_DIMT);
    }
    cv_text(4, 36, &FONT_S, l3, C_DIMT);
    cv_blit(0, 136);
}

static void ui_seq_lines(const char *l1, uint16_t c1, const char *l2, const char *l3)
{
    cv_begin(240, 52, C_PANEL);
    cv_text(4, 0, &FONT_S, l1, c1);
    cv_text(4, 18, &FONT_S, l2, C_CREAM);
    cv_text(4, 34, &FONT_S, l3, C_DIMT);
    cv_blit(0, 136);
}

