/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Rodrigo Albano
 * Rick Wright 0.4 - the band under the four cards as graphs of the sound's ACTUAL values (rows 188..219, 240 x 32):
 * the envelope with its real times and sustain, the filter's response at its cutoff and resonance, the LFO's wave at
 * its rate, the glide, the oscillators' sum, the strings' registers and ensemble, the drive's transfer curve, the
 * echo's repeats and the reverb's decay. Small, and drawn from the same tables and formulas the engine uses
 * (rw_poly.h, rw_dsp.h, rw_fx.h, rw_strings.h, rw_lead.h):
 *
 *   envelope    RC segments as rw_env_run's (the attack aims at 1 3/8 and stops at 1). A segment's width is
 *               1 + k log2(1 + t / 8 ms) pixels: 1 ms and 10 s both fit, a doubling of the time is the same step
 *               everywhere. The plateau is the key held (its length is fixed), the dotted line the key let go
 *   filter      10 log |H|^2 over 20 Hz .. 20 kHz (ten octaves across the panel), +24 .. -36 dB (the dotted line is
 *               0 dB). The two-pole state-variable filter with the damping the engine computes (reso_k), the ladder
 *               with its feedback and its input gain (lad_k, 1 + k/2), the SEM's morph, the strings' two-pole tone
 *   LFO         lfo_shape's waves at the knob's rate over a window of 8 s .. 125 ms chosen so that at most four cycles
 *               show (the window's length is written beside it); DELAY fades it in
 *   glide       the pitch from one note to the next: an RC curve as wide as the knob's time on the envelope's time scale
 *   transfer    output against input, -1 .. +1 each way, through the same tanh table with the engine's gain; the
 *               dotted diagonal is "no change"
 *   echo        the dry hit and the repeats over two seconds: where they fall (the note value at the tempo, at most
 *               743 ms as the line), each FEEDBACK x the one before
 *   reverb      the tail over four seconds, linear: the decay of the tank's loop (four passes of rev_decay per
 *               0.725 s), and under it the same at 4 kHz with DAMPING's one-pole twice per loop
 *   chorus      the delay's sweep over two seconds: the triangle at RATE, DEPTH high
 *
 * All of it is the main loop's (rw_pages.h): integers, a few hundred log2 / 2^x per strip, nothing in the
 * audio interrupt. The strip is sent only when a value it shows changed (rw_curves_key), at most 20 times a second:
 * 7,680 pixels = 10.2 ms of SPI each. */
static int32_t cu_yb = 30, cu_h = 28;          /* the row of "0" inside the picture and the rows of height above it: the band's
                                                 * (0.8: an edit page draws the same curves larger, rw_pages.h) */
#define CU_YB cu_yb
#define CU_H cu_h

static int32_t cu_x, cu_y, cu_n;
static void cu_start(void) { cu_n = 0; }
static void cu_to(int32_t x, int32_t y, uint16_t c)
{
    y = clampi(y, 0, CU_YB + 1);
    if (cu_n) cv_line(cu_x, cu_y, x, y, c);
    else cv_pset(x, y, c);
    cu_x = x; cu_y = y; cu_n = 1;
}
static void cu_floor(int32_t x, int32_t w) { cv_rect(x, CU_YB + 1, w, 1, RW_RULE); }
static void cu_dots_h(int32_t x, int32_t w, int32_t y, uint16_t c)
{
    int32_t i;
    for (i = 0; i < w; i += 3) cv_pset(x + i, y, c);
}
static void cu_dots_v(int32_t x, int32_t y0, int32_t y1, uint16_t c)
{
    for (; y0 <= y1; y0 += 3) cv_pset(x, y0, c);
}
static uint32_t cu_rnd(uint32_t i)              /* a fixed "random" 16 bits per index (the S&H and noise pictures) */
{
    i = (i ^ 61u) ^ (i >> 16); i *= 9u; i ^= i >> 4; i *= 0x27d4eb2du;
    return (i ^ (i >> 15)) & 0xFFFFu;
}
static int32_t cu_sin(int32_t deg)              /* 256 sin(deg), rw_tables.h's cosine in 5 degree steps, the steps joined */
{
    int32_t a, f, y0, y1;
    deg = ((deg % 360) + 360 + 270) % 360;
    a = deg / 5; f = deg % 5;
    y0 = RW_COS[a % 72]; y1 = RW_COS[(a + 1) % 72];
    return y0 + (y1 - y0) * f / 5;
}

/* ---- the envelope */
static const uint16_t CU_RISE[9] = {0, 56, 102, 141, 173, 200, 222, 241, 256};   /* 1.3 (1 - e^-1.47u) */
static const uint16_t CU_FALL[9] = {0, 84, 142, 182, 209, 228, 241, 250, 256};   /* 1 - e^-3u, ending at 1 */
static int32_t cu_tw(uint32_t t_x10, int32_t k_q8)   /* a time's width: 1 + k log2(1 + t / 8 ms) pixels */
{
    return 1 + (int32_t)(((int64_t)(rw_log2(80u + t_x10) - rw_log2(80u)) * k_q8) >> 24);
}
static int32_t cu_seg(int32_t x, int32_t w, int32_t from, int32_t to, const uint16_t *shape, uint16_t c)
{
    int32_t i;
    for (i = 1; i <= 8; i++) cu_to(x + w * i / 8, CU_YB - (from + (to - from) * (int32_t)shape[i] / 256), c);
    return x + w;
}
/* adsr 1: attack, decay to the sustain, the key held, release. 0 (the strings' keys): attack, held, release */
static void cu_env(int32_t x, int32_t w, const uint8_t *pv, uint32_t a, uint32_t d, uint32_t s, uint32_t r, int32_t adsr, uint16_t c)
{
    int32_t hold = w / 6, n = adsr ? 3 : 2, k = (w - hold - 4) * 512 / (n * 21);   /* (10 s is 10.3 doublings of 8 ms) */
    int32_t sl = adsr ? (int32_t)(sp_in(pv, s, 200) * (uint32_t)CU_H / 200u) : CU_H;
    cu_floor(x, w);
    cu_start(); cu_to(x, CU_YB, c);
    x = cu_seg(x, cu_tw(RW_TIME_MS10[sp_in(pv, a, 200)], k), 0, CU_H, CU_RISE, c);
    if (adsr) x = cu_seg(x, cu_tw(RW_TIME_MS10[sp_in(pv, d, 200)], k), CU_H, sl, CU_FALL, c);
    x += hold; cu_to(x, CU_YB - sl, c);
    cu_dots_v(x, CU_YB - CU_H, CU_YB, RW_RULE);
    cu_n = 0; cu_to(x, CU_YB - sl, c);
    cu_seg(x, cu_tw(RW_TIME_MS10[sp_in(pv, r, 200)], k), sl, 0, CU_FALL, c);
}

