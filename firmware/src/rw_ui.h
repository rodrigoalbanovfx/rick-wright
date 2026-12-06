/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Rodrigo Albano
 * Rick Wright - the screen, after the design in ui/rick_wright (UI_NOTES.md, render_ui.py): black, warm cream values
 * in the large font, muted labels, one accent per engine, the six-colour spectrum rule under the header. Only
 * rectangles, lines, pixels and the firmware's own text (gfx.c): no bitmaps, no fills behind text.
 *
 *   0..51     the header: the title (FONT_L, the engine's colour), the sound's name, a tag on the right, the spectrum
 *   52..187   four cards, 120 x 68 each: "1 LABEL", the value (FONT_L; FONT_S when it is longer than six characters),
 *             the unit in the accent. A card is one strip of its own: a knob turned sends 8,160 pixels, not a page
 *   188..219  the band: graphs of the sound's values (0.4, rw_curves.h), or two lines of text (the meter, a layer's
 *             hints)
 *   220..239  the footer: a rule and one centred line (a hint, the state, a message for 1.5 s)
 * The browser, the save dialog and the splash draw the design's own scenes in strips of at most 120 rows through
 * cv_oy, so a scene is written once in screen coordinates. rw_pages.h decides what is drawn and when; every strip is
 * sent only when its content changed (a key per strip). All of it runs in the main loop: the audio interrupt never
 * waits for the screen. */
#define RW_CREAM RGB(242, 236, 228)
#define RW_MUTED RGB(160, 160, 168)
#define RW_RULE RGB(48, 48, 56)
#define RW_RED RGB(240, 88, 88)
#define RW_ORANGE RGB(252, 164, 76)
#define RW_YELLOW RGB(244, 212, 100)
#define RW_GREEN RGB(124, 208, 152)
#define RW_BLUE RGB(104, 176, 236)
#define RW_VIOLET RGB(184, 140, 228)
static const uint16_t RW_SPECTRUM[6] = {RW_RED, RW_ORANGE, RW_YELLOW, RW_GREEN, RW_BLUE, RW_VIOLET};
/* the engines' colours (the design's): the poly voice has the Pad's blue until the Pad engine itself exists */
static const uint16_t RW_ENGINE_C[NENGINE] = {[EG_POLY] = RW_BLUE, [EG_LEAD] = RW_ORANGE, [EG_STRINGS] = RW_YELLOW, [EG_DRUMS] = RW_GREEN};

typedef struct {
    const char *label;
    char value[12], unit[12];
    int32_t v, max, bip, present;               /* (v, max, bip: the bar of the sequencer's and the mixer's small knobs) */
    int32_t plain;                              /* 1: no knob number before the label (a read-out); 2: and its value small */
} knob_view_t;

static uint32_t rw_hash(uint32_t h, const char *s)   /* FNV-1a over a string: the strips' keys */
{
    for (; s && *s; s++) h = (h ^ (uint8_t)*s) * 16777619u;
    return h * 16777619u + 1u;
}

static void rw_centre(int32_t y, const felucca_font_t *f, const char *s, uint16_t c)
{
    cv_text((240 - text_w(f, s)) / 2, y, f, s, c);
}

static void rw_polyline(const int16_t *xy, uint32_t n, uint16_t c)
{
    uint32_t i;
    for (i = 1; i < n; i++) cv_line(xy[2u * i - 2u], xy[2u * i - 1u], xy[2u * i], xy[2u * i + 1u], c);
}

/* a ring of 36 chords (rw_tables.h's cosine, 5 degree steps) */
static void rw_ring(int32_t cx, int32_t cy, int32_t r, uint16_t c)
{
    int32_t i, x0 = cx + r, y0 = cy;
    for (i = 2; i <= 72; i += 2) {
        int32_t x1 = cx + ((r * RW_COS[i % 72] + 128) >> 8), y1 = cy + ((r * RW_COS[(i + 54) % 72] + 128) >> 8);
        cv_line(x0, y0, x1, y1, c);
        x0 = x1; y0 = y1;
    }
}

static uint16_t rw_dim(uint16_t c, uint32_t q8)  /* a colour x q8 / 256 */
{
    return (uint16_t)(((c >> 11) * q8 >> 8) << 11 | (((c >> 5) & 63u) * q8 >> 8) << 5 | ((c & 31u) * q8 >> 8));
}

/* ---- (0.4) the prism takes part; (0.5) with the whole header for itself; (0.5.4) as its user wants it:
 * On the play page a prism stands at 139 .. 165 of the header and the title is drawn at three quarters of FONT_L.
 *   the comet   there is no beam line. A bright head with a tail of 24 pixels that fades to nothing travels from the
 *               screen's left edge, behind the title, into the prism and dies at its middle (152); ahead of the head
 *               and behind the tail the row is black. A round is 33 steps of 6 pixels (2 s at 60 ms a step)
 *   silence     nothing leaves the prism: no rays at all
 *   sound       when the comet arrives the six rays come out, their length and spread by the output's level (1..6),
 *               their ends flickering; they stay while there is sound. rw_pages.h sets the comet just
 *               before the prism at the first sound, so the rays are there within a fifth of a second
 *   after it    the rays shrink with the level and fade in four steps; the comet goes on alone
 * (0.5.7: the story below - rw_line_q - and the heart monitor's trace.)
 * Three strips, all views of one scene (1.33 us of SPI a pixel):
 *   the trace   72 x 13 at (167, 8): 936 pixels, 1.2 ms; eight times a second, in silence only
 *   the comet   153 x 3 at (0, 15), the title's rows and the prism's edge in it: 459 pixels, 0.6 ms; every 60 ms
 *   the rays    102 x 31 at (138, 0): 3,162 pixels, 4.2 ms; at a change of what they show (ten a second at most) and,
 *               while there is sound, every 200 ms for the flicker. Never sent in silence
 * Nothing here is in the audio path: rw_pages.h calls it from the main loop. */
