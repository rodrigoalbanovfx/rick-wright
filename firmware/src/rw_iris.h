/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Rodrigo Albano
 * Rick Wright 0.16 - the PHRASE page's loop as irises, after Pink Floyd's Pulse: one eye per pass (layer) of the
 * loop. The selected layer is the big iris in the middle, the others are moons around it. Every iris is fibres from
 * the pupil to the edge; a fibre that a note of its layer covers is long and bright, the rest are shorter and dim,
 * and what the loop has already played this time round is brighter than what is still to come.
 *
 * The look (approved in a browser mock, 2026-12-07): pupil at 29 % of the radius, fibres waving with value noise
 * along their length (waviness 100), their light and hue drifting along it (brightness noise 39), a ragged
 * collarette at a third of the way out (71), a soft limbal line at the edge (48). No hard outlines, no prism ring.
 *
 * The panel has no alpha: soft looks are colours dimmed in advance, and fibres meet by "lighten" (each channel
 * keeps the larger), which is close to light adding up on black. Everything is drawn in screen coordinates into
 * the open canvas strip; an iris outside the strip is skipped. Integer only. */

/* sin over a quarter turn, 256 steps, x 4096 */
static const int16_t IR_SIN_Q[257] = {
    0, 25, 50, 75, 101, 126, 151, 176, 201, 226, 251, 276, 301, 326, 351, 376, 401, 426, 451, 476, 501, 526, 551, 576,
    601, 626, 651, 675, 700, 725, 750, 774, 799, 824, 848, 873, 897, 922, 946, 971, 995, 1020, 1044, 1068, 1092, 1117,
    1141, 1165, 1189, 1213, 1237, 1261, 1285, 1309, 1332, 1356, 1380, 1404, 1427, 1451, 1474, 1498, 1521, 1544, 1567,
    1591, 1614, 1637, 1660, 1683, 1706, 1729, 1751, 1774, 1797, 1819, 1842, 1864, 1886, 1909, 1931, 1953, 1975, 1997,
    2019, 2041, 2062, 2084, 2106, 2127, 2149, 2170, 2191, 2213, 2234, 2255, 2276, 2296, 2317, 2338, 2359, 2379, 2399,
    2420, 2440, 2460, 2480, 2500, 2520, 2540, 2559, 2579, 2598, 2618, 2637, 2656, 2675, 2694, 2713, 2732, 2751, 2769,
    2788, 2806, 2824, 2843, 2861, 2878, 2896, 2914, 2932, 2949, 2967, 2984, 3001, 3018, 3035, 3052, 3068, 3085, 3102,
    3118, 3134, 3150, 3166, 3182, 3198, 3214, 3229, 3244, 3260, 3275, 3290, 3305, 3320, 3334, 3349, 3363, 3378, 3392,
    3406, 3420, 3433, 3447, 3461, 3474, 3487, 3500, 3513, 3526, 3539, 3551, 3564, 3576, 3588, 3600, 3612, 3624, 3636,
    3647, 3659, 3670, 3681, 3692, 3703, 3713, 3724, 3734, 3745, 3755, 3765, 3775, 3784, 3794, 3803, 3812, 3822, 3831,
    3839, 3848, 3857, 3865, 3873, 3881, 3889, 3897, 3905, 3912, 3920, 3927, 3934, 3941, 3948, 3954, 3961, 3967, 3973,
    3979, 3985, 3991, 3996, 4002, 4007, 4012, 4017, 4022, 4027, 4031, 4036, 4040, 4044, 4048, 4052, 4055, 4059, 4062,
    4065, 4068, 4071, 4074, 4076, 4079, 4081, 4083, 4085, 4087, 4088, 4090, 4091, 4092, 4093, 4094, 4095, 4095, 4096,
    4096, 4096
};
#define IR_TURN 1024                            /* an angle: 1024 to the turn */
static int32_t ir_sin(int32_t a)
{
    a &= IR_TURN - 1;
    if (a < 256) return IR_SIN_Q[a];
    if (a < 512) return IR_SIN_Q[512 - a];
    if (a < 768) return -IR_SIN_Q[a - 512];
    return -IR_SIN_Q[1024 - a];
}
static int32_t ir_cos(int32_t a) { return ir_sin(a + 256); }