/* ---- the filter */
static int32_t cu_ladd(int32_t a, int32_t b)    /* log2(2^a + 2^b), Q16 */
{
    int32_t hi = a > b ? a : b, d = a > b ? a - b : b - a;
    if (d >= (14 << 16)) return hi;
    return hi + rw_log2(16384u + (uint32_t)rw_exp2(-d)) - (14 << 16);
}
static int32_t cu_log2_64(uint64_t x)           /* log2(x), Q16 */
{
    int32_t sh = 0;
    while (x >> 31) { x >>= 1; sh++; }
    return rw_log2(x ? (uint32_t)x : 1u) + (sh << 16);
}
enum { CU_SVF, CU_LADDER };
/* log2 |H|^2 (Q16) at u = log2(f / fc) (Q16). The two-pole: k_q12 = 1/Q as the engine's reso_k (2.0 = no resonance),
 * type the patch's, morph the SEM's 0..127. The ladder: k_q12 = lad_k, Q10 (4.0 self-oscillates) */
static int32_t cu_h2(int32_t u, int32_t model, int32_t k, uint32_t type, int32_t morph)
{
    int32_t lw2, w2, d1, la, lb, lden;
    u = clampi(u, -(6 << 16), 6 << 16);
    lw2 = 2 * u;
    w2 = rw_exp2(lw2);                         /* (f / fc)^2, Q14 */
    d1 = w2 > 16384 ? w2 - 16384 : 16384 - w2;
    la = 2 * (rw_log2(d1 ? (uint32_t)d1 : 1u) - (14 << 16));   /* (1 - w^2)^2 */
    if (model == CU_LADDER) {                   /* (1 + k/2)^2 / |(1 + jw)^4 + k|^2 */
        int64_t w4 = ((int64_t)w2 * w2) >> 14, re = 16384 - 6 * (int64_t)w2 + w4 + (int64_t)k * 16;
        int32_t lre = 2 * (cu_log2_64((uint64_t)(re < 0 ? -re : re)) - (14 << 16)), lim = (4 << 16) + lw2 + la;
        return 2 * (rw_log2(1024u + (uint32_t)k / 2u) - (10 << 16)) - cu_ladd(lre, lim);
    }
    if (k < 40) k = 40;                         /* (self-oscillation: a peak of 40 dB is tall enough) */
    lb = 2 * (rw_log2((uint32_t)k) - (12 << 16)) + lw2;   /* (k w)^2 */
    lden = cu_ladd(la, lb);
    switch (type) {
    case FK_HIGH: return 2 * lw2 - lden;
    case FK_BAND: return lw2 - lden;
    case FK_NOTCH: return la - lden;
    case FK_BLEND: {                               /* lp + (hp - lp) m: |(1 - m) - m w^2|^2 */
        int32_t m = morph + (morph >> 6);       /* 0 .. 128 */
        int64_t n = (int64_t)(128 - m) * 16384 - (int64_t)m * w2;
        if (n < 0) n = -n;
        n >>= 7;
        return 2 * (cu_log2_64((uint64_t)(n ? n : 1)) - (14 << 16)) - lden;
    }
    default: return -lden;
    }
}
static void cu_filter(int32_t x, int32_t w, uint32_t cut, int32_t model, int32_t k, uint32_t type, int32_t morph, uint16_t c)
{
    int32_t fc = rw_log2(RW_CUT_HZ[cut > 254u ? 254u : cut]) - rw_log2(20u), i, y0 = CU_YB - 36 * CU_H / 60;
    cu_floor(x, w);
    cu_dots_h(x, w, y0, RW_RULE);
    cu_start();
    for (i = 0; i < w; i += 2) {
        int32_t l = cu_h2(i * (10 << 16) / w - fc, model, k, type, morph);
        int32_t db = (int32_t)(((int64_t)l * 197283) >> 32);   /* 3.0103 dB per doubling of the power */
        cu_to(x + i, CU_YB - (clampi(db, -40, 26) + 36) * CU_H / 60, c);
    }
}
/* the sound's filter as the engine sets it up (part_block): the lead's is always the ladder */
static void cu_patch_filter(int32_t x, int32_t w, const uint8_t *pv, uint32_t eng, uint16_t c)
{
    int32_t fb = (int32_t)sp_in(pv, SP_RESO, 200) * 21, rk = 8192 - 2 * fb;   /* (as part_prepare) */
    uint32_t ft = eng == EG_LEAD ? (uint32_t)FK_LADDER : pv[SP_FILTER] % NFILTER;
    if (eng == EG_STRINGS) cu_filter(x, w, pv[SP_CUTOFF], CU_SVF, 8192, FK_LOW, 0, c);   /* two one-poles: no resonance */
    else if (ft == FK_LADDER) cu_filter(x, w, pv[SP_CUTOFF], CU_LADDER, fb, ft, 0, c);
    else cu_filter(x, w, pv[SP_CUTOFF], CU_SVF, rk, ft, (int32_t)sp_in(pv, SP_BLEND, 100) * 127 / 100, c);
}