#define RW_BEAM_Y 16
#define RW_BEAM_W 153                           /* the comet's strip: 0 .. 152, rows 15 .. 17 */
#define RW_FAN_X 138                            /* the prism's and the rays' strip: 138 .. 239, rows 0 .. 30 */
#define RW_FAN_W 102
#define RW_FAN_H 31
#define RW_HP_ROUND 198u                        /* the comet's round in pixels, and where it dies */
#define RW_HP_MID 152u
#define RW_ECG_X 167                            /* (0.5.7) the heart monitor's trace: 167 .. 238, rows 8 .. 20 */
#define RW_ECG_W 72
static int32_t rw_ray_lvl;                      /* the rays now: 0 none, 1 .. 6 (rw_pages.h: the pulse has arrived) */
static uint32_t rw_ray_dim = 256;               /* and their brightness, Q8 (the fade after the sound) */
/* (0.5.7) one story for both prisms, told by rw_pages.h:
 *   silence   one pulse: the comet from the left, through the prism, out as a heart monitor's trace (0.5.8, below)
 *   a key     a pulse is born at the left edge and runs to the prism in a fifth of a second; behind it the line
 *             stays. When it hits, the rainbow grows out of the prism
 *   playing   line and rainbow stay, the rainbow by the level
 *   let go    the rainbow fades, then the line draws back towards the left and thins into the comet, which goes on
 *   again     a key during the way back: the pulse runs on from where the line is */
static uint32_t rw_line_q;                      /* 0: the comet; else the line from the left edge, its head at q/256 of the way to the prism */
static uint32_t rw_line_floor = 256;            /* the line's brightness at its start, Q8 (256: solid; 0: a comet's tail) */
static uint32_t rw_ray_grow = 256;              /* the rays' length as they come out, Q8 */
/* (0.5.8) silence: ONE pulse travels. It comes in white and straight from the left (the comet), goes through the
 * prism, and comes out as a heart monitor's pen: flat, a small P - QRS - T, flat, its trail fading behind it, in
 * white with a little cyan (the light the glass gave it). When pen and trail have left at the right edge, a pause,
 * and a new comet is born at the left. Never both at once: rw_idle_side says where the pulse is */
#define RW_ECG_N 92u
#define RW_ECG_TRAIL 44u                        /* the trail's length in columns */
#define RW_ICE RGB(196, 240, 248)
static int8_t rw_ecg_y[RW_ECG_N];
static uint32_t rw_idle_side;                   /* 0: the comet on the left, 1: the trace on the right, 2: the pause */
static uint32_t rw_idle_t, rw_ecg_pen, rw_ecg_seed = 0x1D872B41u, rw_ecg_wait = 9, rw_ecg_at = 255, rw_ecg_gain = 6, rw_ecg_low;
static void rw_ecg_step(uint32_t n)             /* the pen three columns on */
{
    static const int8_t BEAT[14] = {1, 2, 1, 0, 0, -1, 8, -3, 0, 0, 1, 2, 2, 1};   /* P; Q R S (in eighths of the height); T */
    uint32_t k;
    for (k = 0; k < 3u; k++) {
        int32_t y = 0;
        if (rw_ecg_at < 14u) {
            y = BEAT[rw_ecg_at];
            if (rw_ecg_at >= 5u && rw_ecg_at <= 7u) y = y * (int32_t)rw_ecg_gain / 8;
            else if (rw_ecg_low && y > 1) y = 1;    /* (some beats: P and T flatter) */
            rw_ecg_at++;
        } else if (!rw_ecg_wait--) {
            rw_ecg_seed = rw_ecg_seed * 1664525u + 1013904223u;
            rw_ecg_at = 0; rw_ecg_wait = 14u + (rw_ecg_seed >> 16) % 15u; rw_ecg_gain = 5u + (rw_ecg_seed >> 24) % 4u; rw_ecg_low = rw_ecg_seed >> 29 & 1u;
        }
        if (rw_ecg_pen < n && rw_ecg_pen < RW_ECG_N) rw_ecg_y[rw_ecg_pen] = (int8_t)y;
        rw_ecg_pen++;
    }
}
/* the idle pulse one step on. *ph: the comet's step (6 pixels each); end: the prism's middle; n: the trace's columns.
 * Returns the strip to send: 0 the comet's, 1 the trace's, 2 none */
