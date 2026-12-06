/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Rodrigo Albano
 * rw_backup.h against a pretend flash: ASK, GET, WIPE, PUT, END, the areas' edges, the bit stream both ways, the sum.
 *   cc -O2 -Wall -Ifirmware/src -o build/host/rw_backup_test tests/rw_backup_test.c && build/host/rw_backup_test */
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>

#define RW_HOST 1
#define RW_BACKUP_TEST 1
#define APP_VER "0.9-test"
#define SETTINGS_AT 0x000FC000u
#define BLOBS_AT 0x000F4000u
#define NBLOB 8u
#define PSECT_AT 0x00097000u
#define NPSECT 2u
#define SLOTS_AT 0x00099000u
#define SLOT_SECT 4u

static uint8_t mem[0x100000];
static uint8_t flash_ok = 1;
static int wipes, puts_, flushed, held, running;
static int st_read(uint32_t off, void *d, uint32_t n) { memcpy(d, mem + off, n); return 0; }
static int fl_erase4k(uint32_t off, uint32_t *t) { (void)t; memset(mem + off, 0xFF, 0x1000); wipes++; return 0; }
static int fl_write(uint32_t off, const uint8_t *s, uint32_t n) { uint32_t i; for (i = 0; i < n; i++) mem[off + i] &= s[i]; puts_++; return 0; }
static void fm1_wdt_feed(void) {}

#include "rw_backup.h"

static void bk_flush(void) { flushed++; }
static int bk_transport(void) { return running; }
static void bk_hold(void) { held++; }

static int bad;
#define CHECK(c) do { if (!(c)) { printf("FAIL line %d: %s\n", __LINE__, #c); bad++; } } while (0)

static uint8_t q[700];
static uint32_t head(uint8_t op) { q[0] = 0x7D; q[1] = 'R'; q[2] = 'W'; q[3] = op; return 4; }
static uint32_t where(uint32_t w, uint32_t area, uint32_t sector) { q[w++] = (uint8_t)area; q[w++] = sector & 0x7F; q[w++] = (uint8_t)(sector >> 7); return w; }

