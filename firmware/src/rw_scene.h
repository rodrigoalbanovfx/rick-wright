/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Rodrigo Albano
 * Rick Wright 0.8 - a page as a scene: one function that draws the whole screen in screen coordinates, and a list of
 * the strips the screen is cut into (rows y .. y + h - 1, 124 rows at most: the canvas, gfx.c).
 *
 * Nothing keeps track of what changed. The scene is run twice instead: once dry, where every text, rectangle and
 * line only adds what it would draw to the key of each strip it touches, and then for real, once per strip whose key
 * differs from the one it was last sent with (the canvas clips what is outside). A scene is therefore written without
 * a thought for redrawing, and the panel is sent exactly the rows that look different.
 *
 * A strip marked slow (a large picture) is sent at most twelve times a second and never in a pass that already sent
 * another strip: a turning knob shows its number first, its curve a pass later. The keys and MIDI are read while a
 * strip goes out (lcd.c LCD_IDLE) and between two strips. */
static uint32_t slen(const char *s) { uint32_t n = 0; while (s[n]) n++; return n; }
static void scat(char *d, const char *s) { sp_put_word(d + slen(d), s); }
static void fmt_u(char *s, uint32_t v) { sp_put(s, v); }
static void fmt_nn(char *s, uint32_t v, uint32_t digits)    /* with leading zeros */
{
    uint32_t i;
    for (i = digits; i; i--) { s[i - 1u] = (char)('0' + v % 10u); v /= 10u; }
    s[digits] = 0;
}
static void fmt_note(char *s, uint32_t n)       /* C4, F#3 (60 is C4) */
{
    static const char *const N[12] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};
    int32_t o = (int32_t)(n / 12u) - 1;
    s = sp_put_word(s, N[n % 12u]);
    if (o < 0) { *s++ = '-'; o = -o; }
    sp_put(s, (uint32_t)o);
}
static void sound_name(char *d, const uint8_t *sv)   /* without the spaces behind it */
{
    uint32_t i, n = 0;
    for (i = 0; i < SOUND_NAME; i++) { d[i] = (char)(sv[NSP + i] >= 32u && sv[NSP + i] < 127u ? sv[NSP + i] : ' '); if (d[i] != ' ') n = i + 1u; }
    d[n] = 0;
}

typedef struct { uint8_t y, h, slow; } strip_t;
#define NSTRIP 8u
static const strip_t *g_strip;
static uint32_t g_nstrip, g_dry, g_key[NSTRIP];
static void g_touch(int32_t y, int32_t h, uint32_t v)
{
    uint32_t s;
    for (s = 0; s < g_nstrip; s++)
        if (y < (int32_t)g_strip[s].y + (int32_t)g_strip[s].h && y + h > (int32_t)g_strip[s].y)
            g_key[s] = (g_key[s] ^ v) * 16777619u + 0x9E3779B9u;
}
static uint32_t g_mix4(int32_t a, int32_t b, int32_t c, int32_t d)
{
    return ((((uint32_t)a * 31u + (uint32_t)b) * 977u + (uint32_t)c) * 131u + (uint32_t)d) * 2654435761u;
}
static int32_t g_text(int32_t x, int32_t y, const felucca_font_t *f, const char *s, uint16_t c)
{
    if (!g_dry) return cv_text(x, y, f, s, c);
    host_fits(x, text_w(f, s), s);
    g_touch(y, f->h, rw_hash(g_mix4(x, y, c, f->h), s));
    return x + text_w(f, s);
}
static void g_centre(int32_t y, const felucca_font_t *f, const char *s, uint16_t c) { g_text((240 - text_w(f, s)) / 2, y, f, s, c); }
static void g_right(int32_t xr, int32_t y, const felucca_font_t *f, const char *s, uint16_t c) { g_text(xr - text_w(f, s), y, f, s, c); }
/* the large font at num / 16 of its 32 rows (rw_ui.h rw_text_n16: 11 is 22 pixels) */
static int32_t g_big_w(const char *s, uint32_t num) { return text_w(&FONT_L, s) * (int32_t)num / 16; }
static void g_big(int32_t x, int32_t y, const char *s, uint16_t c, uint32_t num)
{
    if (g_dry) { host_fits(x, g_big_w(s, num), s); g_touch(y, (int32_t)(2u * num + 1u), rw_hash(g_mix4(x, y, c, (int32_t)num), s)); return; }
    rw_text_firm = 1;
    rw_text_n16(x, y, &FONT_L, s, c, num);
    rw_text_firm = 0;
}
static void g_rect(int32_t x, int32_t y, int32_t w, int32_t h, uint16_t c)
{
    if (g_dry) g_touch(y, h, g_mix4(x, y, w, h) ^ c); else cv_rect(x, y, w, h, c);
}
static void g_line(int32_t x0, int32_t y0, int32_t x1, int32_t y1, uint16_t c)
{
    if (g_dry) g_touch(y0 < y1 ? y0 : y1, (y0 < y1 ? y1 - y0 : y0 - y1) + 1, g_mix4(x0, y0, x1, y1) ^ c); else cv_line(x0, y0, x1, y1, c);
}
/* a picture the scene draws itself with cv_*: what it depends on goes into the keys here, and it is drawn if this
 * returns 1 */
static int g_own(int32_t y, int32_t h, uint32_t key)
{
    if (g_dry) g_touch(y, h, key * 2246822519u + 7u);
    return !g_dry;
}
static void g_spectrum(int32_t y)               /* the six colours across the page, two rows */
{
    uint32_t i;
    for (i = 0; i < 6u; i++) g_rect((int32_t)i * 40, y, 40, 2, RW_SPECTRUM[i]);
}

typedef void (*scene_fn)(void);
static scene_fn sc_last;
static uint32_t scn_key[NSTRIP], sc_slow_t;
static void app_idle(void);
static void scene_forget(void) { sc_last = 0; }  /* something else painted the screen */
static void scene_show(scene_fn fn, const strip_t *st, uint32_t n)
{
    uint32_t s, sent = 0;
    if (fn != sc_last) { sc_last = fn; for (s = 0; s < NSTRIP; s++) scn_key[s] = 0; }
    g_strip = st; g_nstrip = n; g_dry = 1;
    for (s = 0; s < n; s++) g_key[s] = 2166136261u;
    fn();
    g_dry = 0;
    for (s = 0; s < n; s++) {
        uint32_t k = g_key[s] | 1u;
        if (k == scn_key[s]) continue;
        if (st[s].slow && scn_key[s] && (sent || fm1_ms - sc_slow_t < 80u)) continue;
        if (st[s].slow) sc_slow_t = fm1_ms;
        scn_key[s] = k;
        if (sent) app_idle();
        RW_STRIP(st[s].y, st[s].h, fn());
        sent++;
    }
}