static uint32_t rw_idle_step(uint32_t *ph, uint32_t end, uint32_t n, uint32_t now)
{
    if (rw_idle_side == 0u) {
        if (now - rw_idle_t < 50u) return 2;
        rw_idle_t = now; (*ph)++;
        if (*ph * 6u >= end + 30u) {            /* head and tail are inside the glass: out on the other side */
            rw_ecg_seed = rw_ecg_seed * 1664525u + 1013904223u;
            rw_idle_side = 1; rw_ecg_pen = 0; rw_ecg_at = 255; rw_ecg_wait = 5u + (rw_ecg_seed >> 16) % 14u;
        }
        return 0;
    }
    if (rw_idle_side == 1u) {
        if (now - rw_idle_t < 60u) return 2;
        rw_idle_t = now; rw_ecg_step(n);
        if (rw_ecg_pen >= n + RW_ECG_TRAIL) {   /* the trail has left too: a pause of 0.1 .. 0.4 s */
            rw_ecg_seed = rw_ecg_seed * 1664525u + 1013904223u;
            rw_idle_side = 2; rw_idle_t = now + 100u + (rw_ecg_seed >> 16) % 300u;
        }
        return 1;
    }
    if ((int32_t)(now - rw_idle_t) >= 0) { rw_idle_side = 0; *ph = 0; rw_idle_t = now; }
    return 2;
}
static void rw_ecg(int32_t ox, int32_t x0, int32_t y, uint32_t n)
{
    uint32_t c;
    if (rw_idle_side != 1u || rw_line_q) return;
    for (c = 0; c < n && c < rw_ecg_pen; c++) {
        uint32_t d = rw_ecg_pen - 1u - c, b;
        int32_t v = rw_ecg_y[c], w = c ? rw_ecg_y[c - 1u] : v, a;
        if (d >= RW_ECG_TRAIL) continue;
        b = d < 3u ? 200u : 16u + (RW_ECG_TRAIL - d) * 104u / RW_ECG_TRAIL;   /* the pen's point, then the trail */
        for (a = v < w ? v : w; a <= (v < w ? w : v); a++)   /* (joined to the column before: a line, not dots) */
            if (a == v || (a != w)) cv_pset(x0 + (int32_t)c - ox, y - a, rw_dim(RW_ICE, b));
    }
}
/* the light on its row: the comet in silence, or the line with the pulse at its head */
static void rw_comet(int32_t ox, int32_t y, int32_t head, int32_t end, int32_t level);
static void rw_beam(int32_t ox, int32_t y, int32_t end, int32_t level, uint32_t ph, uint32_t round)
{
    int32_t x, head = end * (int32_t)rw_line_q >> 8;
    (void)round;
    if (!rw_line_q) { if (!rw_idle_side) rw_comet(ox, y, (int32_t)(ph * 6u), end, level); return; }
    for (x = 0; x <= head; x++) {
        uint32_t b = rw_line_floor + (256u - rw_line_floor) * (uint32_t)x / (uint32_t)(head ? head : 1);
        cv_pset(x - ox, y, rw_dim(RW_CREAM, x + 6 > head ? b : b * 168u >> 8));   /* the pulse: the last six, full */
    }
    if (level > 2 || rw_line_q < 256u)          /* the pulse on its way, or loud: a halo */
        for (x = head - 4; x <= head; x++)
            if (x >= 0) { cv_pset(x - ox, y - 1, rw_dim(RW_CREAM, 70)); cv_pset(x - ox, y + 1, rw_dim(RW_CREAM, 70)); }
}
/* text at num/16 of a font's size: every pixel is the mean of the source pixels it covers, weighed by the area
 * (an exact box filter; 12: three quarters, the header's engine name; 11 and 13: the browser's number and name, 22
 * and 26 pixels from the 32-pixel font). Returns the end x.
 * rw_text_clear: instead of the glyphs, black over each of their pixels and the eight around it (what is behind
 * the text stops one pixel short of the letters).
 * rw_text_firm: the coverage is stretched (3/15 and less: nothing; 12/15 and more: full), which keeps the strokes
 * of the sizes that are no simple fraction from going grey */
