/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Rodrigo Albano
 * Rick Wright - the effects, the output's limiter and the master (0.7). They take the place of obv_fx.h, the chain
 * the fork started from. The designs here are Rick Wright's own:
 *
 *   the output's limiter  (new) the sum of the tracks and the effects passes a look-ahead limiter before the master: it
 *                         sees a peak 1.1 ms before it leaves and has the gain down by then, lets go in 80 ms. Its
 *                         ceiling is where program 5's (WELCOME's) own peaks stand, the level the bank is balanced
 *                         to: a program with a tall peak (a struck note, a kit, an echo on top of the note) is turned
 *                         down for the instant of that peak instead of having to be quieter all the time
 *   chorus                a bucket-brigade line as the string machines had: the send through a low-pass into one
 *                         line, two taps a quarter of the sweep apart, one per side, read with a cubic
 *   echo                  a tape echo with two tracks: the send is recorded on the left one, what each head reads
 *                         is recorded again on the other side (the repeats cross from side to side). In the loop,
 *                         as on tape: TONE's low-pass, a high-pass (the repeats thin out), the tape's soft
 *                         saturation, and the transport's wow and flutter. A new TIME is reached as a motor
 *                         reaches a new speed
 *   reverb                a room: pre-delay, a low-pass, four all-passes, then a network of eight delay lines that
 *                         all feed each other through a reflection; SIZE's decay and DAMPING's low-pass in every
 *                         line, two lines swaying (see rw_room)
 *   drive                 the fourth send: four characters, an exponential AMOUNT, TONE in equal steps of pitch
 *   master                DJ filter, drive, compressor, volume, ceiling (see MASTER below)
 *
 * What is kept from OberVave, on purpose and only until 0.8: the KNOB LAWS of chorus, echo and reverb - which value
 * of RATE, DEPTH, TIME, FEEDBACK, TONE, SIZE, DAMPING, PRE-DELAY and MIX means which rate, sweep, time, feedback,
 * corner, decay and level (the formulas in rw_fx_set, the chorus's 12 ms centre, the returns' 0.7). The 48 programs
 * were made and balanced with these laws; the reverb's decay per second and its level were matched to the old
 * plate's by measurement so that a program keeps its room. They go with the parameter table's rewrite.
 *
 * All lines are 16-bit in one buffer in .pool; the signals are on the output's scale (32768 = full). Integers only.
 * The names the main loop writes (ctl_dv_*, ctl_m_*, ui_out_peak, ui_prism_peak) are the ones it had. */

#define RW_ECHO_N 32768u                        /* a track of the tape: 743 ms */
#define RW_CHO_N 1024u
#define RW_PRE_N 8192u                          /* the reverb's pre-delay: up to 118 ms */
#define RV_NEAR 1                               /* the room's first answer against its ring */
#define RV_N 8u                                 /* the room: a network of eight lines (lengths below, in frames) */
#define RV_SWAY 12u                             /* room in the two lines whose length sways */
#define RV_L0 1259u
#define RV_L1 1693u
#define RV_L2 2141u
#define RV_L3 2687u
#define RV_L4 3221u
#define RV_L5 3823u
#define RV_L6 4447u
#define RV_L7 5197u
#define RV_DIF0 173u                            /* and four all-passes before it */
#define RV_DIF1 269u
#define RV_DIF2 389u
#define RV_DIF3 547u
#define RW_FX_MEM (RW_CHO_N + 2u * RW_ECHO_N + RW_PRE_N + RV_DIF0 + RV_DIF1 + RV_DIF2 + RV_DIF3 \
                   + RV_L0 + RV_L1 + RV_L2 + RV_SWAY + RV_L3 + RV_L4 + RV_L5 + RV_SWAY + RV_L6 + RV_L7)

/* ---- a delay line */
typedef struct { int16_t *m; uint32_t n, at; } rw_line_t;   /* at: where the next sample is written */
static int16_t rw_fx_mem[RW_FX_MEM] __attribute__((section(".pool")));
static uint32_t rw_fx_top;