/* ---- the LFO */
static int32_t cu_lfo_val(uint32_t shape, uint32_t n, uint32_t ph)   /* cycle n, phase ph (Q16): -32768 .. 32767 */
{
    int32_t p, a, b;
    switch (shape) {
    case LS_TRI: p = (int32_t)((ph + 0x4000u) & 0xFFFFu) * 2; return p < 65536 ? p - 32768 : 98303 - p;
    case LS_DOWN: return 32767 - (int32_t)ph;
    case LS_UP: return (int32_t)ph - 32768;
    case LS_SQUARE: return ph < 0x8000u ? 32767 : -32767;
    case LS_STEPS: return (int32_t)cu_rnd(n) - 32768;
    default: a = (int32_t)cu_rnd(n) - 32768; b = (int32_t)cu_rnd(n + 1u) - 32768; return a + (((b - a) * (int32_t)(ph >> 4)) >> 12);
    }
}
static uint32_t cu_window(uint32_t hz_x100)     /* ms: the longest of 8 s .. 125 ms that shows at most four cycles */
{
    uint32_t win = 8000u;
    while (win > 125u && win * hz_x100 > 400000u) win >>= 1;
    return win;
}
/* amp 0..127: the height; fade_ms: the LFO's DELAY (0 none) */
static void cu_lfo(int32_t x, int32_t w, uint32_t shape, uint32_t hz_x100, uint32_t win, uint32_t fade_ms, uint32_t amp, uint16_t c)
{
    uint32_t step = (win * hz_x100 * 671u >> 10) / (uint32_t)w, cyc = 0;   /* cycles per pixel, Q16 */
    int32_t i, mid = CU_YB - CU_H / 2, prev = 0;
    cu_dots_h(x, w, mid, RW_RULE);
    cu_start();
    for (i = 0; i < w; i++, cyc += step) {
        int32_t v = cu_lfo_val(shape, cyc >> 16, cyc & 0xFFFFu), a = (int32_t)amp, y;
        if (fade_ms) { uint32_t t = (uint32_t)i * win / (uint32_t)w; if (t < fade_ms) a = (int32_t)(amp * t / fade_ms); }
        y = mid - ((v >> 8) * a * (CU_H / 2)) / (127 * 128);
        if (i && (shape == LS_SQUARE || shape == LS_STEPS || shape == LS_DOWN || shape == LS_UP) && y != prev) cu_to(x + i, prev, c);   /* (an edge stands upright) */
        cu_to(x + i, y, c);
        prev = y;
    }
}
static void cu_window_label(int32_t xr, uint32_t win)   /* "2S", "500MS", right-aligned at xr */
{
    char s[8];
    s[0] = 0;
    if (win >= 1000u) { fmt_u(s, win / 1000u); scat(s, "S"); }
    else { fmt_u(s, win); scat(s, "MS"); }
    cv_text(xr - text_w(&FONT_S, s), 8, &FONT_S, s, RW_MUTED);
}

/* ---- the glide: from one note to the next */
static void cu_glide(int32_t x, int32_t w, uint32_t v, uint16_t c)
{
    int32_t lo = 6, hi = 22, k = (w - 14) * 512 / 21;
    cu_dots_h(x, w, CU_YB - lo, RW_RULE);
    cu_dots_h(x, w, CU_YB - hi, RW_RULE);
    cu_start(); cu_to(x, CU_YB - lo, c); cu_to(x + 6, CU_YB - lo, c);
    if (!v) cu_to(x + 6, CU_YB - hi, c);        /* off: the step */
    else cu_seg(x + 6, cu_tw(RW_GLIDE_MS[v > 100u ? 100u : v] * 10u, k), lo, hi, CU_FALL, c);
    cu_to(x + w - 1, CU_YB - hi, c);
}

/* ---- a transfer curve: output against input, both -1 .. +1 */
enum { CU_X_VOICE, CU_X_OVERDRIVE, CU_X_DIST, CU_X_FUZZ, CU_X_CRUSH };
static int32_t cu_xfer_y(int32_t kind, int32_t in, int32_t gain_q8)   /* in, out: Q15 */
{
    int32_t x = (in * gain_q8) >> 8;
    if (kind == CU_X_VOICE) return rw_into_filter(x);   /* rw_dsp.h: the voice's mixer into its filter */
    return rw_drive_curve(kind == CU_X_DIST ? DV_DIST : kind == CU_X_FUZZ ? DV_FUZZ : kind == CU_X_CRUSH ? DV_CRUSH : DV_OVERDRIVE, x);   /* rw_fx.h */
}
static void cu_xfer(int32_t x, int32_t w, int32_t kind, int32_t gain_q8, uint16_t c)
{
    int32_t i, mid = CU_YB - CU_H / 2, h = CU_H / 2;
    cu_dots_h(x, w, mid, RW_RULE);
    cu_dots_v(x + w / 2, CU_YB - CU_H, CU_YB, RW_RULE);
    for (i = 0; i < w; i += 3) cv_pset(x + i, mid + h - i * 2 * h / (w - 1), RW_MUTED);   /* no change */
    cu_start();
    for (i = 0; i < w; i++) {
        int32_t in = (i * 2 - (w - 1)) * 32768 / (w - 1);
        cu_to(x + i, mid - (cu_xfer_y(kind, in, gain_q8) * h) / 32768, c);
    }
}