static uint32_t rw_text_clear, rw_text_firm;
static int32_t rw_text_n16(int32_t x, int32_t y, const felucca_font_t *f, const char *s, uint16_t c, uint32_t num)
{
    uint16_t ramp[16];
    uint32_t r = c >> 11, g = (c >> 5) & 63u, b = c & 31u, a, adv = 0;
    for (a = 0; a < 16u; a++)
        ramp[a] = (uint16_t)(((r * a / 15u) << 11) | ((g * a / 15u) << 5) | (b * a / 15u));
    for (; *s; s++) {
        uint32_t gi = glyph(f, (uint8_t)*s), w = f->bw[gi], bpr = (w + 1u) / 2u, dw = (w * num + 15u) / 16u, dh = (f->h * num + 15u) / 16u, dx, dy;
        const uint8_t *gd = f->data + f->off[gi];
        int32_t px = x + (int32_t)(adv * num / 16u) - (int32_t)(f->pad * num / 16u);
        for (dy = 0; dy < dh; dy++)
            for (dx = 0; dx < dw; dx++) {
                uint32_t acc = 0, i, j;         /* in 1/num of a source pixel: this one covers 16 dx .. 16 dx + 16 */
                for (j = 16u * dy / num; j * num < 16u * dy + 16u && j < f->h; j++) {
                    uint32_t y0 = j * num > 16u * dy ? j * num : 16u * dy, y1 = j * num + num < 16u * dy + 16u ? j * num + num : 16u * dy + 16u;
                    for (i = 16u * dx / num; i * num < 16u * dx + 16u && i < w; i++) {
                        uint32_t x0 = i * num > 16u * dx ? i * num : 16u * dx, x1 = i * num + num < 16u * dx + 16u ? i * num + num : 16u * dx + 16u;
                        uint32_t v = gd[j * bpr + i / 2u];
                        v = (i & 1u) ? (v & 15u) : (v >> 4);
                        acc += v * (x1 - x0) * (y1 - y0);
                    }
                }
                acc = (acc + 128u) >> 8;
                if (rw_text_firm) acc = acc <= 3u ? 0u : acc >= 12u ? 15u : ((acc - 3u) * 15u + 4u) / 9u;
                if (acc && rw_text_clear) cv_rect(px + (int32_t)dx - 1, y + (int32_t)dy - 1, 3, 3, C_BLACK);
                else if (acc) cv_pset(px + (int32_t)dx, y + (int32_t)dy, ramp[acc > 15u ? 15u : acc]);
            }
        adv += f->adv[gi];
    }
    return x + (int32_t)(adv * num / 16u);
}
static int32_t rw_text34(int32_t x, int32_t y, const felucca_font_t *f, const char *s, uint16_t c) { return rw_text_n16(x, y, f, s, c, 12); }
/* a comet on row y: its head at `head`, 24 pixels of tail fading to black, nothing drawn past `end` (where it dies) */
static void rw_comet(int32_t ox, int32_t y, int32_t head, int32_t end, int32_t level)
{
    int32_t x;
    uint16_t top = level ? RW_CREAM : rw_dim(RW_CREAM, 190);
    for (x = head - 23; x <= head && x <= end; x++)
        if (x >= 0) cv_pset(x - ox, y, rw_dim(top, (uint32_t)(x - (head - 23)) * 11u + 3u));
    if (level > 2)                              /* loud: the head has a halo */
        for (x = head - 4; x <= head && x <= end; x++)
            if (x >= 0) { cv_pset(x - ox, y - 1, rw_dim(RW_CREAM, 70)); cv_pset(x - ox, y + 1, rw_dim(RW_CREAM, 70)); }
}
/* the header's scene: the comet, the title over it, the prism, the rays. ox: the canvas's left edge on the screen */
static void rw_hp_scene(int32_t ox, const char *title, uint16_t tc, int32_t level, uint32_t ph)
{
    int32_t i;
    uint16_t c = level || rw_line_q ? RW_CREAM : RW_MUTED;
    rw_beam(ox, RW_BEAM_Y, (int32_t)RW_HP_MID, level, ph, RW_HP_ROUND);
    if (!ox) {                                  /* (0.5.8) the beam passes behind the engine's name: a pixel of black around the letters */
        rw_text_clear = 1; rw_text34(12, 5, &FONT_L, title, tc); rw_text_clear = 0;
        rw_text34(12, 5, &FONT_L, title, tc);
    }
    rw_ecg(ox, RW_ECG_X, RW_BEAM_Y, RW_ECG_W);
    cv_line(152 - ox, 2, 139 - ox, 27, c);
    cv_line(139 - ox, 27, 165 - ox, 27, c);
    cv_line(165 - ox, 27, 152 - ox, 2, c);
    for (i = 0; i < 6 && rw_ray_lvl; i++) {
        uint32_t r = (ph * 2654435761u + (uint32_t)i * 40503u) * 2246822519u >> 16;   /* this step's flicker */
        int32_t len = ((16 + rw_ray_lvl * 10 + (int32_t)(r % 5u) - 2) * (int32_t)rw_ray_grow) >> 8;
        uint16_t rc = rw_dim(rw_dim(RW_SPECTRUM[i], 196u + (r >> 4) % 61u), rw_ray_dim);
        int32_t y1 = RW_BEAM_Y + len / 16 + ((2 * i - 5) * len) / 52;
        cv_line(160 - ox, RW_BEAM_Y + (i > 2), 160 + len - ox, y1, rc);
        if (rw_ray_lvl > 1) cv_line(166 - ox, RW_BEAM_Y + (i > 2) + 1, 160 + len - ox, y1 + 1, rc);   /* a second row: the ray has body */
    }
}
static void rw_prism_beam(const char *title, uint16_t tc, int32_t level, uint32_t ph)
{
    cv_begin(RW_BEAM_W, 3, C_BLACK);
    cv_oy = -(RW_BEAM_Y - 1);
    rw_hp_scene(0, title, tc, level, ph);
    cv_oy = 0;
    cv_blit(0, RW_BEAM_Y - 1);
}
static void rw_prism_ecg(const char *title, uint16_t tc, int32_t level, uint32_t ph)   /* (0.5.7) the trace alone: 72 x 13 */
{
    cv_begin(RW_ECG_W, 13, C_BLACK);
    cv_oy = -(RW_BEAM_Y - 8);
    rw_hp_scene(RW_ECG_X, title, tc, level, ph);
    cv_oy = 0;
    cv_blit(RW_ECG_X, RW_BEAM_Y - 8);
}
static void rw_prism_fan(const char *title, uint16_t tc, int32_t level, uint32_t ph)
{
    cv_begin(RW_FAN_W, RW_FAN_H, C_BLACK);
    rw_hp_scene(RW_FAN_X, title, tc, level, ph);
    cv_blit(RW_FAN_X, 0);
}