static inline int32_t rw_fit16(int32_t v) { return v > 32767 ? 32767 : v < -32767 ? -32767 : v; }
static void rw_line(rw_line_t *l, uint32_t n) { l->m = rw_fx_mem + rw_fx_top; l->n = n; l->at = 0; rw_fx_top += n; }
static inline __attribute__((always_inline)) int32_t rw_ago(const rw_line_t *l, uint32_t k)   /* written k samples ago, 1 .. n */
{
    uint32_t i = l->at + l->n - k;
    if (i >= l->n) i -= l->n;
    return l->m[i];
}
static inline __attribute__((always_inline)) void rw_rec(rw_line_t *l, int32_t v)
{
    l->m[l->at] = (int16_t)rw_fit16(v);
    if (++l->at == l->n) l->at = 0;
}
/* between two samples, k in Q16: a straight line (a tap that hardly moves) */
static inline __attribute__((always_inline)) int32_t rw_ago_lin(const rw_line_t *l, uint32_t k16)
{
    uint32_t k = k16 >> 16;
    int32_t f = (int32_t)(k16 >> 4 & 4095u), a = rw_ago(l, k), b = rw_ago(l, k + 1u);
    return a + (((b - a) * f) >> 12);
}
/* a cubic between the two samples around the tap (a tap that always moves keeps its treble): the cubic that passes
 * through both and has, at each, the slope of the straight line between that sample's neighbours. With d the step
 * between the two, m1 and m2 the slopes: y1 + f (m1 + f ((3 d - 2 m1 - m2) + f (m1 + m2 - 2 d))), f in Q12 */