/* ---- the oscillators */
static int32_t cu_osc(uint32_t wave, uint32_t pw, uint32_t ph)   /* phase Q16: -256 .. 256 (both waves: twice that) */
{
    int32_t y = 0;
    ph &= 0xFFFFu;
    if (wave & SH_SAW) y += 256 - (int32_t)(ph >> 7);
    if (wave & SH_PULSE) y += ph < pw * 655u ? 256 : -256;   /* (pw: percent) */
    return y;
}
/* which: 1 OSC 1, 2 OSC 2, 3 the mixer's sum (with the noise; the lead's OSC 3 an octave below). Two cycles of OSC 1 */
static void cu_wave(int32_t x, int32_t w, const uint8_t *pv, uint32_t eng, uint32_t which, uint16_t c)
{
    int32_t i, mid = CU_YB - CU_H / 2, l1 = RW_LEVEL[sp_in(pv, SP_A_LEVEL, 100)] >> 3, l2 = RW_LEVEL[sp_in(pv, SP_B_LEVEL, 100)] >> 3;   /* 0 .. 126 */
    int32_t ln = RW_LEVEL[sp_in(pv, SP_NOISE, 100)] >> 3, l3 = eng == EG_LEAD ? RW_LEVEL[sp_in(pv, SP_E1, 100)] >> 3 : 0, prev = 0;
    uint32_t ratio = (uint32_t)rw_exp2(((int32_t)pv[SP_B_PITCH] - 24) * 65536 / 12);   /* OSC 2 against OSC 1, Q14 */
    cu_dots_h(x, w, mid, RW_RULE);
    cu_start();
    for (i = 0; i < w; i++) {
        uint32_t ph = (uint32_t)i * 131072u / (uint32_t)w;
        int32_t s = 0, y;
        if (which & 1u) s += cu_osc(pv[SP_A_SHAPE], pv[SP_A_WIDTH], ph) * (which == 3u ? l1 : 126);
        if (which & 2u) s += cu_osc(pv[SP_B_SHAPE], pv[SP_B_WIDTH], (uint32_t)(((uint64_t)ph * ratio) >> 14)) * (which == 3u ? l2 : 126);
        if (which == 3u) {
            if (l3) s += cu_osc(pv[SP_A_SHAPE], pv[SP_A_WIDTH], ph >> 1) * l3;
            if (ln) s += (((int32_t)cu_rnd((uint32_t)i) - 32768) >> 7) * ln;
            s = s * 2 / 5;                      /* (two oscillators at full level fill the height) */
        }
        y = mid - clampi((s * (CU_H / 2)) / (256 * 126), -CU_H / 2, CU_H / 2);
        if (i && (y > prev + 4 || y < prev - 4)) cu_to(x + i, prev, c);   /* (an edge stands upright) */
        cu_to(x + i, y, c);
        prev = y;
    }
}
/* two oscillators a little apart: their sum's level over two seconds at A 440 (FINE = +-50 cents) */
static void cu_beat_c(int32_t x, int32_t w, int32_t cents, int32_t two, uint16_t c)
{
    int32_t i, hz_x100 = (cents < 0 ? -cents : cents) * 254 / 10;   /* 440 (2^(c / 1200) - 1) ~ 0.254 c */
    cu_floor(x, w);
    cu_start();
    for (i = 0; i < w; i++) {
        int32_t deg = two ? i * 2 * hz_x100 * 180 / (100 * w) : 0, a = cu_sin(deg + 90);
        cu_to(x + i, CU_YB - 3 - ((a < 0 ? -a : a) * (CU_H - 3)) / 256, c);
    }
}
static void cu_beat(int32_t x, int32_t w, const uint8_t *pv, uint16_t c)
{
    cu_beat_c(x, w, ((int32_t)pv[SP_B_FINE] - 128) * 100 / 256, pv[SP_B_SHAPE] != SH_OFF && pv[SP_B_LEVEL] && pv[SP_A_LEVEL], c);
}
/* the unison's voices: where each stands around the note */
static void cu_unison(int32_t x, int32_t w, const uint8_t *pv, uint16_t c)
{
    int32_t n = pv[SP_PLAY] == PM_STACK ? clampi(pv[SP_STACK], 1, 8) : pv[SP_PLAY] == PM_PAIR ? 2 : 1, det = (int32_t)sp_in(pv, SP_DETUNE, 252), j;
    cu_floor(x, w);
    cv_pset(x + w / 2, CU_YB + 1, RW_MUTED);
    for (j = 0; j < n; j++) {
        int32_t off = n > 1 ? (2 * j - (n - 1)) * det * (w / 2 - 2) / ((n - 1) * 252) : 0;
        cv_rect(x + w / 2 + off, CU_YB - CU_H + 4, 1, CU_H - 4, c);
    }
}

/* ---- the strings: the two registers' sum (two cycles of the 8'), the ensemble's three taps over two seconds */
static void cu_registers(int32_t x, int32_t w, const uint8_t *pv, uint16_t c)
{
    int32_t i, mid = CU_YB - CU_H / 2, l8 = RW_LEVEL[sp_in(pv, SP_E1, 100)] >> 3, l4 = RW_LEVEL[sp_in(pv, SP_E2, 100)] >> 3, prev = 0;
    cu_dots_h(x, w, mid, RW_RULE);
    cu_start();
    for (i = 0; i < w; i++) {
        uint32_t ph = (uint32_t)i * 131072u / (uint32_t)w;
        int32_t s = cu_osc(SH_SAW, 0, ph) * l8 + cu_osc(SH_SAW, 0, ph * 2u) * l4;
        int32_t y = mid - clampi((s * (CU_H / 2)) / (256 * 252), -CU_H / 2, CU_H / 2);
        if (i && (y > prev + 4 || y < prev - 4)) cu_to(x + i, prev, c);
        cu_to(x + i, y, c);
        prev = y;
    }
}
static void cu_ensemble_f(int32_t x, int32_t w, uint32_t ens, int32_t f_q12, uint16_t c)   /* f: the rates' factor (ENS SPEED) */
{
    int32_t i, j, mid = CU_YB - CU_H / 2;
    cu_dots_h(x, w, mid, RW_RULE);
    for (j = 2; j >= 0; j--) {                  /* (the first tap last: on top) */
        cu_start();
        for (i = 0; i < w; i += 2) {            /* 0.63 Hz and 6.1 Hz over 2 s; +-1.2 ms and +-0.11 ms (rw_strings.h) */
            int32_t slow = cu_sin(((i * 454 / w) * f_q12 >> 12) + j * 120);   /* (no 64-bit division on this core) */
            int32_t fast = cu_sin(((i * 4392 / w) * f_q12 >> 12) + j * 120);
            cu_to(x + i, mid - ((slow * 53 + fast * 5) * (int32_t)ens * (CU_H / 2 - 1)) / (256 * 58 * 127), j ? RW_RULE : c);
        }
    }
}