/* The spectrum rule under the header answers a knob: the segment of the card's colour swells to four rows, the knob's
 * quarter of it (1 2 3 4, left to right) turns cream, the other five colours step back; then it fades in three steps
 * (level 3, 2, 1; 0 = at rest). The rule alone is a strip of 240 x 4: 960 pixels, 1.3 ms of SPI per step. seg -1: no
 * segment has the card's colour (cream, grey): the rule stays at rest */
static void rw_rule(int32_t seg, uint32_t knob, uint32_t level)
{
    static const uint16_t DIM[4] = {256, 208, 160, 112};
    int32_t i;
    if (seg < 0) level = 0;
    cv_begin(240, 4, C_BLACK);
    for (i = 0; i < 6; i++) {
        if (level && i == seg) cv_rect(i * 40, 0, 40, level > 1u ? 4 : 3, RW_SPECTRUM[i]);
        else cv_rect(i * 40, 0, 40, 2, level ? rw_dim(RW_SPECTRUM[i], DIM[level & 3u]) : RW_SPECTRUM[i]);
    }
    if (level > 1u) cv_rect(seg * 40 + (int32_t)(knob & 3u) * 10, 0, 10, 4, RW_CREAM);
    cv_blit(0, 48);
}

/* prism: -1 none, else the level its rays show (the play page: the title smaller, the beam behind it), at step ph;
 * -2: no prism and the title in the small font (0.5.2: the browser's PRESETS) */
static int32_t rw_hdr_dots = -1;                /* (0.10) the play page: which of its four sets of knobs (-1: no dots) */
static void rw_header(const char *title, uint16_t tc, const char *sub, const char *tag, int32_t prism, uint32_t ph)
{
    uint32_t i;
    cv_begin(240, 52, C_BLACK);
    if (prism >= 0) rw_hp_scene(0, title, tc, prism, ph);
    else if (prism == -2) cv_text(12, 12, &FONT_S, title, tc);
    else cv_text(12, 2, &FONT_L, title, tc);
    cv_text(12, 32, &FONT_S, sub, RW_CREAM);
    if (tag && tag[0]) cv_text(228 - text_w(&FONT_S, tag), 32, &FONT_S, tag, RW_MUTED);
    /* four small dots between the name and the tag, under the prism's strips: the set in the title's colour */
    for (i = 0; i < 4u && rw_hdr_dots >= 0; i++) cv_rect(126 + (int32_t)i * 8, 37, 4, 4, (int32_t)i == rw_hdr_dots ? tc : RW_RULE);
    for (i = 0; i < 6u; i++) cv_rect((int32_t)i * 40, 48, 40, 2, RW_SPECTRUM[i]);
    cv_blit(0, 0);
}

#define RW_CARD_H 50                            /* (0.13: 68 before; the band below them is 68 rows now, 32 before) */
#define RW_BAND_Y 52                            /* (0.14) the band right under the header's spectrum, the cards under it */
#define RW_CARDS_Y (220 - 2 * RW_CARD_H)        /* the cards sit on the footer's rule: rows 120..219 */
/* card i (0..3): left / right, upper / lower. The rule between the columns belongs to the right-hand cards */
static void rw_card(uint32_t i, const knob_view_t *k, uint16_t accent)
{
    int32_t r = (int32_t)(i / 2u), uw = k->unit[0] ? (int32_t)text_w(&FONT_S, k->unit) + 4 : 0;
    cv_begin(120, RW_CARD_H, C_BLACK);
    if (i & 1u) cv_rect(0, r ? 0 : 5, 1, r ? RW_CARD_H - 1 : RW_CARD_H - 5, RW_RULE);   /* (the screen's rows 125..219) */
    if (k->present) {
        char lab[16];
        uint32_t n = 0, j;
        int32_t x;
        if (!k->plain) { lab[n++] = (char)('1' + i); lab[n++] = ' '; }
        for (j = 0; k->label[j] && n < sizeof lab - 1u; j++) lab[n++] = k->label[j];
        lab[n] = 0;
        cv_text(12, 2, &FONT_S, lab, RW_MUTED);
        /* (0.13) the unit at the right of the number, on its baseline: the cards are lower, the band taller */
        if (k->plain != 2 && (int32_t)text_w(&FONT_L, k->value) + uw <= 104) { cv_text(12, 17, &FONT_L, k->value, RW_CREAM); x = 12 + (int32_t)text_w(&FONT_L, k->value) + 4; }
        else { cv_text(12, 24, &FONT_S, k->value, RW_CREAM); x = 12 + (int32_t)text_w(&FONT_S, k->value) + 4; }
        if (k->unit[0]) cv_text(x, 31, &FONT_S, k->unit, accent);
    }
    cv_blit((i & 1u) * 120u, (uint32_t)RW_CARDS_Y + (uint32_t)r * RW_CARD_H);
}

