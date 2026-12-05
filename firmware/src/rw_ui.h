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
 * cv_oy, so a scene is written once in screen coordinates. obervave.c decides what is drawn and when; every strip is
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
static const uint16_t RW_ENGINE_C[NENGINE] = {[ENG_CLASSIC] = RW_BLUE, [ENG_LEAD] = RW_ORANGE, [ENG_STRINGS] = RW_YELLOW, [ENG_DRUMS] = RW_GREEN};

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

/* a ring of 36 chords (obv_tables.h's cosine, 5 degree steps) */
static void rw_ring(int32_t cx, int32_t cy, int32_t r, uint16_t c)
{
    int32_t i, x0 = cx + r, y0 = cy;
    for (i = 2; i <= 72; i += 2) {
        int32_t x1 = cx + ((r * COS_Q8[i % 72] + 128) >> 8), y1 = cy + ((r * COS_Q8[(i + 54) % 72] + 128) >> 8);
        cv_line(x0, y0, x1, y1, c);
        x0 = x1; y0 = y1;
    }
}

static uint16_t rw_dim(uint16_t c, uint32_t q8)  /* a colour x q8 / 256 */
{
    return (uint16_t)(((c >> 11) * q8 >> 8) << 11 | (((c >> 5) & 63u) * q8 >> 8) << 5 | ((c & 31u) * q8 >> 8));
}

/* ---- (0.4) the prism takes part; (0.5) with the whole header for itself.
 * On the play page a beam enters at the screen's left edge, runs level BEHIND the title (which is drawn at three
 * quarters of FONT_L to leave it room), meets the prism at 145 and leaves it as six rays to the right edge.
 *   silence   the beam grey and no rays - until the beam's bright stretch reaches the prism: then a short burst of
 *             small rays that fades, once per round of the stretch (0.5.2; 0.5 had a standing stub)
 *   sound     the beam cream, brighter with the level (1..6); the rays longer and wider with it
 *   alive     a brighter stretch travels along the beam, left to right, and the rays' ends flicker a pixel or two
 * It is drawn as two strips of their own, so the motion costs little SPI (1.33 us a pixel):
 *   the beam   144 x 3 at (0, 15), with the title's rows in it: 432 pixels, 0.6 ms; a step every 60 ms. It ends at
 *              the prism's left face (0.5.2): right of the prism there are only the rays
 *   the fan    102 x 31 at (138, 0): 3,162 pixels, 4.2 ms; at a change of level (ten a second at most, as 0.4) and,
 *              while there is sound, every 200 ms for the flicker; in silence the burst's eight steps and the one
 *              that clears it, every two seconds
 * Nothing here is in the audio path: obervave.c draw_main calls it from the main loop. */