/* a hash to -256 .. 255, and value noise over x in 1/256 steps (smoothstep between the lattice points) */
static int32_t ir_hash(int32_t n, int32_t seed)
{
    uint32_t h = (uint32_t)n * 374761393u + (uint32_t)seed * 668265263u;
    h = (h ^ (h >> 13)) * 1274126177u;
    return (int32_t)((h >> 16) & 511u) - 256;
}
static int32_t ir_noise(int32_t x, int32_t seed)
{
    int32_t i = x >> 8, f = x & 255, u = f * f * (768 - 2 * f) >> 16, a = ir_hash(i, seed), b = ir_hash(i + 1, seed);
    return a + ((b - a) * u >> 8);
}

/* hue (degrees), saturation and lightness (0 .. 100) to RGB565, then x q8 / 256 */
static uint16_t ir_hsl(int32_t h, int32_t s, int32_t l, uint32_t q8)
{
    int32_t c, x, m, r, g, b, hp;
    h %= 360; if (h < 0) h += 360;
    if (l < 0) l = 0; if (l > 100) l = 100;
    c = (100 - (2 * l - 100 < 0 ? 100 - 2 * l : 2 * l - 100)) * s / 100;    /* chroma, 0 .. 100 */
    hp = h * 256 / 60;                                                       /* sector in 1/256 */
    x = c * (256 - ((hp % 512) - 256 < 0 ? 256 - (hp % 512) : (hp % 512) - 256)) / 256;
    m = l - c / 2;
    switch (hp >> 8) {
    case 0: r = c; g = x; b = 0; break;
    case 1: r = x; g = c; b = 0; break;
    case 2: r = 0; g = c; b = x; break;
    case 3: r = 0; g = x; b = c; break;
    case 4: r = x; g = 0; b = c; break;
    default: r = c; g = 0; b = x; break;
    }
    r = (r + m) * 255 / 100; g = (g + m) * 255 / 100; b = (b + m) * 255 / 100;
    r = r * (int32_t)q8 >> 8; g = g * (int32_t)q8 >> 8; b = b * (int32_t)q8 >> 8;
    if (r < 0) r = 0; if (g < 0) g = 0; if (b < 0) b = 0;
    return (uint16_t)((r >> 3) << 11 | (g >> 2) << 5 | (b >> 3));
}

/* "lighten": each channel keeps the larger of what is there and c */
static inline void ir_plight(int32_t x, int32_t y, uint16_t c)
{
    uint32_t i, o, r, g, b;
    y += cv_oy;
    if ((uint32_t)x >= cv_w || (uint32_t)y >= cv_h) return;
    i = (uint32_t)y * cv_w + (uint32_t)x;
    o = swap16(cv_px[i]);
    r = (o >> 11) > (uint32_t)(c >> 11) ? (o >> 11) : (uint32_t)(c >> 11);
    g = ((o >> 5) & 63u) > ((uint32_t)(c >> 5) & 63u) ? ((o >> 5) & 63u) : ((uint32_t)(c >> 5) & 63u);
    b = (o & 31u) > (uint32_t)(c & 31u) ? (o & 31u) : (uint32_t)(c & 31u);
    cv_px[i] = swap16((uint16_t)(r << 11 | g << 5 | b));
}
static void ir_line(int32_t x0, int32_t y0, int32_t x1, int32_t y1, uint16_t c)
{
    int32_t dx = x1 > x0 ? x1 - x0 : x0 - x1, sx = x0 < x1 ? 1 : -1;
    int32_t dy = y1 > y0 ? y0 - y1 : y1 - y0, sy = y0 < y1 ? 1 : -1;
    int32_t err = dx + dy, guard = 600;
    while (guard--) {
        int32_t e2 = 2 * err;
        ir_plight(x0, y0, c);
        if (x0 == x1 && y0 == y1) break;
        if (e2 >= dy) { err += dy; x0 += sx; }
        if (e2 <= dx) { err += dx; y0 += sy; }
    }
}
static void ir_disc(int32_t cx, int32_t cy, int32_t r, uint16_t c)     /* filled, overwriting */
{
    int32_t dy, w;
    for (dy = -r; dy <= r; dy++) {
        for (w = r; w > 0 && w * w + dy * dy > r * r; w--)
            ;
        cv_rect(cx - w, cy + dy, 2 * w + 1, 1, c);
    }
}
/* a circle of radius r16 / 16 through 96 points, its radius moved by up to jit / 16 pixels of noise */
static void ir_circle(int32_t cx, int32_t cy, int32_t r16, int32_t jit, int32_t seed, uint16_t c)
{
    int32_t j, px = 0, py = 0;
    for (j = 0; j <= 96; j++) {
        int32_t a = j * IR_TURN / 96, rr = r16 + (jit ? ir_noise(j * 102, seed) * jit / 256 : 0);
        int32_t x = cx + ((rr * ir_cos(a) / 16 + 2048) >> 12), y = cy + ((rr * ir_sin(a) / 16 + 2048) >> 12);
        if (j) ir_line(px, py, x, y, c);
        px = x; py = y;
    }
}