/* the band as text: one line where the design has its line (row 199), or two centred lines (a layer's hints) */
static void rw_band(const char *l1, uint16_t c1, const char *l2, uint16_t c2)
{
    cv_begin(240, 32, C_BLACK);
    if (l2) { rw_centre(0, &FONT_S, l1, c1); rw_centre(16, &FONT_S, l2, c2); }
    else cv_text(12, 11, &FONT_S, l1, c1);
    cv_blit(0, 188);
}

#ifdef RW_HOST                                 /* (the host build names a text that leaves the screen) */
static void host_fits(int32_t x, int32_t w, const char *s) { if (x < 0 || x + w > 240) printf("OVERFLOW x %d w %d '%s'\n", (int)x, (int)w, s); }
#else
#define host_fits(x, w, s) ((void)0)
#endif
static void rw_footer(const char *s, uint16_t c)
{
    host_fits((240 - text_w(&FONT_S, s)) / 2, text_w(&FONT_S, s), s);
    cv_begin(240, 20, C_BLACK);
    cv_rect(12, 0, 216, 1, RW_RULE);
    rw_centre(3, &FONT_S, s, c);
    cv_blit(0, 220);
}

/* (0.5.2) the browser's hints: one line, FONT_S at three quarters (6 pixels a character: 39 fit) */
static void rw_footer_small(const char *s, uint16_t c)
{
    host_fits((240 - text_w(&FONT_S, s) * 3 / 4) / 2, text_w(&FONT_S, s) * 3 / 4, s);
    cv_begin(240, 20, C_BLACK);
    cv_rect(12, 0, 216, 1, RW_RULE);
    rw_text34((240 - text_w(&FONT_S, s) * 3 / 4) / 2, 5, &FONT_S, s, c);
    cv_blit(0, 220);
}

/* a scene written in screen coordinates, sent as strips of rows y0 .. y0 + h - 1 (h <= 120) */
#define RW_STRIP(y0, h, scene) do { cv_begin(240, (h), C_BLACK); cv_oy = -(int32_t)(y0); scene; cv_oy = 0; cv_blit(0, (y0)); } while (0)

#define RW_MIDDOT "\xB7"                       /* FONT_S's middle dot (gfx.c glyph) */
#define RW_TAGLINE APP_NAME " " RW_MIDDOT " AN FM-1 TRIBUTE"   /* the splash's subtitle: the one place to reword it */
/* ---- the splash: the name, a prism with its beam and spectrum, a ringed moon, a few stars. Our own line art */
#define RW_BYLINE "BY ARCTECTO"
static void rw_splash_scene(void)
{
    static const int16_t BEAM[6] = {91, 123, 118, 132, 137, 131}, PRISM[8] = {111, 84, 76, 158, 151, 158, 111, 84};
    static const uint8_t STAR[6][2] = {{27, 87}, {55, 105}, {166, 76}, {181, 164}, {39, 160}, {226, 197}};
    int32_t i, dy;
    rw_centre(6, &FONT_S, "FM-1 / OPEN FIRMWARE", RW_MUTED);
    rw_centre(30, &FONT_L, APP_NAME, RW_CREAM);
    for (i = 122; i < 125; i++) cv_line(0, i, 91, i, RW_CREAM);
    rw_polyline(BEAM, 3, RW_CREAM);
    for (i = 5; i >= 0; i--)
        for (dy = 0; dy < 3; dy++) cv_line(132, 129 + dy, 239, 106 + i * 14 + dy, RW_SPECTRUM[i]);
    rw_polyline(PRISM, 4, RW_CREAM);
    cv_line(111, 91, 84, 151, RW_RULE);
    rw_ring(202, 79, 10, RW_MUTED);
    rw_ring(202, 79, 13, RW_RULE);
    for (i = 0; i < 6; i++) cv_pset(STAR[i][0], STAR[i][1], RW_MUTED);
    rw_centre(183, &FONT_S, RW_TAGLINE, RW_CREAM);
    rw_centre(202, &FONT_S, "FIRMWARE " APP_VER " / GPL-3.0", RW_MUTED);
    cv_line(12, 220, 227, 220, RW_RULE);
    host_fits((240 - text_w(&FONT_S, RW_BYLINE) * 3 / 4) / 2, text_w(&FONT_S, RW_BYLINE) * 3 / 4, RW_BYLINE);
    rw_text34((240 - text_w(&FONT_S, RW_BYLINE) * 3 / 4) / 2, 225, &FONT_S, RW_BYLINE, RW_MUTED);   /* (0.9.2) in the hints' size */
}

static void rw_splash(void)
{
    uint32_t t0 = fm1_ms;
    lcd_fill(0, 0, 240, 240, C_BLACK);
    RW_STRIP(0, 120, rw_splash_scene());
    RW_STRIP(120, 120, rw_splash_scene());
    while (fm1_ms - t0 < 2400u) platform_poll();     /* it stands for a while: 2.4 s from power-on */
}