static void cu_ensemble(int32_t x, int32_t w, uint32_t ens, uint16_t c) { cu_ensemble_f(x, w, ens, 4096, c); }
/* (0.13) a high shelf: flat, then g up or down (-24 .. 24 steps) from the middle of the band on */
static void cu_shelf(int32_t x, int32_t w, int32_t g, uint16_t c)
{
    int32_t i, mid = CU_YB - CU_H / 2, k0 = w * 45 / 100, k1 = w * 70 / 100;
    cu_dots_h(x, w, mid, RW_RULE);
    cu_start();
    for (i = 0; i < w; i += 2) {
        int32_t r = i <= k0 ? 0 : i >= k1 ? 256 : (i - k0) * 256 / (k1 - k0);
        r = (r * r * (768 - 2 * r)) >> 16;      /* (smooth: 3r^2 - 2r^3) */
        cu_to(x + i, mid - g * r * (CU_H / 2 - 1) / (24 * 256), c);
    }
}

/* ---- the arpeggiator: eight steps over three held keys, each as long as GATE */
static void cu_arp(int32_t x, int32_t w, const uint8_t *pv, uint16_t c)
{
    int32_t n = 3 * clampi(pv[SP_ARP_RANGE], 1, 4), sw = w / 8, i, bw = 1 + (sw - 2) * (int32_t)sp_in(pv, SP_ARP_GATE, 100) / 100;
    static const uint8_t PLAYED[3] = {0, 2, 1};
    cu_floor(x, w);
    for (i = 0; i < 8; i++) {
        int32_t at = i % n, h;
        switch (pv[SP_ARP]) {
        case 0: at = -1; break;
        case 2: at = n - 1 - at; break;
        case 3: at = n > 1 ? i % (2 * n - 2) : 0; if (at >= n) at = 2 * n - 2 - at; break;
        case 4: at = (int32_t)(cu_rnd((uint32_t)i + 7u) % (uint32_t)n); break;
        case 5: at = (at / 3) * 3 + PLAYED[at % 3]; break;
        default: break;
        }
        if (at < 0) { cv_rect(x + i * sw, CU_YB - 1, sw - 2, 1, RW_RULE); continue; }
        h = 4 + at * (CU_H - 4) / (n > 1 ? n - 1 : 1);
        cv_rect(x + i * sw, CU_YB - h, bw, 2, c);
        cv_rect(x + i * sw, CU_YB - h + 2, 1, h - 2, RW_RULE);
    }
}

/* ---- the effects */
static void cu_echo(int32_t x, int32_t w, uint32_t div, uint32_t fb, uint32_t quarter_ms, uint16_t c)
{
    uint32_t t = quarter_ms * ETIME_NUM[div % NETIME] / ETIME_DEN[div % NETIME], n;
    int32_t lvl = 32768, fbq = (int32_t)(fb > 194u ? 194u : fb) * 164;
    if (t > 743u) t = 743u;                     /* (the tape's length, rw_fx.h RW_ECHO_N) */
    if (t < 2u) t = 2u;
    cu_floor(x, w);
    cv_rect(x, CU_YB - CU_H, 2, CU_H + 1, RW_CREAM);   /* the dry hit */
    for (n = 1; n * t < 2000u; n++) {
        int32_t h = (lvl * CU_H) >> 15, px = x + (int32_t)(n * t * (uint32_t)w / 2000u);
        if (px + 2 > x + w) break;
        if (h < 1) { cv_pset(px, CU_YB, RW_RULE); continue; }
        cv_rect(px, CU_YB - h, 2, h + 1, c);
        lvl = (lvl * fbq) >> 15;
    }
}
static void cu_reverb(int32_t x, int32_t w, uint32_t size, uint32_t damp, uint32_t pre, uint16_t c)
{
    int32_t dq = (int32_t)(damp > 100u ? 100u : damp) * 127 / 100, dk = 32768 - dq * dq * 2;
    int32_t a = 32768 - dk, den = 32768 - ((a * 55181) >> 15) + ((a * a) >> 15);   /* the one-pole at 4 kHz: 1 - 2a cos + a^2 */
    int32_t lg = -4 * (int32_t)RW_ROOM_LOG[size > 127u ? 127u : size];           /* per 0.4 s, log2 of the amplitude */
    int32_t lgh = lg + rw_log2((uint32_t)((dk * (int64_t)dk) >> 15) + 1u) - rw_log2((uint32_t)(den > 0 ? den : 1));
    int32_t p0 = 1 + (int32_t)((1u + pre * 41u) * 1000u / 44100u) * w / 4000, i, pass, per = 4000 * 4096 / (w * 725);   /* loops per pixel, Q12 */
    cu_floor(x, w);
    cv_rect(x, CU_YB - CU_H, 1, CU_H + 1, RW_CREAM);   /* the dry hit, then PREDELAY */
    for (pass = 0; pass < 2; pass++) {          /* 4 kHz first, the tail itself on top */
        int32_t l = pass ? lg : lgh;
        cu_start();
        for (i = p0; i < w; i += 2) {           /* 4 s across w, 0.725 s a loop */
            int32_t e = (int32_t)(((int64_t)l * ((i - p0) * per)) >> 12);
            cu_to(x + i, CU_YB - ((rw_exp2(e) * (CU_H - 2)) >> 14), pass ? c : RW_RULE);
        }
    }
}
static void cu_chorus(int32_t x, int32_t w, uint32_t rate, uint32_t depth, uint16_t c)
{
    uint32_t hz_x100 = RW_CHO_CHZ[rate > 100u ? 100u : rate];
    cu_lfo(x, w, LS_TRI, hz_x100, 2000u, 0, (depth > 100u ? 100u : depth) * 127u / 100u, c);
}
/* the three mixes at the right of an effect's curve: E, R, C over their bars */
static void cu_mixes(const uint8_t *fx)
{
    static const char *const L[3] = {"E", "R", "C"};
    static const uint16_t C[3] = {RW_ORANGE, RW_BLUE, RW_VIOLET};
    const uint8_t v[3] = {fx[SP_ECHO_MIX], fx[SP_ROOM_MIX], fx[SP_CHO_MIX]};
    int32_t i;
    for (i = 0; i < 3; i++) {
        int32_t x = 192 + i * 13, h = (v[i] > 100u ? 100 : v[i]) * 13 / 100;
        cv_text(x, 0, &FONT_S, L[i], C[i]);
        cv_rect(x, CU_YB + 1, 8, 1, RW_RULE);
        if (v[i]) cv_rect(x, CU_YB - h, 8, h + 1, C[i]);
    }
}