static inline __attribute__((always_inline)) int32_t rw_ago_cub(const rw_line_t *l, uint32_t k16)
{
    uint32_t k = k16 >> 16;
    int32_t f = (int32_t)(k16 >> 4 & 4095u);
    int32_t y1 = rw_ago(l, k), y2 = rw_ago(l, k + 1u), d = y2 - y1;
    int32_t m1 = (y2 - rw_ago(l, k - 1u)) >> 1, m2 = (rw_ago(l, k + 2u) - y1) >> 1;
    int32_t bend = 3 * d - 2 * m1 - m2, twist = m1 + m2 - 2 * d;
    return y1 + ((f * (m1 + ((f * (bend + ((f * twist) >> 12))) >> 12))) >> 12);
}
/* a Schroeder all-pass around a line: the line holds the inner node. g Q15, signed */
static inline __attribute__((always_inline)) int32_t rw_allpass(rw_line_t *l, int32_t x, int32_t g)
{
    int32_t d = rw_ago(l, l->n), v = x - ((d * g) >> 15);
    rw_rec(l, v);
    return d + ((v * g) >> 15);
}
/* a triangle from a phase, -2048 .. 2048 (the sweep of a bucket-brigade chorus: its pitch steps between two values) */
static inline int32_t rw_tri(uint32_t ph)
{
    int32_t t = (int32_t)(ph >> 19);            /* 0 .. 8191 */
    return t < 4096 ? t - 2048 : 6144 - t;
}
/* a sine from a phase, -2048 .. 2048: the parabola 4 x (1 - |x|) */
static inline int32_t rw_sine(uint32_t ph)
{
    int32_t t = (int32_t)ph >> 17;              /* -16384 .. 16383 = -1 .. 1 */
    return (t * (16384 - (t < 0 ? -t : t))) >> 15;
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

/* ---- the track's soft stage, the output's limiter */
#define RW_TRK_KNEE 10900                       /* (0.3) the track's soft stage: straight to here, a tanh that ends at */
#define RW_TRK_TOP 15600                        /* this: where program 5's (WELCOME's) own peaks stand before the effects */
#define RW_OUT_TOP 18600                        /* (0.7) the limiter's ceiling: WELCOME's peak at the output, -4.92 dBFS */
#define RW_LIM_AHEAD 48u                        /* frames it looks ahead: three blocks of 16 */
typedef struct { int32_t wait[2u * RW_LIM_AHEAD]; uint32_t at, peak[4], busy; int32_t gain; } rw_lim_t;   /* gain Q16 */
static rw_lim_t rw_out_lim __attribute__((section(".pool")));   /* (zero at the start: at rest) */

static inline __attribute__((always_inline)) int32_t rw_track_knee(int32_t x)
{
    int32_t a = x < 0 ? -x : x;
    if (a <= RW_TRK_KNEE) return x;
    a = RW_TRK_KNEE + ((rw_tanh(((a - RW_TRK_KNEE) * (32768 * 128 / (RW_TRK_TOP - RW_TRK_KNEE))) >> 7) * (RW_TRK_TOP - RW_TRK_KNEE)) >> 15);
    return x < 0 ? -a : a;
}
static void rw_lim_rest(rw_lim_t *s)            /* silence: nothing waits in it */
{
    uint32_t i;
    if (!s->busy) return;
    for (i = 0; i < 2u * RW_LIM_AHEAD; i++) s->wait[i] = 0;
    s->peak[0] = s->peak[1] = s->peak[2] = s->peak[3] = 0; s->gain = 65536; s->busy = 0;
}
/* n frames (a multiple of 16), in place: out comes what went in 48 frames ago, under a gain that is already down
 * when a peak over `top` arrives. Both sides under one gain. Returns the smallest gain it used, Q16 */
static int32_t rw_limit(rw_lim_t *s, int32_t *x, uint32_t n, uint32_t top)
{
    uint32_t b, i;
    int32_t low = 65536;
    if (!s->busy) { s->busy = 1; s->gain = 65536; }
    for (b = 0; b < n; b += 16u) {
        uint32_t pk = 0, need;
        int32_t g0 = s->gain, g1, to;
        for (i = 2u * b; i < 2u * b + 32u; i++) { uint32_t a = (uint32_t)(x[i] < 0 ? -x[i] : x[i]); if (a > pk) pk = a; }
        s->peak[0] = s->peak[1]; s->peak[1] = s->peak[2]; s->peak[2] = s->peak[3]; s->peak[3] = pk;   /* [0]: the block that leaves now */
        need = s->peak[0] > s->peak[1] ? s->peak[0] : s->peak[1];
        if (s->peak[2] > need) need = s->peak[2];
        if (pk > need) need = pk;
        to = need > top ? (int32_t)((top << 16) / need) : 65536;
        g1 = to < g0 ? to : g0 + (((to - g0) * 297) >> 16) + 1;   /* down at once (the peak is three blocks away); up: 80 ms */
        if (g1 > to) g1 = to;
        s->gain = g1;
        if (g1 < low) low = g1;
        for (i = 0; i < 16u; i++) {
            int32_t g = g0 + (((g1 - g0) * (int32_t)(i + 1u)) >> 4);
            int32_t l = s->wait[s->at], r = s->wait[s->at + 1u];
            s->wait[s->at] = x[2u * (b + i)]; s->wait[s->at + 1u] = x[2u * (b + i) + 1u];
            s->at += 2u; if (s->at == 2u * RW_LIM_AHEAD) s->at = 0;
            if (g0 == 65536 && g1 == 65536) { x[2u * (b + i)] = l; x[2u * (b + i) + 1u] = r; }
            else { x[2u * (b + i)] = (int32_t)(((int64_t)l * g) >> 16); x[2u * (b + i) + 1u] = (int32_t)(((int64_t)r * g) >> 16); }
        }
    }
    return low;
}

/* ---- the three effects on their sends */
static rw_line_t cho_bbd, echo_l, echo_r, rv_pre, rv_dif[4], rv_ln[RV_N];
static uint32_t cho_ph, cho_step, echo_wow, echo_flut, rv_ph1, rv_ph2, rv_pre_k = 1, echo_on, rv_on;
static int32_t cho_in, cho_swing, cho_ret, echo_ret, rv_ret, echo_fb, echo_tone, rv_keep;
static int32_t echo_wob;                        /* the wow and flutter now, Q16 samples */
static int32_t echo_goal, echo_now;             /* the heads' distance in Q16 samples: asked for, and where it is */
static int32_t echo_lp[2], echo_hp[2], rv_bw, rv_lp[RV_N], rv_g[RV_N], rv_out[2];
static uint32_t rv_size_seen = 255u;
static int32_t rv_level = 7300;                 /* the room's level, Q13: where the plate's stood that the programs were balanced with */

static void rw_fx_init(void)
{
    rw_line(&cho_bbd, RW_CHO_N);
    rw_line(&echo_l, RW_ECHO_N); rw_line(&echo_r, RW_ECHO_N);
    rw_line(&rv_pre, RW_PRE_N);
    rw_line(&rv_dif[0], RV_DIF0); rw_line(&rv_dif[1], RV_DIF1); rw_line(&rv_dif[2], RV_DIF2); rw_line(&rv_dif[3], RV_DIF3);
    rw_line(&rv_ln[0], RV_L0); rw_line(&rv_ln[1], RV_L1); rw_line(&rv_ln[2], RV_L2 + RV_SWAY); rw_line(&rv_ln[3], RV_L3);
    rw_line(&rv_ln[4], RV_L4); rw_line(&rv_ln[5], RV_L5 + RV_SWAY); rw_line(&rv_ln[6], RV_L6); rw_line(&rv_ln[7], RV_L7);
    echo_now = echo_goal = 11025 << 16;
}

/* a program's numbers, once per call of the audio ISR. p: the program whose shape the one chain has; mix: the three
 * returns (chorus, echo, reverb) 0 .. 127; quarter: frames in a quarter note */
static void rw_fx_set(const patch_t *p, const uint8_t *mix, uint32_t quarter)
{
    uint32_t div = p->v[P_DLY_TIME] % NDDIV, len;
    int32_t v;
    v = p->v[P_CHO_RATE]; cho_step = (uint32_t)(10 + ((v * v * 590) >> 14)) * 974u;   /* 0.1 .. 5.9 Hz */
    cho_swing = p->v[P_CHO_DEPTH] * 67;         /* x the triangle's +-2048 = Q16 samples: up to +-6 ms around 12 ms */
    cho_ret = mix[0];                           /* Q8 */
    echo_ret = (mix[1] * 180) >> 7;             /* a return up to 0.7 of the dry sound */
    rv_ret = (mix[2] * 180) >> 7;
    echo_fb = p->v[P_DLY_FB] * 250;             /* Q15: up to 0.97 */
    v = p->v[P_DLY_TONE]; echo_tone = rw_lim(((v * v) >> 6) + 8, 8, 256);   /* the low-pass's share a frame, Q8 */
    if (p->v[P_REV_SIZE] != rv_size_seen) {     /* SIZE: how long the room rings. A line keeps, each time round, the share
                                                 * that leaves the whole room at the knob's decay per second: the knob's
                                                 * figure d (0.37 .. 0.96, kept from the plate the programs were made
                                                 * with: d per 4400 frames of travel, by measurement) to the power length / 8800 */
        static const uint16_t RV_LEN[RV_N] = {RV_L0, RV_L1, RV_L2, RV_L3, RV_L4, RV_L5, RV_L6, RV_L7};
        int32_t lg;
        uint32_t i;
        rv_size_seen = v = p->v[P_REV_SIZE];
        lg = rw_log2((uint32_t)(12000 + ((v * v * 19500) >> 14))) - (15 << 16);   /* log2 d, Q16 (negative) */
        rv_level = 7300 - rw_lim(v - 40, 0, 60) * 35;   /* (a long ring stands higher in a network than on the plate: taken back, 0.89 .. 0.63) */
        for (i = 0; i < RV_N; i++) rv_g[i] = rw_exp2((int32_t)(((int64_t)lg * (int32_t)(RV_LEN[i] * 65536u / 8800u)) >> 16)) << 1;   /* Q15 */
    }
    rv_keep = 32768 - RW_ROOM_DAMP[p->v[P_REV_DAMP] & 127u];   /* DAMPING: the low-pass in every line's loop (rw_tables.py) */
    rv_pre_k = 1u + (uint32_t)p->v[P_REV_PRE] * 41u;   /* up to 118 ms */
    len = quarter * DDIV_NUM[div] / DDIV_DEN[div];
    if (len > RW_ECHO_N - 32u) len = RW_ECHO_N - 32u;
    if (len < 64u) len = 64u;
    echo_goal = (int32_t)(len << 16);
    if (echo_ret) echo_on = 12u * FS; else if (echo_on > HALF_FRAMES) echo_on -= HALF_FRAMES; else echo_on = 0;   /* (the tails ring out) */
    if (rv_ret) rv_on = 24u * FS; else if (rv_on > HALF_FRAMES) rv_on -= HALF_FRAMES; else rv_on = 0;
}

/* one frame of the room. The send goes through the pre-delay, a low-pass and four all-passes (a struck note arrives as
 * a short cloud, not as a click), then into eight delay lines of unrelated lengths. What leaves the lines is mixed by
 * a reflection (each gets its own sample less a quarter of the sum of all eight: no energy is made or lost, and every
 * line feeds every other), loses SIZE's share and DAMPING's treble, and goes back in. Two lines sway by a few frames
 * so that no pitch of the room stands still. The two sides are sums of four lines each, signs alternating */
#define RV_TURN(i, t) do { \
        int32_t v_ = rw_fit16((t) - mix + ((i) & 1u ? -x : x)); \
        v_ = (v_ * rv_g[i]) >> 15; \
        rv_lp[i] = v_ - ((v_ - rv_lp[i]) * rv_keep) / 32768; \
        rv_ln[i].m[rv_ln[i].at] = (int16_t)rv_lp[i]; \
        if (++rv_ln[i].at == rv_ln[i].n) rv_ln[i].at = 0; \
    } while (0)