int main(void)
{
    static uint8_t a[BK_PART], b[BK_PART], packed[BK_PACKED + 8], keep[0x1000];
    uint32_t w, n, i, s;
    int again = 0;

    for (i = 0; i < sizeof mem; i++) mem[i] = (uint8_t)(i * 7u + (i >> 9));

    /* the bit stream: every byte value, and the count */
    for (i = 0; i < BK_PART; i++) a[i] = (uint8_t)(255u - i);
    n = bk_sevens(packed, a, BK_PART);
    CHECK(n == 293u && n == BK_PACKED);
    for (i = 0; i < n; i++) CHECK(packed[i] < 0x80u);
    CHECK(bk_eights(b, BK_PART, packed, n) && !memcmp(a, b, BK_PART));
    CHECK(!bk_eights(b, BK_PART, packed, n - 1u));
    CHECK(bk_sevens(packed, a, 7) == 8u && bk_sevens(packed, a, 1) == 2u);
    { static const uint8_t v[3] = {0x01, 0x80, 0xFF}; CHECK(bk_sevens(packed, v, 3) == 4u && packed[0] == 0x00 && packed[1] == 0x60 && packed[2] == 0x1F && packed[3] == 0x70); }   /* (the page's test holds the same) */

    /* not ours */
    q[0] = 0x7D; q[1] = 'O'; q[2] = 'B'; q[3] = 1;
    CHECK(bk_answer(q, 4, &again) == 0);

    /* ASK: the areas, the version; it writes what waits unless the transport runs */
    w = head(BK_ASK); n = bk_answer(q, w, &again);
    CHECK(n && bk_reply[0] == 0xF0 && bk_reply[4] == BK_ASK && bk_reply[5] == 1 && bk_reply[6] == 0 && bk_reply[7] == 4);
    CHECK(bk_reply[8] == 1 && bk_reply[10] == 2 && bk_reply[12] == 8 && bk_reply[14] == 32 && bk_reply[15] == 0);
    CHECK(!memcmp(bk_reply + 16, "0.9-test", 8) && bk_reply[n - 1u] == 0xF7 && flushed == 1);
    for (i = 1; i + 1u < n; i++) CHECK(bk_reply[i] < 0x80u);
    running = 1; n = bk_answer(q, w, &again); CHECK(bk_reply[6] == 1 && flushed == 1); running = 0;

    /* GET: a part of the library's last sector, to the byte, with its sum */
    w = where(head(BK_GET), 3, 31); q[w++] = 15;
    n = bk_answer(q, w, &again);
    CHECK(n == 5u + 4u + 1u + BK_PACKED + 2u + 1u && bk_reply[9] == BK_DONE);
    CHECK(bk_eights(b, BK_PART, bk_reply + 10, BK_PACKED) && !memcmp(b, mem + SLOTS_AT + 31u * 0x1000u + 15u * 256u, BK_PART));
    s = bk_sum(b, BK_PART); CHECK(bk_reply[10 + BK_PACKED] == (s & 0x7F) && bk_reply[11 + BK_PACKED] == s >> 7);
    for (i = 1; i + 1u < n; i++) CHECK(bk_reply[i] < 0x80u);

    /* outside the areas: an area, a sector, a part too far */
    w = where(head(BK_GET), 4, 0); q[w++] = 0; bk_answer(q, w, &again); CHECK(bk_reply[9] == BK_BAD);
    w = where(head(BK_GET), 0, 1); q[w++] = 0; bk_answer(q, w, &again); CHECK(bk_reply[9] == BK_BAD);
    w = where(head(BK_GET), 3, 32); q[w++] = 0; bk_answer(q, w, &again); CHECK(bk_reply[9] == BK_BAD);
    w = where(head(BK_GET), 1, 1); q[w++] = 16; bk_answer(q, w, &again); CHECK(bk_reply[9] == BK_BAD);
    w = where(head(BK_WIPE), 2, 8); bk_answer(q, w, &again); CHECK(bk_reply[8] == BK_BAD && !wipes && !held);

    /* PUT before WIPE is refused and writes nothing */
    for (i = 0; i < BK_PART; i++) a[i] = (uint8_t)(i * 13u + 5u);
    w = where(head(BK_PUT), 1, 1); q[w++] = 3; w += bk_sevens(q + w, a, BK_PART); s = bk_sum(a, BK_PART); q[w++] = s & 0x7F; q[w++] = (uint8_t)(s >> 7);
    bk_answer(q, w, &again); CHECK(bk_reply[9] == BK_NOT_HELD && !puts_);

    /* WIPE holds the instrument (once), empties that sector and no other */
    memcpy(keep, mem + PSECT_AT, 0x1000);
    w = where(head(BK_WIPE), 1, 1); n = bk_answer(q, w, &again);
    CHECK(n == 10u && bk_reply[8] == BK_DONE && wipes == 1 && held == 1 && bk_held);
    for (i = 0; i < 0x1000u; i++) if (mem[PSECT_AT + 0x1000u + i] != 0xFF) break;
    CHECK(i == 0x1000u && !memcmp(keep, mem + PSECT_AT, 0x1000) && mem[PSECT_AT + 0x2000u] != 0xFF);
    w = where(head(BK_WIPE), 0, 0); bk_answer(q, w, &again); CHECK(held == 1 && wipes == 2);

    /* PUT: the part arrives; a wrong sum, a short frame do not */
    w = where(head(BK_PUT), 1, 1); q[w++] = 3; w += bk_sevens(q + w, a, BK_PART); s = bk_sum(a, BK_PART); q[w++] = s & 0x7F; q[w++] = (uint8_t)(s >> 7);
    bk_answer(q, w, &again);
    CHECK(bk_reply[9] == BK_DONE && puts_ == 1 && !memcmp(mem + PSECT_AT + 0x1000u + 3u * 256u, a, BK_PART));
    q[w - 2u] ^= 1; bk_answer(q, w, &again); CHECK(bk_reply[9] == BK_SUM && puts_ == 1); q[w - 2u] ^= 1;
    bk_answer(q, w - 1u, &again); CHECK(bk_reply[9] == BK_BAD && puts_ == 1);

    /* ASK while held does not write the instrument's own state over the file's */
    w = head(BK_ASK); bk_answer(q, w, &again); CHECK(flushed == 1);

    /* END: answered, then the restart */
    CHECK(!again);
    w = head(BK_END); n = bk_answer(q, w, &again); CHECK(n == 7u && again == 1);

    /* a whole sector out and back in: GET all, WIPE, PUT all */
    {
        static uint8_t file[0x1000];
        for (i = 0; i < BK_PARTS; i++) {
            w = where(head(BK_GET), 2, 5); q[w++] = (uint8_t)i; bk_answer(q, w, &again);
            CHECK(bk_eights(file + i * BK_PART, BK_PART, bk_reply + 10, BK_PACKED));
        }
        CHECK(!memcmp(file, mem + BLOBS_AT + 5u * 0x1000u, 0x1000));
        memset(mem + BLOBS_AT + 5u * 0x1000u, 0x00, 0x1000);
        w = where(head(BK_WIPE), 2, 5); bk_answer(q, w, &again);
        for (i = 0; i < BK_PARTS; i++) {
            w = where(head(BK_PUT), 2, 5); q[w++] = (uint8_t)i; w += bk_sevens(q + w, file + i * BK_PART, BK_PART);
            s = bk_sum(file + i * BK_PART, BK_PART); q[w++] = s & 0x7F; q[w++] = (uint8_t)(s >> 7);
            CHECK(w <= 640u);                   /* (the platform's frame) */
            bk_answer(q, w, &again); CHECK(bk_reply[9] == BK_DONE);
        }
        CHECK(!memcmp(file, mem + BLOBS_AT + 5u * 0x1000u, 0x1000));
    }

    printf(bad ? "%d FAILED\n" : "rw_backup: all checks passed\n", bad);
    return bad != 0;
}
