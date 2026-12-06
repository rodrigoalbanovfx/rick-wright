/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Rodrigo Albano
 * Rick Wright 0.11 - a FREE loop: the player sets the tempo, not the machine (the recorder: rw_seq.h).
 *
 * The first loop of a session is played with no clock: it begins on its first note and ends when REC is pressed.
 * Its length is then read as a whole number of 4/4 bars - 1, 2, 4, 8 or 16 - and the tempo follows from it, so that
 * the loop is exactly that many bars. Nothing here knows the engine: FS comes from who includes it
 * (tests/rw_free_test.c tries every length).
 *
 *   the bars    doubling the bars doubles the tempo, so exactly one count puts it within one octave. The octave is
 *               the one around 100 .. 120 BPM, by ratio: 77.5 .. 155 BPM (x / 120 = 100 / (x / 2) at x = 154.9).
 *               A take of 1.55 .. 3.1 s is 1 bar, .. 6.2 s 2 bars, .. 12.4 s 4, .. 24.8 s 8, .. 30 s 16.
 *               Shorter than 1.55 s there is no smaller count than 1 bar: it is 1 bar, 155 .. 240 BPM
 *   the limits  under 1 s (over 240 BPM as one bar) and over 30 s the take is refused
 *   the tempo   a quarter note in frames, Q8: the take / (4 * bars), rounded. Over a whole loop of 16 bars the
 *               rounding is an eighth of a frame; the clock (rw_engine.h) counts it without a remainder */
#define FREE_BARS 16u                           /* the longest loop (rw_seq.h LOOP_BARS) */
#define FREE_MIN_FRAMES (FS)
#define FREE_MAX_FRAMES (30u * FS)
#define FREE_LATE_FRAMES (FS * 60u / 1000u)     /* REC this long after a note: the note was the end (seq_free_end) */
enum { FREE_OK, FREE_SHORT, FREE_LONG };

/* the take's length in frames -> its bars and its quarter (frames, Q8). Returns FREE_* */
static uint32_t free_fit(uint32_t frames, uint32_t *bars, uint32_t *q8)
{
    uint32_t b = 1;
    *bars = 0; *q8 = 0;
    if (frames < FREE_MIN_FRAMES) return FREE_SHORT;
    if (frames > FREE_MAX_FRAMES) return FREE_LONG;
    while (b < FREE_BARS && frames * 1000u > b * FS * 3098u) b *= 2u;   /* 3.098 s a bar: 77.46 BPM, the octave's floor */
    *bars = b;
    *q8 = (frames * 256u + 2u * b) / (4u * b);
    return FREE_OK;
}
/* n / d and what is left, bit by bit: the device's compiler has no 64-bit division to call. Used a few times a
 * take, never per note */
static uint64_t free_div(uint64_t n, uint32_t d, uint32_t *rest)
{
    uint64_t q = 0, r = 0;
    uint32_t i;
    for (i = 0; i < 64u; i++) {
        r = r << 1 | n >> 63; n <<= 1; q <<= 1;
        if (r >= d) { r -= d; q |= 1u; }
    }
    if (rest) *rest = (uint32_t)r;
    return q;
}
/* the tempo of a quarter, in tenths of a BPM (the screen) */
static uint32_t free_bpm10(uint32_t q8) { return q8 ? (uint32_t)free_div((uint64_t)FS * 600u * 256u + q8 / 2u, q8, 0) : 0u; }
/* a place in the take (in units of 2 * `blk` frames, as the take keeps it) -> the tick of a loop of `ticks`:
 * `ratio` is free_ratio() of the take's length in blocks */
static uint64_t free_ratio(uint32_t ticks, uint32_t blocks) { return free_div(((uint64_t)ticks * 2u) << 32, blocks ? blocks : 1u, 0); }
static uint32_t free_tick(uint32_t unit, uint64_t ratio) { return (uint32_t)(((uint64_t)unit * ratio + 0x80000000u) >> 32); }