static inline void rw_room(int32_t in)
{
    int32_t x, near, mix, t0, t1, t2, t3, t4, t5, t6, t7;
    rw_rec(&rv_pre, in);
    x = rw_ago(&rv_pre, rv_pre_k);
    rv_bw = x - ((x - rv_bw) * 14968) / 32768;  /* the room's own treble: 5.5 kHz (the low-passes here keep a share of the step
                                                 * and round it towards zero: at rest they come to rest) */
    x = rw_allpass(&rv_dif[0], rv_bw >> 1, 22938);   /* 0.7, 0.7, 0.6, 0.6; at half the level: eight lines take it */
    x = rw_allpass(&rv_dif[1], x, 22938);
    near = x = rw_allpass(&rv_dif[2], x, 19661);
    x = rw_allpass(&rv_dif[3], x, 19661);
    t0 = rv_ln[0].m[rv_ln[0].at]; t1 = rv_ln[1].m[rv_ln[1].at];   /* (a line's oldest sample is where the next is written) */
    t2 = rw_ago_lin(&rv_ln[2], (RV_L2 << 16) + (uint32_t)(rw_sine(rv_ph1) * 192));   /* +-6 frames at 0.83 Hz */
    t3 = rv_ln[3].m[rv_ln[3].at]; t4 = rv_ln[4].m[rv_ln[4].at];
    t5 = rw_ago_lin(&rv_ln[5], (RV_L5 << 16) + (uint32_t)(rw_sine(rv_ph2) * 192));   /* and at 0.61 Hz */
    t6 = rv_ln[6].m[rv_ln[6].at]; t7 = rv_ln[7].m[rv_ln[7].at];
    rv_ph1 += 80835u; rv_ph2 += 59409u;
    mix = (t0 + t1 + t2 + t3 + t4 + t5 + t6 + t7) >> 2;
    RV_TURN(0, t0); RV_TURN(1, t1); RV_TURN(2, t2); RV_TURN(3, t3); RV_TURN(4, t4); RV_TURN(5, t5); RV_TURN(6, t6); RV_TURN(7, t7);
    /* (and the cloud itself, at once: the room's first answer; the two sides one all-pass apart) */
    rv_out[0] = ((t0 - t2 + t4 - t6 + RV_NEAR * x) * rv_level) >> 13;
    rv_out[1] = ((t1 - t3 + t5 - t7 + RV_NEAR * near) * rv_level) >> 13;
}