/* ---- (0.5) the DRUMS: the drum struck last (drum: rw_drums.h dr_ui_last), with the sound's TUNE, DECAY and TONE.
 * Its pitch falling to rest over 200 ms (the height is the semitones still to fall, 36 at most; the number of its
 * rest note under it is not drawn: a drum without a tone shows the dotted line alone); the levels of its tone
 * (the engine's colour), noise (cream) and metal (grey) over 1.5 s with the rise; three bars T N M for their levels
 * at the stroke; its name */
static void cu_drums(const uint8_t *pv, uint32_t drum, uint16_t c)
{
    uint32_t kit = dr_kit(pv), id = drum & 15u;
    const drum_t *d = &DR_KIT[kit][id];
    int32_t tg, ng, i, j, x0 = 12, w = 52;
    uint32_t tau_p = DR_TAU_MS[d->swt & 31u];
    const uint8_t lv[3] = {d->tl, d->nl, d->ml}, dc[3] = {d->td, d->nd, d->md};
    const uint16_t col[3] = {c, RW_CREAM, RW_MUTED};
    char nm[8];
    dr_tone_bal(pv, &tg, &ng);
    /* the pitch */
    cu_floor(x0, w);
    cu_dots_h(x0, w, CU_YB - 2, RW_RULE);
    if (d->tl) {
        cu_start();
        for (i = 0; i < w; i += 2) {            /* 200 ms across: e^(-t / tau) = 2^(-1.4427 t / tau) */
            int32_t e = rw_exp2(-(int32_t)((uint32_t)i * 200u * 94548u / ((uint32_t)w * tau_p)));
            cu_to(x0 + i, CU_YB - 2 - clampi((int32_t)d->sweep * e >> 14, 0, 36) * (CU_H - 4) / 36, c);
        }
    }
    /* the levels */
    x0 = 76; w = 76;
    cu_floor(x0, w);
    for (j = 2; j >= 0; j--) {
        uint32_t tau = DR_TAU_MS[dr_dec(dc[j], pv)], rise = (uint32_t)d->att * 10u;
        int32_t top = (int32_t)lv[j] * (j ? ng : tg) >> 7;
        if (!top) continue;
        cu_start();
        for (i = 0; i < w; i += 2) {
            uint32_t t = (uint32_t)i * 1500u / (uint32_t)w;
            int32_t a = t < rise ? (int32_t)(t * 16384u / rise) : rw_exp2(-(int32_t)(((t - rise) * 94548u) / tau));
            cu_to(x0 + i, CU_YB - ((a * top) >> 14) * CU_H / 127, col[j]);
        }
    }
    /* T N M at the stroke */
    for (j = 0; j < 3; j++) {
        int32_t top = ((int32_t)lv[j] * (j ? ng : tg) >> 7) * CU_H / 127;
        cv_rect(164 + j * 8, CU_YB + 1, 6, 1, RW_RULE);
        if (top) cv_rect(164 + j * 8, CU_YB - top, 6, top + 1, col[j]);
    }
    /* its name; a tuned key: the semitones it is from the drum itself */
    for (i = 0; i < 5 && d->name[i]; i++) nm[i] = d->name[i];
    nm[i] = 0;
    cv_text(228 - text_w(&FONT_S, nm), drum >> 4 ? 0 : 8, &FONT_S, nm, RW_CREAM);
    if (drum >> 4) {
        int32_t semi = (int32_t)(drum >> 4) - 6;
        nm[0] = semi < 0 ? '-' : '+'; nm[1] = (char)('0' + (semi < 0 ? -semi : semi)); nm[2] = 0;
        cv_text(228 - text_w(&FONT_S, nm), 16, &FONT_S, nm, RW_MUTED);
    }
}

/* ---- what each page shows. pv: the sound; fx: its effect parameters (0.5.2: the sound's own); dv: the drive send's TYPE,
 * DRIVE (the settings'); quarter_ms: a quarter note now */