/* one iris. hue: its colour (degrees); seed: its own texture; on: the fibres a note covers (bit k, n fibres);
 * prog: how far round the loop is (0 .. 1023, -1: not running); q8: its light (muted/soloed-away ones dimmer);
 * edge: the colour of the limbal line when it should not be the iris's own (recording: red), else 0 */
#define IR_MAXF 150u
static void ir_iris(int32_t cx, int32_t cy, int32_t r, int32_t hue, int32_t seed, const uint32_t *on, uint32_t n,
                    uint32_t steps, int32_t prog, uint32_t q8, uint16_t edge, int32_t big)
{
    int32_t r0 = r * 29 / 100, r1 = r * 94 / 100, top = -cv_oy, k, s, i;
    if (cy + r + 3 < top || cy - r - 3 >= top + (int32_t)cv_h) return;       /* not in this strip */
    for (k = 0; k < (int32_t)n; k++) {
        int32_t a = k * IR_TURN / (int32_t)n - 256, lit = on && (on[k >> 5] >> (k & 31) & 1u);
        int32_t played = prog >= 0 && k * IR_TURN / (int32_t)n < prog;
        int32_t reach = lit ? 192 + (ir_hash(k, seed * 7 + 1) + 256) * 64 / 512 : 90 + (ir_hash(k, seed * 7 + 2) + 256) * 90 / 512;
        int32_t h0 = hue + ir_noise(k * 179 + seed * 256, 5) * 28 / 256 + k * 40 / (int32_t)n;
        uint32_t al = lit ? (played ? 240u : 190u) : 160u;
        int32_t base = lit ? (played ? 60 : 46) : 30;
        int32_t px = cx + ((r0 * ir_cos(a) + 2048) >> 12), py = cy + ((r0 * ir_sin(a) + 2048) >> 12);
        for (s = 1; s <= (int32_t)steps; s++) {
            int32_t t = s * 256 / (int32_t)steps, rr, an, bn, x, y;
            if (t > reach) break;
            rr = r0 + (r1 - r0) * t / 256;
            an = a + (ir_noise(t * 3 + k * 95, seed + k) * 29 + ir_noise(t * 7, seed * 3 + k) * 10) / 256;
            bn = ir_noise(t * 5 + k * 333, seed + 77) * 39 / 50;                 /* brightness noise 39 */
            x = cx + ((rr * ir_cos(an) + 2048) >> 12); y = cy + ((rr * ir_sin(an) + 2048) >> 12);
            ir_line(px, py, x, y, ir_hsl(h0 + bn * 25 / 256, 92, base + bn * 22 / 256, al * q8 >> 8));
            px = x; py = y;
        }
    }
    /* the collarette: a ragged ring a third of the way out (71) */
    ir_circle(cx, cy, (r0 + (r1 - r0) * 30 / 100) * 16, r * 96 / 100, seed + 9, ir_hsl(hue + 40, 90, 62, 182u * q8 >> 8));
    /* the limbal line (48): a dim band, then a thin line */
    for (i = -1; i <= 2; i++) ir_circle(cx, cy, (r1 + i) * 16, 0, 0, ir_hsl(hue, 80, 30, 44u * q8 >> 8));
    ir_circle(cx, cy, r1 * 16, 0, 0, edge ? rw_dim(edge, 140u * q8 >> 8) : ir_hsl(hue + 15, 70, 45, 136u * q8 >> 8));
    /* the pupil: a dark rim tinted from the iris, then black */
    for (i = 3; i >= 0; i--) ir_disc(cx, cy, r0 * (100 - i * 6) / 100, ir_hsl(hue + i * 30, 90, 8 + i * 3, q8));
    ir_disc(cx, cy, r0 * 78 / 100, 0);
    /* where the loop is: a cream dot on the edge */
    if (prog >= 0) {
        int32_t a = prog - 256;
        ir_disc(cx + ((r1 * ir_cos(a) + 2048) >> 12), cy + ((r1 * ir_sin(a) + 2048) >> 12), big ? 2 : 1, edge ? edge : RW_CREAM);
    }
}

/* the colours of the layers, round the spectrum */
static const int16_t IR_HUE[8] = {0, 28, 52, 120, 172, 210, 250, 285};