static void rw_fx_run(int32_t *out, const int32_t *cs, const int32_t *es, const int32_t *rs, uint32_t n)
{
    uint32_t i, echo = echo_on != 0, plate = rv_on != 0;
    int32_t cr = cho_ret, er = echo_ret, rr = rv_ret, wstep = 0;
    for (i = 0; i < n; i++) {
        int32_t l = out[2u * i], r = out[2u * i + 1u];
        if (cr) {
            int32_t ka = (529 << 16) + rw_tri(cho_ph) * cho_swing, kb = (529 << 16) + rw_tri(cho_ph + 0x40000000u) * cho_swing;
            cho_ph += cho_step;
            cho_in += ((cs[i] - cho_in) * 26500 + 16384) >> 15;   /* the line's own low-pass: 11.5 kHz */
            rw_rec(&cho_bbd, cho_in);
            l += (rw_ago_cub(&cho_bbd, (uint32_t)ka) * cr) >> 8;
            r += (rw_ago_cub(&cho_bbd, (uint32_t)kb) * cr) >> 8;
        }
        if (echo) {
            int32_t way = echo_goal - echo_now, wob, hl, hr, x;
            if (way > -4096 && way < 4096) echo_now = echo_goal;
            else echo_now += way > (1 << 27) ? 1 << 15 : way < -(1 << 27) ? -(1 << 15) : way >> 12;   /* the motor: never faster than 1.5 x */
            if (!(i & 15u)) {                   /* wow +-12 samples at 0.43 Hz, flutter +-0.5 at 6.1 Hz (the pitch within 0.1 %): */
                echo_wow += 16u * 41879u; echo_flut += 16u * 594090u;   /* where they stand 16 samples on, and a straight line to there */
                wstep = (rw_sine(echo_wow) * 384 + rw_sine(echo_flut) * 16 - echo_wob) >> 4;
            }
            wob = echo_wob; echo_wob += wstep;
            hl = rw_ago_lin(&echo_l, (uint32_t)(echo_now + wob));   /* (a straight line between the samples: the top wears off round by round, as on tape) */
            hr = rw_ago_lin(&echo_r, (uint32_t)(echo_now - wob));
            /* the two filters' states in Q6: they come to rest where their input is */
            echo_lp[0] += (((hr << 6) - echo_lp[0]) * echo_tone) >> 8;   /* what the right head read goes to the left track ... */
            echo_hp[0] += ((echo_lp[0] - echo_hp[0]) * 93) / 32768;      /* (under 20 Hz it does not come round again) */
            x = es[i] + ((((echo_lp[0] - echo_hp[0]) / 64) * echo_fb) >> 15);
            rw_rec(&echo_l, rw_loop(x));                                 /* the tape: 2 tanh(x / 2) */
            echo_lp[1] += (((hl << 6) - echo_lp[1]) * echo_tone) >> 8;   /* ... and the left head's to the right */
            echo_hp[1] += ((echo_lp[1] - echo_hp[1]) * 93) / 32768;
            rw_rec(&echo_r, rw_loop((((echo_lp[1] - echo_hp[1]) / 64) * echo_fb) >> 15));
            l += (hl * er) >> 8;
            r += (hr * er) >> 8;
        }
        if (plate) {
            rw_room(rs[i]);
            l += (rv_out[0] * rr) >> 8;
            r += (rv_out[1] * rr) >> 8;
        }
        out[2u * i] = rw_fit16(l);
        out[2u * i + 1u] = rw_fit16(r);
    }
}