typedef struct { const uint8_t *pv, *fx; uint32_t eng, quarter_ms, dv_type, dv_amt, drum; int32_t big; } rw_curves_t;   /* big: the play page's knob */

static int32_t rw_curves_has(uint32_t page)
{
    return page == PG_PERFORM || (page >= PG_ENGINE && page <= PG_DRIVE);
}
static uint32_t rw_curves_key(uint32_t page, const rw_curves_t *q)
{
    static const uint8_t SOUND[] = {SP_ENGINE, SP_E1, SP_E2, SP_E3, SP_A_SHAPE, SP_A_WIDTH, SP_A_LEVEL, SP_NOISE, SP_B_SHAPE, SP_B_WIDTH, SP_B_LEVEL, SP_B_PITCH,
        SP_B_FINE, SP_CUTOFF, SP_RESO, SP_FILTER, SP_BLEND, SP_PUSH, SP_C_RISE, SP_C_FALL, SP_C_HOLD, SP_C_FADE, SP_L_RISE, SP_L_FALL, SP_L_HOLD, SP_L_FADE, SP_LFO_SHAPE, SP_LFO_RATE,
        SP_LFO_WAIT, SP_LFO_PITCH, SP_LFO_WIDTH, SP_LFO_CUT, SP_LFO_LEVEL, SP_PLAY, SP_STACK, SP_DETUNE, SP_GLIDE, SP_ARP, SP_ARP_RANGE, SP_ARP_GATE};
    uint32_t h = 2166136261u ^ (page * 97u), i;
    if (page == PG_PERFORM) {                   /* (0.13) its picture can be an effect's: those too, and which it is */
        h = (h ^ (uint32_t)(q->big + 1)) * 16777619u;
        for (i = SP_CHO_RATE; i <= SP_ROOM_MIX; i++) h = (h ^ q->fx[i]) * 16777619u;
        h = (h ^ q->quarter_ms) * 16777619u;
    }
    if (page >= PG_DELAY && page <= PG_CHORUS) {
        for (i = SP_CHO_RATE; i <= SP_ROOM_MIX; i++) h = (h ^ q->fx[i]) * 16777619u;
        h = (h ^ q->quarter_ms) * 16777619u;
    } else if (page == PG_DRIVE) h = (h ^ (q->dv_type | q->dv_amt << 8)) * 16777619u;
    else for (i = 0; i < sizeof SOUND; i++) h = (h ^ q->pv[SOUND[i]]) * 16777619u;   /* (a page's own knobs are among them) */
    if (q->eng == EG_DRUMS) h = (h ^ q->drum) * 16777619u;
    return h | 1u;
}
/* (0.13) the play page: one picture across the band, of the knob turned last (the set's first when none was) */
static void cu_big(int32_t p, const rw_curves_t *q, uint16_t c)
{
    const uint8_t *pv = q->pv, *fx = q->fx;
    uint32_t eng = q->eng, win, d, hz;
    if (eng == EG_DRUMS && (p == SP_E1 || p == SP_E2 || p == SP_E3 || p == SP_CUTOFF || p == SP_LEVEL)) { cu_drums(pv, q->drum, c); return; }
    switch (p) {
    case SP_CUTOFF: case SP_RESO: cu_patch_filter(12, 216, pv, eng, c); break;
    case SP_BLEND: cu_shelf(12, 216, (int32_t)sp_in(pv, SP_BLEND, 48) - 24, c); break;
    case SP_CONTOUR: case SP_C_RISE: case SP_C_FALL: cu_env(12, 216, pv, SP_C_RISE, SP_C_FALL, SP_C_HOLD, SP_C_FADE, 1, c); break;
    case SP_L_RISE: case SP_L_FALL: case SP_L_HOLD: case SP_L_FADE: cu_env(12, 216, pv, SP_L_RISE, SP_L_FALL, SP_L_HOLD, SP_L_FADE, eng != EG_STRINGS, c); break;
    case SP_PUSH: cu_xfer(12, 216, CU_X_VOICE, rw_db_q12((int32_t)sp_in(pv, SP_PUSH, 96)) >> 4, c); break;
    case SP_GLIDE: cu_glide(12, 216, pv[SP_GLIDE], c); break;
    case SP_E3: cu_ensemble(12, 216, sp_in(pv, SP_E3, 100) * 127u / 100u, c); break;
    case SP_DRIFT: {
        int32_t spd = (int32_t)sp_in(pv, SP_DRIFT, 100);
        cu_ensemble_f(12, 216, sp_in(pv, SP_E3, 100) * 127u / 100u, spd == (int32_t)STR_START_DRIFT ? 4096 : rw_db_q12((spd - (int32_t)STR_START_DRIFT) * 48 / 50), c);
        break;
    }
    case SP_DETUNE: cu_beat_c(12, 216, (int32_t)sp_in(pv, SP_DETUNE, 64) * 100 / 256, 1, c); break;
    case SP_LFO_RATE: case SP_LFO_PITCH: case SP_LFO_WIDTH: case SP_LFO_CUT: case SP_LFO_LEVEL:
        hz = RW_LFO_CHZ[sp_in(pv, SP_LFO_RATE, 200)];
        d = p == SP_LFO_RATE ? 127u : SPDEF[p].max == 100u ? sp_in(pv, (uint32_t)p, 100) * 127u / 100u : sp_in(pv, (uint32_t)p, 127);
        win = cu_window(hz);
        cu_lfo(12, 200, pv[SP_LFO_SHAPE], hz, win, RW_LFO_WAIT[sp_in(pv, SP_LFO_WAIT, 100)] * 363u / 1000u, d, c);
        cu_window_label(228, win);
        break;
    case SP_ECHO_MIX: case SP_ECHO_TIME: case SP_ECHO_FB: case SP_ECHO_TONE:
        cu_echo(12, 168, fx[SP_ECHO_TIME], fx[SP_ECHO_FB], q->quarter_ms, c); cu_mixes(fx); break;
    case SP_CHO_MIX: case SP_CHO_RATE: case SP_CHO_DEPTH: cu_chorus(12, 168, fx[SP_CHO_RATE], fx[SP_CHO_DEPTH], c); cu_mixes(fx); break;
    case SP_ROOM_MIX: case SP_ROOM_TIME: case SP_ROOM_DAMP: case SP_ROOM_PRE:
        cu_reverb(12, 168, fx[SP_ROOM_TIME], fx[SP_ROOM_DAMP], fx[SP_ROOM_PRE], c); cu_mixes(fx); break;
    default: cu_patch_filter(12, 216, pv, eng, c); break;
    }
}
static void rw_curves_draw(uint32_t page, const rw_curves_t *q, uint16_t accent)   /* into the canvas that is open */
{
    const uint8_t *pv = q->pv, *fx = q->fx;
    uint32_t eng = q->eng, win;
    int32_t i;
    switch (page) {
    case PG_PERFORM: cu_big(q->big, q, accent); break;
    case PG_ENGINE:
        if (eng == EG_DRUMS) cu_drums(pv, q->drum, accent);
        else if (eng == EG_STRINGS) { cu_registers(12, 100, pv, accent); cu_ensemble(128, 100, sp_in(pv, SP_E3, 100) * 127u / 100u, accent); }
        else cu_wave(12, 216, pv, eng, 3, accent);
        break;
    case PG_OSC1: cu_wave(12, 100, pv, eng, 1, accent); cu_wave(128, 100, pv, eng, 3, RW_CREAM); break;
    case PG_OSC2: cu_wave(12, 100, pv, eng, 2, accent); cu_wave(128, 100, pv, eng, 3, RW_CREAM); break;
    case PG_OSCMOD: cu_wave(12, 100, pv, eng, 3, RW_CREAM); cu_beat(128, 100, pv, accent); break;
    case PG_VOICE: cu_unison(12, 100, pv, accent); cu_glide(128, 100, pv[SP_GLIDE], accent); break;
    case PG_FILTER: cu_patch_filter(12, 216, pv, eng, accent); break;
    case PG_FILTER2:
        cu_xfer(12, 64, CU_X_VOICE, rw_db_q12((int32_t)sp_in(pv, SP_PUSH, 96)) >> 4, accent);
        cu_patch_filter(88, 140, pv, eng, accent);
        break;
    case PG_FENV: cu_env(12, 216, pv, SP_C_RISE, SP_C_FALL, SP_C_HOLD, SP_C_FADE, 1, accent); break;
    case PG_AENV: cu_env(12, 216, pv, SP_L_RISE, SP_L_FALL, SP_L_HOLD, SP_L_FADE, eng != EG_STRINGS, accent); break;
    case PG_LFO: case PG_LFO2:
        win = cu_window(RW_LFO_CHZ[sp_in(pv, SP_LFO_RATE, 200)]);
        cu_lfo(12, 160, pv[SP_LFO_SHAPE], RW_LFO_CHZ[sp_in(pv, SP_LFO_RATE, 200)], win, RW_LFO_WAIT[sp_in(pv, SP_LFO_WAIT, 100)] * 363u / 1000u, 127, accent);
        cu_window_label(228, win);
        break;
    case PG_LFODEST: {                          /* the LFO as deep as each destination takes it: PITCH, PWM, FILTER, AMP */
        static const uint8_t D[4] = {SP_LFO_PITCH, SP_LFO_WIDTH, SP_LFO_CUT, SP_LFO_LEVEL};
        win = cu_window(RW_LFO_CHZ[sp_in(pv, SP_LFO_RATE, 200)]);
        for (i = 0; i < 4; i++) cu_lfo(12 + i * 56, 48, pv[SP_LFO_SHAPE], RW_LFO_CHZ[sp_in(pv, SP_LFO_RATE, 200)], win, 0, SPDEF[D[i]].max == 100u ? sp_in(pv, D[i], 100) * 127u / 100u : sp_in(pv, D[i], 127), accent);
        break;
    }
    case PG_ARP: cu_arp(12, 216, pv, accent); break;
    case PG_DELAY: cu_echo(12, 168, fx[SP_ECHO_TIME], fx[SP_ECHO_FB], q->quarter_ms, accent); cu_mixes(fx); break;
    case PG_REVERB: cu_reverb(12, 168, fx[SP_ROOM_TIME], fx[SP_ROOM_DAMP], fx[SP_ROOM_PRE], accent); cu_mixes(fx); break;
    case PG_CHORUS: cu_chorus(12, 168, fx[SP_CHO_RATE], fx[SP_CHO_DEPTH], accent); cu_mixes(fx); break;
    case PG_DRIVE:
        cu_xfer(12, 100, q->dv_type % NDV == DV_DIST ? CU_X_DIST : q->dv_type % NDV == DV_FUZZ ? CU_X_FUZZ : q->dv_type % NDV == DV_CRUSH ? CU_X_CRUSH : CU_X_OVERDRIVE,
                (256 + (int32_t)(24u * 256u * q->dv_amt / 127u)) >> 1, accent);
        break;
    default: break;
    }
}
static void rw_curves(uint32_t page, const rw_curves_t *q, uint16_t accent)   /* the band above the cards */
{
    cv_begin(240, RW_CARDS_Y - RW_BAND_Y, C_BLACK);   /* (0.14) above the cards now, between the spectrum and the numbers */
    cu_yb = RW_CARDS_Y - RW_BAND_Y - 2; cu_h = cu_yb - 6;
    rw_curves_draw(page, q, accent);
    cu_yb = 30; cu_h = 28;
    cv_blit(0, RW_BAND_Y);
}
