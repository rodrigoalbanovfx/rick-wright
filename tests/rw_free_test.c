/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Rodrigo Albano
 * Rick Wright 0.11 - rw_free.h on a computer: every length a FREE take can have, to the bars and the tempo.
 *   cc -O2 -Ifirmware/src -o rw_free_test tests/rw_free_test.c && ./rw_free_test */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#define FS 44100u
#define CTL 16u
#define TPQ 96u
#include "rw_free.h"

static int bad;
#define CHECK(c, ...) do { if (!(c)) { bad++; printf("FAIL " __VA_ARGS__); printf("\n"); } } while (0)

int main(void)
{
    static const double SHOW[] = {0.5, 0.99, 1.0, 1.2, 1.54, 1.56, 2.0, 2.5, 3.09, 3.11, 4.0, 5.0, 6.19, 6.21, 8.0, 10.0, 12.38, 12.41,
                                  16.0, 20.0, 24.78, 24.80, 27.0, 30.0, 30.01, 45.0};
    uint32_t f, i, bars, q8, why, last_bars = 0, n_ok = 0;
    printf("  seconds  result   bars     BPM\n");
    for (i = 0; i < sizeof SHOW / sizeof SHOW[0]; i++) {
        f = (uint32_t)(SHOW[i] * FS + 0.5) / CTL * CTL;
        why = free_fit(f, &bars, &q8);
        if (why == FREE_OK) printf("  %7.3f  kept     %4u  %6.1f\n", f / (double)FS, bars, free_bpm10(q8) / 10.0);
        else printf("  %7.3f  refused: too %s\n", f / (double)FS, why == FREE_SHORT ? "short" : "long");
    }
    /* every length the engine can report (a whole number of blocks), 0 .. 40 s */
    for (f = 0; f <= 40u * FS; f += CTL) {
        why = free_fit(f, &bars, &q8);
        if (f < FS) { CHECK(why == FREE_SHORT && !bars && !q8, "%u frames: under 1 s is refused", f); continue; }
        if (f > 30u * FS) { CHECK(why == FREE_LONG && !bars && !q8, "%u frames: over 30 s is refused", f); continue; }
        n_ok++;
        CHECK(why == FREE_OK, "%u frames: kept", f);
        CHECK(bars == 1u || bars == 2u || bars == 4u || bars == 8u || bars == 16u, "%u frames: %u bars", f, bars);
        CHECK(bars >= last_bars, "%u frames: the bars never go down as the take grows", f);
        last_bars = bars;
        {
            double bpm = 240.0 * bars * FS / f, loop = (double)q8 / 256.0 * 4.0 * bars;
            CHECK(bpm <= 240.0001, "%u frames: %.2f BPM", f, bpm);
            if (f * 1000ull > 1549ull * FS) CHECK(bpm >= 77.45 && bpm < 154.95, "%u frames: %.2f BPM is outside the octave", f, bpm);
            else CHECK(bars == 1u && bpm >= 154.9, "%u frames: a short take is one bar (%u, %.2f)", f, bars, bpm);
            CHECK(loop - f < 0.126 && f - loop < 0.126, "%u frames: the loop is %.3f frames", f, loop);   /* the tempo is the take's */
            CHECK(abs((int)free_bpm10(q8) - (int)(bpm * 10.0 + 0.5)) <= 1, "%u frames: %u tenths of a BPM", f, free_bpm10(q8));
        }
        if (f % (CTL * 997u) == 0u) {           /* places: frames -> ticks, within half a tick, in order, inside the loop */
            uint32_t total = bars * 4u * TPQ, u, was = 0;
            uint64_t ratio = free_ratio(total, f / CTL);
            for (u = 0; u * 2u * CTL < f; u += 1u + u / 7u) {
                uint32_t tk = free_tick(u, ratio);
                double want = (double)u * 2.0 * CTL * total / f;
                CHECK(tk + 0.5001 > want && tk < want + 0.5001, "%u frames: unit %u is tick %u, wanted %.3f", f, u, tk, want);
                CHECK(tk >= was && tk <= total, "%u frames: unit %u out of order or outside", f, u);
                was = tk;
            }
        }
    }
    /* the clock's step (rw_engine.h engine_clock): its whole part and remainder count a loop to the frame */
    for (f = FS; f <= 30u * FS; f += CTL * 331u) {
        uint64_t n = (uint64_t)(CTL * TPQ) << 24, frac = 0;
        uint32_t whole, rest, acc = 0, ticks = 0, blocks = 0, total;
        free_fit(f, &bars, &q8);
        whole = (uint32_t)free_div(n, q8, &rest); total = bars * 4u * TPQ;
        CHECK(whole == (uint32_t)(n / q8) && rest == (uint32_t)(n % q8), "%u frames: free_div", f);
        while (ticks < 8u * total) {            /* eight times round */
            uint32_t step = whole;
            acc += rest; if (acc >= q8) { acc -= q8; step++; }
            frac += step; blocks++;
            while (frac >= 65536u) { frac -= 65536u; ticks++; }
        }
        CHECK(abs((int)(blocks * CTL) - (int)(8u * f)) <= (int)CTL, "%u frames: eight passes took %u frames, not %u", f, blocks * CTL, 8u * f);
    }
    printf("%u lengths kept and checked: %s\n", n_ok, bad ? "FAILED" : "all pass");
    return bad != 0;
}