/* ---- DRIVE, the fourth send: a distortion beside the dry sound. AMOUNT is the gain into it, 1 .. 32 x in equal
 * steps of level; four characters; TONE a low-pass behind it (300 Hz .. 14 kHz in equal steps of pitch); then a
 * 7 Hz high-pass, because two of the characters are lopsided and would move the output's rest */
enum { DV_OVERDRIVE, DV_DIST, DV_FUZZ, DV_CRUSH, NDV };
static volatile uint8_t ctl_dv_type, ctl_dv_amt = 60, ctl_dv_tone = 90, ctl_dv_mix = 127;
static int32_t dv_tone_z, dv_rest, dv_held;     /* the low-pass, the high-pass's slow average (Q10), CRUSH's held sample */
static uint32_t dv_count;

/* the four characters, x and the result on the scale 32768 = 1 (rw_curves.h draws them from here) */
static inline int32_t rw_drive_curve(uint32_t type, int32_t x)
{
    switch (type) {
    case DV_DIST: return rw_tanh(x + 9830) - rw_tanh(9830);   /* a tanh worked off its centre (0.3 up): the two halves differ, even harmonics */
    case DV_FUZZ: return rw_lim(x * 64, -29491, 29491); /* a square from 1/70 on, at 0.9 */
    case DV_CRUSH: return (rw_lim(x, -32767, 32767) + 1024) & ~2047;   /* 31 steps, one of them rest */
    default: return rw_tanh(x);                         /* OVERDRIVE */
    }
}
static void rw_send_drive(int32_t *out, const int32_t *vs, uint32_t n)
{
    uint32_t i, type = ctl_dv_type % NDV, amt = ctl_dv_amt, hold = 1u + amt / 8u;   /* CRUSH holds a sample 1 .. 16 frames */
    int32_t push = rw_exp2((int32_t)(amt * 2580u)) >> 6;    /* Q8: 2^(5 amt / 127) */
    int32_t w = ((rw_exp2((int32_t)(ctl_dv_tone * 2890u)) >> 4) * 175) >> 7;   /* 2 pi f / fs in Q15, f = 300 Hz x 2^(5.6 tone / 127) */
    int32_t k = rw_lim((w << 10) / ((32768 + (w >> 1)) >> 5), 1, 32768);   /* the low-pass's share a frame: w / (1 + w / 2), Q15 */
    int32_t ret = (int32_t)ctl_dv_mix * 100;                /* Q15: MIX full, a return about as loud as the dry sound */
    if (!ret) return;
    for (i = 0; i < n; i++) {
        int32_t x = (vs[i] * push) >> 8, y;
        if (type == DV_CRUSH) {
            if (!dv_count--) { dv_count = hold - 1u; dv_held = rw_drive_curve(DV_CRUSH, x); }
            y = dv_held;
        } else y = rw_drive_curve(type, x);
        dv_tone_z += ((y - dv_tone_z) * k) >> 15;
        dv_rest += dv_tone_z - (dv_rest >> 10);
        y = ((dv_tone_z - (dv_rest >> 10)) * ret) / 32768;  /* (towards zero: silence stays silence) */
        out[2u * i] = rw_fit16(out[2u * i] + y);
        out[2u * i + 1u] = rw_fit16(out[2u * i + 1u] + y);
    }
}
static void rw_drive_rest(void) { dv_tone_z = dv_rest = 0; }