#define RW_BEAM_Y 16
#define RW_BEAM_W 144                           /* the beam's strip: 0 .. 143, rows 15 .. 17 */
/* the silent burst: 0 none, 1 .. 8 its steps, as the bright stretch (6 pixels a step, a round of 33) passes the prism */
static uint32_t rw_burst(uint32_t ph) { uint32_t head = ph * 6u % 198u; return head < 150u ? 0u : (head - 150u) / 6u + 1u; }
#define RW_FAN_X 138                            /* the prism's and the rays' strip: 138 .. 239, rows 0 .. 30 */
#define RW_FAN_W 102
#define RW_FAN_H 31
/* text at three quarters of a font's size: every 3 x 3 pixels are the mean of the 4 x 4 they cover. Returns the end x */
static int32_t rw_text34(int32_t x, int32_t y, const felucca_font_t *f, const char *s, uint16_t c)
{
    uint16_t ramp[16];
    uint32_t r = c >> 11, g = (c >> 5) & 63u, b = c & 31u, a, adv = 0;
    for (a = 0; a < 16u; a++)
        ramp[a] = (uint16_t)(((r * a / 15u) << 11) | ((g * a / 15u) << 5) | (b * a / 15u));
    for (; *s; s++) {
        uint32_t gi = glyph(f, (uint8_t)*s), w = f->bw[gi], bpr = (w + 1u) / 2u, dw = (w * 3u + 3u) / 4u, dh = (f->h * 3u + 3u) / 4u, dx, dy;
        const uint8_t *gd = f->data + f->off[gi];
        int32_t px = x + (int32_t)(adv * 3u / 4u) - (int32_t)(f->pad * 3u / 4u);
        for (dy = 0; dy < dh; dy++)
            for (dx = 0; dx < dw; dx++) {
                uint32_t acc = 0, i, j;         /* in thirds of a source pixel: this one covers 4 dx .. 4 dx + 4 */
                for (j = 4u * dy / 3u; j * 3u < 4u * dy + 4u && j < f->h; j++) {
                    uint32_t y0 = j * 3u > 4u * dy ? j * 3u : 4u * dy, y1 = j * 3u + 3u < 4u * dy + 4u ? j * 3u + 3u : 4u * dy + 4u;
                    for (i = 4u * dx / 3u; i * 3u < 4u * dx + 4u && i < w; i++) {
                        uint32_t x0 = i * 3u > 4u * dx ? i * 3u : 4u * dx, x1 = i * 3u + 3u < 4u * dx + 4u ? i * 3u + 3u : 4u * dx + 4u;
                        uint32_t v = gd[j * bpr + i / 2u];
                        v = (i & 1u) ? (v & 15u) : (v >> 4);
                        acc += v * (x1 - x0) * (y1 - y0);
                    }
                }
                acc = (acc + 8u) >> 4;
                if (acc) cv_pset(px + (int32_t)dx, y + (int32_t)dy, ramp[acc > 15u ? 15u : acc]);
            }
        adv += f->adv[gi];
    }
    return x + (int32_t)(adv * 3u / 4u);
}
/* the beam with the title over it. ph: the animation's step (the bright stretch moves 6 pixels a step, then waits) */
static void rw_beam(const char *title, uint16_t tc, int32_t level, uint32_t ph)
{
    int32_t head = (int32_t)(ph * 6u % 198u), x;
    uint16_t base = level ? rw_dim(RW_CREAM, 100u + (uint32_t)level * 14u) : RW_RULE, top = level ? RW_CREAM : RW_MUTED;
    cv_rect(0, RW_BEAM_Y, RW_BEAM_W, 1, base);
    for (x = head - 23; x <= head; x++) {       /* the stretch: brightest at its head */
        uint32_t k = (uint32_t)(x - (head - 23)) * 11u;   /* 0 .. 253 */
        uint16_t c = (uint16_t)(rw_dim(base, 256u - k) + rw_dim(top, k));
        if (x >= 0 && x < RW_BEAM_W) cv_pset(x, RW_BEAM_Y, c);
    }
    if (level > 2)                              /* loud: the head has a halo */
        for (x = head - 5; x <= head; x++)
            if (x >= 0 && x < RW_BEAM_W) { cv_pset(x, RW_BEAM_Y - 1, rw_dim(RW_CREAM, 70)); cv_pset(x, RW_BEAM_Y + 1, rw_dim(RW_CREAM, 70)); }
    rw_text34(12, 5, &FONT_L, title, tc);
}
/* the prism and its rays; ox: the canvas's left edge on the screen */
static void rw_fan(int32_t ox, int32_t level, uint32_t ph)
{
    int32_t i;
    uint16_t c = level ? RW_CREAM : RW_MUTED;
    cv_line(152 - ox, 2, 139 - ox, 27, c);
    cv_line(139 - ox, 27, 165 - ox, 27, c);
    cv_line(165 - ox, 27, 152 - ox, 2, c);
    for (i = 0; i < 6; i++) {
        uint32_t r = (ph * 2654435761u + (uint32_t)i * 40503u) * 2246822519u >> 16;   /* this step's flicker */
        static const uint8_t BL[9] = {0, 7, 11, 14, 15, 15, 14, 12, 9}, BD[9] = {0, 255, 240, 215, 180, 140, 100, 64, 32};
        uint32_t bs = level ? 0u : rw_burst(ph);
        int32_t len = level ? 16 + level * 10 + (int32_t)(r % 5u) - 2 : BL[bs];
        uint16_t rc = level ? rw_dim(RW_SPECTRUM[i], 196u + (r >> 4) % 61u) : rw_dim(RW_SPECTRUM[i], BD[bs]);
        if (!len) break;
        int32_t y1 = RW_BEAM_Y + len / 16 + ((2 * i - 5) * len) / 52;
        cv_line(160 - ox, RW_BEAM_Y + (i > 2), 160 + len - ox, y1, rc);
        if (level > 1) cv_line(166 - ox, RW_BEAM_Y + (i > 2) + 1, 160 + len - ox, y1 + 1, rc);   /* a second row: the ray has body */
    }
}
static void rw_prism_beam(const char *title, uint16_t tc, int32_t level, uint32_t ph)
{
    cv_begin(RW_BEAM_W, 3, C_BLACK);
    cv_oy = -(RW_BEAM_Y - 1);
    rw_beam(title, tc, level, ph);
    cv_oy = 0;
    cv_blit(0, RW_BEAM_Y - 1);
}
static void rw_prism_fan(int32_t level, uint32_t ph)
{
    cv_begin(RW_FAN_W, RW_FAN_H, C_BLACK);
    rw_fan(RW_FAN_X, level, ph);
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
static void rw_header(const char *title, uint16_t tc, const char *sub, const char *tag, int32_t prism, uint32_t ph)
{
    uint32_t i;
    cv_begin(240, 52, C_BLACK);
    if (prism >= 0) { rw_beam(title, tc, prism, ph); rw_fan(0, prism, ph); }
    else if (prism == -2) cv_text(12, 12, &FONT_S, title, tc);
    else cv_text(12, 2, &FONT_L, title, tc);
    cv_text(12, 32, &FONT_S, sub, RW_CREAM);
    if (tag && tag[0]) cv_text(228 - text_w(&FONT_S, tag), 32, &FONT_S, tag, RW_MUTED);
    for (i = 0; i < 6u; i++) cv_rect((int32_t)i * 40, 48, 40, 2, RW_SPECTRUM[i]);
    cv_blit(0, 0);
}

/* card i (0..3): left / right, upper / lower. The rule between the columns belongs to the right-hand cards */
static void rw_card(uint32_t i, const knob_view_t *k, uint16_t accent)
{
    int32_t r = (int32_t)(i / 2u);
    cv_begin(120, 68, C_BLACK);
    if (i & 1u) cv_rect(0, r ? 0 : 5, 1, r ? 67 : 63, RW_RULE);   /* (the screen's rows 57..186) */
    if (k->present) {
        char lab[16];
        uint32_t n = 0, j;
        if (!k->plain) { lab[n++] = (char)('1' + i); lab[n++] = ' '; }
        for (j = 0; k->label[j] && n < sizeof lab - 1u; j++) lab[n++] = k->label[j];
        lab[n] = 0;
        cv_text(12, 2, &FONT_S, lab, RW_MUTED);
        if (k->plain != 2 && text_w(&FONT_L, k->value) <= 104) cv_text(12, 17, &FONT_L, k->value, RW_CREAM);
        else cv_text(12, 24, &FONT_S, k->value, RW_CREAM);
        cv_text(12, 50, &FONT_S, k->unit, accent);
    }
    cv_blit((i & 1u) * 120u, 52u + (uint32_t)r * 68u);
}

/* the band as text: one line where the design has its line (row 199), or two centred lines (a layer's hints) */
static void rw_band(const char *l1, uint16_t c1, const char *l2, uint16_t c2)
{
    cv_begin(240, 32, C_BLACK);
    if (l2) { rw_centre(0, &FONT_S, l1, c1); rw_centre(16, &FONT_S, l2, c2); }
    else cv_text(12, 11, &FONT_S, l1, c1);
    cv_blit(0, 188);
}

static void rw_footer(const char *s, uint16_t c)
{
    cv_begin(240, 20, C_BLACK);
    cv_rect(12, 0, 216, 1, RW_RULE);
    rw_centre(3, &FONT_S, s, c);
    cv_blit(0, 220);
}

/* (0.5.2) the browser's hints: one line, FONT_S at three quarters (6 pixels a character: 39 fit) */
static void rw_footer_small(const char *s, uint16_t c)
{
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
    rw_centre(223, &FONT_S, "BUILT ON OBERVAVE", RW_MUTED);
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
    char num[4], name[PATCH_NAME + 2];
    const char *engine, *state;                 /* state: PREVIEW, or LOADED when it is the sound that plays */
    char prev[PATCH_NAME + 6], next[PATCH_NAME + 6];
    uint16_t accent;
    uint32_t pos, count;                        /* the slot's place in its bank, the bank's size: the rail */
    int32_t plvl; uint32_t pph;                 /* (0.5.2) the ornament: its level 0..6 and the animation's step */
} rw_browser_t;
/* (0.5.2) The browser's page, as drawn on the unit's own screen by its user:
 *   52..89    the number (FONT_L) and, on one line beside it, the engine and PREVIEW / LOADED
 *   90..122   the sound's name (FONT_L)
 *   124..170  the page's ornament: a beam from the left edge, a prism in the middle, the spectrum fanned out to the
 *             rail - filled bands that fade towards their end
 *   172..210  the rule in the engine's colour, the two neighbours
 *   220..239  the hints on one line (FONT_S at three quarters)
 * The ornament has the header's manners: the level of what is heard (the preview) sets the beam's brightness and the
 * fan's length, a bright stretch runs along the beam and a slow wave of light runs out along the fan. In silence
 * (0.5.3, as the header) the beam is grey and there is no fan - until the bright stretch reaches the prism: then a
 * small burst of colours comes out and fades, once per round of the stretch (1.5 s). It is drawn with the body and, for the motion, as two strips of its own:
 *   the beam   100 x 3 at (0, 147): 300 pixels, 0.4 ms of SPI; a step every 60 ms
 *   the fan    132 x 47 at (96, 124): 6,204 pixels, 8.3 ms; at a change of level or, while there is sound, for the
 *              wave - never more often than every 150 ms, and never in a pass that sent anything else
 *   the burst  32 x 19 at (124, 140): 608 pixels, 0.8 ms; its seven steps and the one that clears it, per round
 * All of it from the main loop (obervave.c draw_main). */
#define RW_BO_Y 148                             /* the beam's row */
#define RW_BO_FX 96                             /* the fan's strip */
#define RW_BO_FY 124
#define RW_BO_FW 132
#define RW_BO_FH 47
/* the silent burst: 0 none, 1 .. 7 its steps, as the bright stretch (6 pixels a step, a round of 25) passes the prism */
static uint32_t rw_bo_burst(uint32_t ph) { uint32_t head = ph * 6u % 150u; return head < 108u ? 0u : (head - 108u) / 6u + 1u; }
static void rw_bo_beam(int32_t level, uint32_t ph)
{
    int32_t head = (int32_t)(ph * 6u % 150u), x;
    uint16_t base = level ? rw_dim(RW_CREAM, 100u + (uint32_t)level * 14u) : RW_RULE, top = level ? RW_CREAM : RW_MUTED;
    cv_rect(0, RW_BO_Y, 100, 1, base);
    for (x = head - 23; x <= head; x++) {
        uint32_t k = (uint32_t)(x - (head - 23)) * 11u;
        if (x >= 0 && x < 100) cv_pset(x, RW_BO_Y, (uint16_t)(rw_dim(base, 256u - k) + rw_dim(top, k)));
    }
    if (level > 2)
        for (x = head - 5; x <= head; x++)
            if (x >= 0 && x < 100) { cv_pset(x, RW_BO_Y - 1, rw_dim(RW_CREAM, 70)); cv_pset(x, RW_BO_Y + 1, rw_dim(RW_CREAM, 70)); }
}
static void rw_bo_fan(int32_t ox, int32_t level, uint32_t ph)
{
    static const uint8_t BL[8] = {0, 9, 15, 20, 23, 25, 26, 26}, BD[8] = {0, 255, 235, 200, 160, 115, 70, 32};
    uint32_t bs = level ? 0u : rw_bo_burst(ph);
    int32_t i, dd, len = level ? 22 + level * 13 : BL[bs];   /* 35 .. 100 pixels; silence: the burst alone */
    uint16_t c = level ? RW_CREAM : RW_MUTED;
    for (i = 0; i < 6; i++)                     /* inside the glass the light opens already */
        if (level || bs) cv_line(101 - ox, RW_BO_Y, 123 - ox, RW_BO_Y - 2 + i, rw_dim(RW_SPECTRUM[i], level ? 120u : BD[bs] / 3u));
    cv_line(112 - ox, 127, 89 - ox, 167, c);
    cv_line(89 - ox, 167, 135 - ox, 167, c);
    cv_line(135 - ox, 167, 112 - ox, 127, c);
    for (dd = 0; dd < len; dd++) {              /* the fan, column by column: six bands, wider and fainter with the way */
        int32_t x = 125 + dd - ox, top = RW_BO_Y - 2 - dd / 10, w = 6 + (dd * 26) / 100;
        uint32_t fade = 256u - (uint32_t)dd * (level ? 150u : 110u) / (uint32_t)len;
        uint32_t wave = ((uint32_t)dd + 400u - ph * 5u % 40u) % 40u;   /* a crest every 40 pixels, moving out */
        wave = wave < 20u ? wave : 40u - wave;  /* 0 .. 20 */
        if (level) fade = fade * (216u + wave * 2u) >> 8; else fade = fade * BD[bs] >> 8;
        for (i = 0; i < 6; i++) {
            int32_t y0 = top + (w * i) / 6, y1 = top + (w * (i + 1)) / 6;
            cv_rect(x, y0, 1, y1 > y0 ? y1 - y0 : 1, rw_dim(RW_SPECTRUM[i], fade));
        }
    }
}
static void rw_bo_beam_strip(int32_t level, uint32_t ph)
{
    cv_begin(100, 3, C_BLACK);
    cv_oy = -(RW_BO_Y - 1);
    rw_bo_beam(level, ph);
    cv_oy = 0;
    cv_blit(0, RW_BO_Y - 1);
}
static void rw_bo_fan_strip(int32_t level, uint32_t ph)
{
    cv_begin(RW_BO_FW, RW_BO_FH, C_BLACK);
    cv_oy = -RW_BO_FY;
    rw_bo_fan(RW_BO_FX, level, ph);
    cv_oy = 0;
    cv_blit(RW_BO_FX, RW_BO_FY);
}
static void rw_bo_burst_strip(uint32_t ph)      /* silence: the burst's corner alone (it holds every step of it) */
{
    cv_begin(32, 19, C_BLACK);
    cv_oy = -140;
    rw_bo_fan(124, 0, ph);
    cv_oy = 0;
    cv_blit(124, 140);
}
static void rw_browser_scene(const rw_browser_t *b)
{
    char l[24];
    uint32_t n = 0, i;
    for (i = 0; b->engine[i] && n < 8u; i++) l[n++] = b->engine[i];
    l[n++] = ' '; l[n++] = (char)0xB7; l[n++] = ' ';
    for (i = 0; b->state[i] && n < sizeof l - 1u; i++) l[n++] = b->state[i];
    l[n] = 0;
    cv_text(12, 56, &FONT_L, b->num, b->accent);
    n = (uint32_t)cv_text(72, 66, &FONT_S, b->engine, b->accent);
    cv_text((int32_t)n, 66, &FONT_S, l + slen(b->engine), RW_MUTED);
    cv_text(12, 90, &FONT_L, b->name, RW_CREAM);
    rw_bo_beam(b->plvl, b->pph);
    rw_bo_fan(0, b->plvl, b->pph);
    cv_line(12, 172, 227, 172, b->accent);
    cv_text(12, 177, &FONT_S, b->prev, RW_MUTED);
    cv_text(12, 195, &FONT_S, b->next, RW_MUTED);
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
    char dest[4], name[PATCH_NAME + 1];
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
        char pre[PATCH_NAME + 1], ch[2] = {s->name[s->cursor], 0};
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