/* the fibres of layer y that its notes cover: n fibres round the loop's len ticks */
static void ir_cover(const loop_t *lp, uint32_t y, uint32_t len, uint32_t n, uint32_t *on)
{
    uint32_t i, w;
    for (w = 0; w < (IR_MAXF + 31u) / 32u; w++) on[w] = 0;
    if (!len) return;
    for (i = 0; i < lp->n; i++) {
        uint32_t a, b, k;
        if (ev_layer(&lp->ev[i]) != y) continue;
        a = ev_at(&lp->ev[i]) % len * n / len;
        b = a + ev_len(&lp->ev[i]) * n / len;
        if (b > a + n - 1u) b = a + n - 1u;
        for (k = a; k <= b; k++) on[(k % n) >> 5] |= 1u << ((k % n) & 31u);
    }
}

/* the whole picture: the selected layer in the middle (120, 119) at radius 52, up to six moons of radius 17 on a
 * ring of 80 down the two sides (the strip is 52 .. 186: the state word is above it, the beat pips below) */
#define IR_CX 120
#define IR_CY 119
#define IR_R 52
#define IR_MOON 17
#define IR_ORBIT 80
/* the eight places on the ring, round from the bottom left, over the top, to the bottom right; and which of them a
 * number of moons takes (from the top down, then back into ring order) */
static const int16_t IR_SLOT[8] = {404, 478, 546, 620, 916, 990, 34, 108};
static const uint8_t IR_PICK[8] = {3, 4, 2, 5, 1, 6, 0, 7};
static void ir_draw(const loop_t *lp, uint32_t t, uint32_t len, int32_t prog, uint16_t edge)
{
    uint32_t on[(IR_MAXF + 31u) / 32u], nl = loop_layers(lp), sel = lay_sel[t], i, m = 0, list[7], slot[7];
    uint16_t mute = lay_mute[t], solo = lay_solo[t];
    if (sel >= nl) sel = nl ? nl - 1u : 0u;
#define IR_Q(y) ((solo ? (solo >> (y) & 1u) : !(mute >> (y) & 1u)) ? 256u : 70u)
    /* the moons: the layers nearest the selected one, at most six (the two lowest places would sit on the knob labels), in their order */
    {
        int32_t lo = (int32_t)sel - 1, hi = (int32_t)sel + 1;
        while (m < 6u && (lo >= 0 || hi < (int32_t)nl)) {
            if (hi < (int32_t)nl) list[m++] = (uint32_t)hi++;
            if (m < 6u && lo >= 0) list[m++] = (uint32_t)lo--;
        }
        for (i = 0; i < m; i++) slot[i] = IR_PICK[i];
        for (i = 1; i < m; i++) {                       /* both back into order */
            uint32_t v = list[i], w = slot[i], j = i, k = i;
            while (j && list[j - 1u] > v) { list[j] = list[j - 1u]; j--; }
            list[j] = v;
            while (k && slot[k - 1u] > w) { slot[k] = slot[k - 1u]; k--; }
            slot[k] = w;
        }
    }
    for (i = 0; i < m; i++) {
        int32_t a = IR_SLOT[slot[i]], y = (int32_t)list[i];
        int32_t x0 = IR_CX + ((IR_ORBIT * ir_cos(a) + 2048) >> 12), y0 = IR_CY + ((IR_ORBIT * ir_sin(a) + 2048) >> 12);
        ir_cover(lp, (uint32_t)y, len, 72u, on);
        ir_iris(x0, y0, IR_MOON, IR_HUE[y & 7], y * 13 + 1, on, 72u, 6u, prog, IR_Q(y), 0, 0);
    }
    if (nl) ir_cover(lp, sel, len, IR_MAXF, on);
    ir_iris(IR_CX, IR_CY, IR_R, nl ? IR_HUE[sel & 7] : 30, (int32_t)sel * 13 + 17, nl ? on : 0, IR_MAXF, 12u, prog,
            nl ? IR_Q(sel) : 150u, edge, 1);
#undef IR_Q
}
/* what the picture depends on, for the scene's key */
static uint32_t ir_key(const loop_t *lp, uint32_t t, int32_t prog, uint16_t edge)
{
    uint32_t h = 2166136261u, i;
    h = (h ^ (uint32_t)(prog < 0 ? 0xFFFF : prog >> 3)) * 16777619u;
    h = (h ^ (lay_sel[t] | (uint32_t)lay_mute[t] << 8 | (uint32_t)lay_solo[t] << 24)) * 16777619u;
    h = (h ^ edge ^ lp->n << 16) * 16777619u;
    for (i = 0; i < lp->n; i++) h = (h ^ (lp->ev[i].at | (uint32_t)lp->ev[i].len << 16)) * 16777619u;
    return h;
}
