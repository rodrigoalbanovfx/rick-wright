/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Rodrigo Albano
 * Rick Wright 0.8 - the SCALE page's four settings and what they do to a note on its way in.
 *
 *   KEY, SCALE   name a scale. CHORD uses it; the keys themselves are never moved
 *   CHORD        a key plays a chord: SCALE the triad that stands on it in the scale (a key outside the scale counts
 *                as the scale's note under it), SCALE 7 the same with its seventh, or a fixed shape on any key
 *   TUNING       where the twelve notes stand: equal, or one of four historic temperaments counted from KEY (each
 *                degree's distance from equal temperament in cents, from its ratio or its usual table), or the keys
 *                as steps of 19, 24 or 31 to the octave, KEY's own note in the middle octave staying where it was
 * The tuning goes to the engine as a table for the 128 notes (tun16), so everything that sounds is tuned by it. */
enum { SC_MAJOR, SC_MINOR, SC_DORIAN, SC_PHRYGIAN, SC_MIXO, SC_HARMONIC, SC_PENTA, SC_PENTA_MIN, SC_BLUES, NSCALE };
static const char *const SCALE_NAME[NSCALE] = {"MAJOR", "MINOR", "DORIAN", "PHRYGIAN", "MIXOLYD", "HARM MIN", "PENTA MAJ", "PENTA MIN", "BLUES"};
static const uint8_t SCALE_LEN[NSCALE] = {7, 7, 7, 7, 7, 7, 5, 5, 6};
static const uint8_t SCALE_STEPS[NSCALE][7] = {
    {0, 2, 4, 5, 7, 9, 11}, {0, 2, 3, 5, 7, 8, 10}, {0, 2, 3, 5, 7, 9, 10}, {0, 1, 3, 5, 7, 8, 10}, {0, 2, 4, 5, 7, 9, 10},
    {0, 2, 3, 5, 7, 8, 11}, {0, 2, 4, 7, 9}, {0, 3, 5, 7, 10}, {0, 3, 5, 6, 7, 10}};
static const char *const KEY_NAME[12] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};
enum { CD_OFF, CD_SCALE, CD_SCALE7, CD_MAJOR, CD_MINOR, CD_SUS4, CD_FIFTH, NCHORD };
static const char *const CHORD_NAME[NCHORD] = {"OFF", "SCALE", "SCALE 7", "MAJOR", "MINOR", "SUS 4", "FIFTHS"};
enum { TN_EQUAL, TN_JUST, TN_PYTHAG, TN_MEANTONE, TN_WERCK, TN_19, TN_24, TN_31, NTUNING };
static const char *const TUNING_NAME[NTUNING] = {"EQUAL", "JUST", "PYTHAG", "MEANTONE", "WERCKM 3", "19 STEPS", "24 STEPS", "31 STEPS"};
/* cents off equal temperament for the twelve degrees above KEY. JUST: 1 16/15 9/8 6/5 5/4 4/3 45/32 3/2 8/5 5/3 9/5
 * 15/8; PYTHAG: fifths of 3/2 from E flat to G sharp; MEANTONE: quarter comma, the same span; WERCKM 3: 1691 */
static const int8_t TUNING_CENTS[4][12] = {
    {0, 12, 4, 16, -14, -2, -10, 2, 14, -16, 18, -12},
    {0, 14, 4, -6, 8, -2, 12, 2, 16, 6, -4, 10},
    {0, -24, -7, 10, -14, 3, -21, -3, -27, -10, 7, -17},
    {0, -10, -8, -6, -10, -2, -12, -4, -8, -12, -4, -8}};
static uint8_t sc_key, sc_scale, sc_chord, sc_tuning;   /* (the settings': the panel writes them, scale_tune after) */

static void scale_tune(void)
{
    uint32_t n;
    for (n = 0; n < 128u; n++) {
        int32_t off = 0;
        if (sc_tuning >= TN_19) {               /* every key one step of the octave / N, from KEY in the middle octave */
            int32_t steps = sc_tuning == TN_19 ? 19 : sc_tuning == TN_24 ? 24 : 31, from = (int32_t)n - (60 + (int32_t)sc_key);
            off = from * (12 * 65536 / steps) - from * 65536;
        } else if (sc_tuning != TN_EQUAL)
            off = (int32_t)TUNING_CENTS[sc_tuning - 1u][(n + 12u - sc_key % 12u) % 12u] * 65536 / 100;
        tun16[n] = off;
    }
}
/* the notes one key plays: out[0] is the key itself; returns how many (1 .. 4) */
static uint32_t scale_chord(uint32_t note, uint8_t *out)
{
    static const int8_t SHAPE[NCHORD][2] = {{0, 0}, {0, 0}, {0, 0}, {4, 7}, {3, 7}, {5, 7}, {7, 12}};
    uint32_t n = 1, i;
    out[0] = (uint8_t)note;
    if (sc_chord == CD_OFF) return 1;
    if (sc_chord >= CD_MAJOR) {
        for (i = 0; i < 2u; i++) if (note + (uint32_t)SHAPE[sc_chord][i] < 128u) out[n++] = (uint8_t)(note + (uint32_t)SHAPE[sc_chord][i]);
        return n;
    }
    {   /* in the scale: the degree at or under the key, then every other degree above it */
        const uint8_t *st = SCALE_STEPS[sc_scale % NSCALE];
        uint32_t len = SCALE_LEN[sc_scale % NSCALE], rel = (note + 120u - sc_key % 12u) % 12u, deg = 0, more = sc_chord == CD_SCALE7 ? 3u : 2u;
        int32_t base;
        for (i = 0; i < len; i++) if (st[i] <= rel) deg = i;
        base = (int32_t)note - (int32_t)rel;      /* KEY's note under the key */
        out[0] = (uint8_t)(base + st[deg]);
        for (i = 1; i <= more; i++) {
            uint32_t d = deg + 2u * i;
            int32_t k = base + (int32_t)st[d % len] + 12 * (int32_t)(d / len);
            if (k < 128) out[n++] = (uint8_t)k;
        }
    }
    return n;
}