/* ---- MASTER, after the limiter: a DJ filter, a drive, a compressor, the volume, and a ceiling.
 *   DJ filter   one knob. Left of the middle a low-pass that closes from 15 kHz to 60 Hz, right of it a high-pass
 *               that opens from 20 Hz to 4 kHz, both in equal steps of pitch; two one-pole stages in a row (12 dB
 *               an octave, a soft corner, no peak), their states 8 bits finer than the samples so that 20 Hz is
 *               as exact as 4 kHz. In the middle: not in the path
 *   DRIVE       a tanh with 1 .. 8 x into it; behind it the level is taken back by the square root of that gain
 *               (quiet passages come up, loud ones stay where they were)
 *   COMP        a compressor that looks at the larger side's peak (1.5 ms to rise, 90 ms to fall) and works out its
 *               gain once every 16 frames, in octaves: 4 : 1 over a threshold the knob moves from -6 to -24 dB,
 *               the corner rounded over one octave; half of what the threshold takes is given back as level
 *   VOLUME      100 is unity; the square of the knob
 *   ceiling     straight up to 0.75 of full scale, then a parabola that lies down flat exactly at full scale */
static volatile uint8_t ctl_m_vol = 100, ctl_m_dj = 64, ctl_m_drive, ctl_m_comp;   /* (the main loop writes them) */
static volatile uint32_t ui_out_peak;           /* the output's peak for the MASTER row's meter (the UI takes it) */
static volatile uint32_t ui_prism_peak;         /* and for the prisms */
static int32_t m_dj_z[2][2], m_dj_k;             /* the DJ filter: two states a side (Q8 under the samples), the share a frame Q16 */
static int32_t m_dj_seen = 0x7FFF, m_peak, m_gain = 1 << 14;   /* the peak follower, Q8 above the samples; the compressor's gain now, Q14 */