/* ---- the browser's body (rows 52..219): the pending slot large, its engine, its two neighbours, the rail */
typedef struct {
    char num[4], name[SOUND_NAME + 2];
    const char *engine, *state;                 /* state: PREVIEW, or LOADED when it is the sound that plays */
    char prev[SOUND_NAME + 6], next[SOUND_NAME + 6];
    uint16_t accent;
    uint32_t pos, count;                        /* the slot's place in its bank, the bank's size: the rail */
    int32_t plvl; uint32_t pph;                 /* (0.5.2) the ornament: its level 0..6 and the animation's step */
} rw_browser_t;
/* (0.5.2) The browser's page, as drawn on the unit's own screen by its user:
 *   58..79    the number (0.6: FONT_L at 11/16, 22 pixels) and, on one line beside it, the engine and PREVIEW / LOADED
 *   84..109   the sound's name (0.6: FONT_L at 13/16, 26 pixels, in the middle of the page)
 *   127..171  the page's ornament (0.6: half way between the name and the rule, and in the page's middle): a prism in the middle and, when something sounds, the spectrum fanned out to the
 *             rail - filled bands that fade towards their end
 *   190..211  the rule in the engine's colour; under it one line (0.5.7): the sound before on the left, the sound
 *             after on the right, their names alone
 *   220..239  the hints on one line (FONT_S at three quarters)
 * (0.5.4) The ornament behaves as the header's: no beam line, a comet from the left edge that dies at the prism's
 * middle (120), a round of 25 steps (1.5 s); nothing leaves the prism in silence; with sound the fan comes out when
 * the comet arrives, its length by the level, a wave of light running out along it; after the sound it shrinks and
 * fades. Two strips, views of one scene:
 *   the comet  121 x 3 at (0, 148): 363 pixels, 0.5 ms of SPI; every 50 ms
 *   the fan    124 x 45 at (104, 127): 5,580 pixels, 7.4 ms; at a change of what it shows or, while there is sound,
 *              for the wave - never more often than every 100 ms, never in a pass that sent anything else, never
 *              in silence
 * All of it from the main loop (rw_pages.h). */