static inline __attribute__((always_inline)) int32_t rw_ceiling(int32_t x)
{
    int32_t a = x < 0 ? -x : x, u;
    if (a <= 24576) return x;
    u = a - 24576;
    a = u >= 16382 ? 32767 : 24576 + u - (int32_t)(((uint32_t)u * (uint32_t)u) / 32764u);
    return x < 0 ? -a : a;
}
static void rw_master(int32_t *out, uint32_t n)
{
    int32_t dj = (int32_t)ctl_m_dj - 64, turn = dj < 0 ? -dj : dj, side = turn < 2 ? 0 : dj < 0 ? 1 : 2;
    uint32_t drive = ctl_m_drive, comp = ctl_m_comp, i, b, pk = 0;
    int32_t oct = (int32_t)(drive * 1548u);     /* DRIVE in octaves of gain, Q16: 0 .. 3 */
    int32_t push = rw_exp2(oct) >> 6, back = rw_exp2(-(oct >> 1)) >> 2;   /* Q8 in, Q12 out */
    int32_t vol = (int32_t)(ctl_m_vol * ctl_m_vol * 4096u / 10000u);      /* Q12 */
    int32_t thr = -(int32_t)(65536u + comp * 1543u), room = (-thr * 3) >> 3;   /* COMP's threshold in octaves under full scale, Q16
                                                 * (-6 .. -24 dB); what is given back: half of the 3/4 it takes */
    if (dj != m_dj_seen) {
        int32_t was = m_dj_seen < 0 ? -m_dj_seen : m_dj_seen, side_was = was < 2 || was > 64 ? 0 : m_dj_seen < 0 ? 1 : 2;
        if (side) {                             /* the corner: 60 Hz x 2^(8 octaves) down the left half, 20 Hz x 2^(7.6) up the right */
            int32_t u = turn > 63 ? 61 : turn - 2;
            int32_t w = side == 1 ? (int32_t)(((int64_t)rw_exp2((61 - u) * 8595) * 560) >> 14) : (int32_t)(((int64_t)rw_exp2(u * 8208) * 187) >> 14);   /* 2 pi f / fs, Q16 */
            m_dj_k = rw_lim((w << 8) / ((65536 + (w >> 1)) >> 8), 1, 65536);   /* w / (1 + w / 2) */
        }
        if (side != side_was) m_dj_z[0][0] = m_dj_z[0][1] = m_dj_z[1][0] = m_dj_z[1][1] = 0;
        m_dj_seen = dj;
    }
    for (b = 0; b < n; b += 16u) {
        int32_t g0 = m_gain, g1 = 1 << 14, gs;
        if (comp) {                             /* the gain this block ends at, from the peak so far */
            int32_t over = rw_log2((uint32_t)(m_peak >> 8) + 1u) - (15 << 16) - thr, less = 0;   /* octaves over the threshold */
            if (over >= 32768) less = (over * 3) >> 2;
            else if (over > -32768) { uint32_t t = (uint32_t)(over + 32768); less = (int32_t)((3u * ((t * t) >> 17)) >> 2); }   /* the rounded corner */
            g1 = rw_exp2(room - less);
        }
        m_gain = g1; gs = (g1 - g0) >> 4;
        for (i = b; i < b + 16u && i < n; i++) {
            int32_t l = out[2u * i], r = out[2u * i + 1u];
            uint32_t al, ar;
            if (side) {
                int32_t a;
                m_dj_z[0][0] += (int32_t)(((int64_t)((l << 8) - m_dj_z[0][0]) * m_dj_k) >> 16); a = (m_dj_z[0][0] + 128) >> 8;
                if (side == 2) a = l - a;       /* (the high-pass: what each low-pass leaves) */
                m_dj_z[0][1] += (int32_t)(((int64_t)((a << 8) - m_dj_z[0][1]) * m_dj_k) >> 16); l = (m_dj_z[0][1] + 128) >> 8;
                if (side == 2) l = a - l;
                m_dj_z[1][0] += (int32_t)(((int64_t)((r << 8) - m_dj_z[1][0]) * m_dj_k) >> 16); a = (m_dj_z[1][0] + 128) >> 8;
                if (side == 2) a = r - a;
                m_dj_z[1][1] += (int32_t)(((int64_t)((a << 8) - m_dj_z[1][1]) * m_dj_k) >> 16); r = (m_dj_z[1][1] + 128) >> 8;
                if (side == 2) r = a - r;
            }
            if (drive) {
                l = (rw_tanh((rw_lim(l, -131071, 131071) * push) >> 8) * back) >> 12;
                r = (rw_tanh((rw_lim(r, -131071, 131071) * push) >> 8) * back) >> 12;
            }
            if (comp) {
                int32_t p, e;
                al = (uint32_t)(l < 0 ? -l : l); ar = (uint32_t)(r < 0 ? -r : r);
                p = (int32_t)(al > ar ? al : ar); e = (p > 65535 ? 65535 : p) << 8;
                m_peak += e > m_peak ? (e - m_peak + 63) >> 6 : -((m_peak - e) >> 12) - (m_peak > e);   /* 1.5 ms up, 93 ms down (each to 1/e) */
                g0 += gs;
                l = (int32_t)(((int64_t)l * g0) >> 14); r = (int32_t)(((int64_t)r * g0) >> 14);
            }
            if (vol != 4096) { l = (int32_t)(((int64_t)l * vol) >> 12); r = (int32_t)(((int64_t)r * vol) >> 12); }
            l = rw_ceiling(l); r = rw_ceiling(r);
            al = (uint32_t)(l < 0 ? -l : l); ar = (uint32_t)(r < 0 ? -r : r);
            if (al > pk) pk = al;
            if (ar > pk) pk = ar;
            out[2u * i] = l; out[2u * i + 1u] = r;
        }
    }
    if (pk > ui_out_peak) ui_out_peak = pk;
    if (pk > ui_prism_peak) ui_prism_peak = pk;
}