#define RW_BO_Y 149                             /* the comet's row */
#define RW_BO_FX 104                            /* the fan's strip */
#define RW_BO_FY 127
#define RW_BO_FW 124
#define RW_BO_FH 45
#define RW_BO_ROUND 150u
#define RW_BO_MID 120u
#define RW_BO_EX 146                            /* (0.5.7) the trace: 146 .. 227, rows 141 .. 153 */
#define RW_BO_EW 82
static void rw_bo_scene(int32_t ox, int32_t level, uint32_t ph)
{
    int32_t i, dd, len = rw_ray_lvl ? ((16 + rw_ray_lvl * 13) * (int32_t)rw_ray_grow) >> 8 : 0;   /* 29 .. 94 pixels */
    uint16_t c = level || rw_line_q ? RW_CREAM : RW_MUTED;
    rw_beam(ox, RW_BO_Y, (int32_t)RW_BO_MID, level, ph, RW_BO_ROUND);
    rw_ecg(ox, RW_BO_EX, RW_BO_Y, RW_BO_EW);
    for (i = 0; i < 6 && len; i++)              /* inside the glass the light opens already */
        cv_line(121 - ox, RW_BO_Y, 131 - ox, RW_BO_Y - 2 + i, rw_dim(RW_SPECTRUM[i], 120u * rw_ray_dim >> 8));
    cv_line(120 - ox, RW_BO_Y - 21, 97 - ox, RW_BO_Y + 19, c);   /* (0.6) in the page's middle */
    cv_line(97 - ox, RW_BO_Y + 19, 143 - ox, RW_BO_Y + 19, c);
    cv_line(143 - ox, RW_BO_Y + 19, 120 - ox, RW_BO_Y - 21, c);
    for (dd = 0; dd < len; dd++) {              /* the fan, column by column: six bands, wider and fainter with the way */
        int32_t x = 133 + dd - ox, top = RW_BO_Y - 2 - dd / 10, w = 6 + (dd * 26) / 100;
        uint32_t fade = 256u - (uint32_t)dd * 150u / (uint32_t)len;
        uint32_t wave = ((uint32_t)dd + 400u - ph * 5u % 40u) % 40u;   /* a crest every 40 pixels, moving out */
        wave = wave < 20u ? wave : 40u - wave;  /* 0 .. 20 */
        fade = (fade * (216u + wave * 2u) >> 8) * rw_ray_dim >> 8;
        for (i = 0; i < 6; i++) {
            int32_t y0 = top + (w * i) / 6, y1 = top + (w * (i + 1)) / 6;
            cv_rect(x, y0, 1, y1 > y0 ? y1 - y0 : 1, rw_dim(RW_SPECTRUM[i], fade));
        }
    }
}
static void rw_bo_beam_strip(int32_t level, uint32_t ph)
{
    cv_begin(RW_BO_MID + 1u, 3, C_BLACK);
    cv_oy = -(RW_BO_Y - 1);
    rw_bo_scene(0, level, ph);
    cv_oy = 0;
    cv_blit(0, RW_BO_Y - 1);
}
static void rw_bo_ecg_strip(int32_t level, uint32_t ph)   /* (0.5.7) the trace alone: 90 x 13, 1,170 pixels, 1.6 ms */
{
    cv_begin(RW_BO_EW, 13, C_BLACK);
    cv_oy = -(RW_BO_Y - 8);
    rw_bo_scene(RW_BO_EX, level, ph);
    cv_oy = 0;
    cv_blit(RW_BO_EX, RW_BO_Y - 8);
}
static void rw_bo_fan_strip(int32_t level, uint32_t ph)
{
    cv_begin(RW_BO_FW, RW_BO_FH, C_BLACK);
    cv_oy = -RW_BO_FY;
    rw_bo_scene(RW_BO_FX, level, ph);
    cv_oy = 0;
    cv_blit(RW_BO_FX, RW_BO_FY);
}
static void rw_browser_scene(const rw_browser_t *b)
{
    char l[24];
    uint32_t n = 0, i;
    for (i = 0; b->engine[i] && n < 8u; i++) l[n++] = b->engine[i];
    l[n++] = ' '; l[n++] = (char)0xB7; l[n++] = ' ';
    for (i = 0; b->state[i] && n < sizeof l - 1u; i++) l[n++] = b->state[i];
    l[n] = 0;
    rw_text_firm = 1;                           /* (0.6) the number at 22 pixels, the name at 26 and in the middle */
    rw_text_n16(12, 58, &FONT_L, b->num, b->accent, 11);
    rw_text_n16(120 - (int32_t)(slen(b->name) * 13u) / 2, 84, &FONT_L, b->name, RW_CREAM, 13);
    rw_text_firm = 0;
    n = (uint32_t)cv_text(56, 62, &FONT_S, b->engine, b->accent);
    cv_text((int32_t)n, 62, &FONT_S, l + slen(b->engine), RW_MUTED);
    rw_bo_scene(0, b->plvl, b->pph);
    cv_line(12, 190, 227, 190, b->accent);
    for (i = 0; i < 12u && b->prev[i]; i++) l[i] = b->prev[i];   /* a half each, twelve characters at most */
    l[i] = 0;
    cv_text(12, 195, &FONT_S, l, RW_MUTED);
    for (i = 0; i < 12u && b->next[i]; i++) l[i] = b->next[i];
    l[i] = 0;
    cv_text(228 - text_w(&FONT_S, l), 195, &FONT_S, l, RW_MUTED);
    cv_line(231, 58, 231, 210, RW_RULE);
    cv_rect(230, 58 + (int32_t)(b->count > 1u ? b->pos * 141u / (b->count - 1u) : 0u), 3, 12, b->accent);
}
static void rw_browser(const rw_browser_t *b)
{
    RW_STRIP(52, 84, rw_browser_scene(b));
    app_idle();                                 /* (the keys and MIDI between the two strips) */
    RW_STRIP(136, 84, rw_browser_scene(b));
}

/* ---- the save dialog's body: the destination, the name; the field in focus has a rule under it */
typedef struct {
    char dest[4], name[SOUND_NAME + 1];
    const char *bank, *there, *hint;            /* the destination's bank, what is in that slot now, the line of help */
    uint32_t field, cursor;                     /* 0: the destination, 1: the name, at this character */
} rw_save_t;
static void rw_save_scene(const rw_save_t *s)
{
    char l[32];
    uint32_t n = 0, i;
    static const char D[] = "DESTINATION / ";
    for (i = 0; D[i]; i++) l[n++] = D[i];
    for (i = 0; s->bank[i] && n < sizeof l - 1u; i++) l[n++] = s->bank[i];
    l[n] = 0;
    cv_text(12, 59, &FONT_S, l, RW_MUTED);
    cv_text(12, 79, &FONT_L, s->dest, RW_CREAM);
    cv_text(76, 88, &FONT_S, s->there, RW_MUTED);
    cv_text(12, 120, &FONT_S, "NAME", RW_MUTED);
    cv_text(12, 140, &FONT_L, s->name, RW_CREAM);
    if (!s->field) cv_line(12, 112, 59, 112, RW_YELLOW);
    else {                                      /* (the font is proportional: the rule sits under the character itself) */
        char pre[SOUND_NAME + 1], ch[2] = {s->name[s->cursor], 0};
        int32_t x0, w;
        for (i = 0; i < s->cursor; i++) pre[i] = s->name[i];
        pre[i] = 0;
        x0 = 12 + text_w(&FONT_L, pre); w = text_w(&FONT_L, ch);
        cv_line(x0, 174, x0 + (w > 3 ? w - 2 : 8), 174, RW_YELLOW);
    }
    cv_text(12, 182, &FONT_S, s->hint, RW_MUTED);
    cv_text(12, 201, &FONT_S, "SAVE AGAIN TO CONFIRM", RW_YELLOW);
}
static void rw_save(const rw_save_t *s)
{
    RW_STRIP(52, 84, rw_save_scene(s));
    app_idle();
    RW_STRIP(136, 84, rw_save_scene(s));
}
