/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Rodrigo Albano
 * Rick Wright 0.9 - the backup over USB: tools/rw_backup.html (a page in a browser with Web MIDI) reads everything
 * the instrument keeps - settings, the user's programs, the working session, the loop library - into one file, and
 * writes such a file back.
 *
 * System exclusive on the USB-MIDI port, F0 7D 'R' 'W' op ... F7 (7D: not for commerce). Every request is answered
 * once, with the same op. The storage is named by area and 4 KiB sector, never by address: the areas are this
 * table's and nothing else can be reached.
 *
 *   01 ASK                               -> 01, protocol (1), state (0 ready, 1 the transport runs, 2 no storage),
 *                                           areas, a sector count for each (two bytes, low seven bits first), then
 *                                           the version's letters
 *   02 GET  area, sector (2), part       -> 02, area, sector (2), part, status, 256 bytes as a bit stream, their sum
 *   03 WIPE area, sector (2)             -> 03, area, sector (2), status. The first WIPE holds the instrument still
 *   04 PUT  area, sector (2), part, 256 bytes as a bit stream, their sum
 *                                        -> 04, area, sector (2), part, status
 *   05 END                               -> 05, 0, and the instrument starts again from what was written
 *
 * A sector is sixteen parts of 256 bytes. The bit stream: the bytes' bits in a row, high bit first, cut into sevens
 * (the last one filled with zeros) - 293 bytes for 256. The sum: the bytes added up, fourteen bits, low seven first.
 * Status: 0 done, 1 not understood or outside the areas, 2 the storage failed, 3 the sum is wrong, 4 PUT before WIPE.
 *
 * ASK writes first what the instrument still had waiting to be saved, so a backup is the instrument as it stands;
 * it does so only while the transport stands (state 1 otherwise: stop and ask again). What is stored keeps its own
 * marks and checksums, so a file from another version is checked when the instrument starts, as any stored data. */

#if defined(RW_HOST) && !defined(RW_BACKUP_TEST)   /* the host build keeps its storage in memory: nothing to back up */
static int backup_poll(void) { return 0; }
#else
enum { BK_ASK = 1, BK_GET, BK_WIPE, BK_PUT, BK_END };
enum { BK_DONE, BK_BAD, BK_FAILED, BK_SUM, BK_NOT_HELD };
#define BK_PART 256u
#define BK_PARTS 16u
#define BK_PACKED ((BK_PART * 8u + 6u) / 7u)     /* 293 */

static const struct { uint32_t at, sectors; } BK_AREA[] = {
    {SETTINGS_AT, 1u},                          /* the settings */
    {PSECT_AT, NPSECT},                         /* the user's programs */
    {BLOBS_AT, NBLOB},                          /* the working session: the loops, the sounds as edited */
    {SLOTS_AT, NBLOB * SLOT_SECT},              /* the loop library */
};
#define BK_AREAS (sizeof BK_AREA / sizeof BK_AREA[0])

static uint8_t bk_held, bk_shown;
static uint8_t bk_bytes[BK_PART], bk_reply[16 + BK_PACKED + 2 + 1];

/* bytes -> sevens, and back (n bytes out of exactly the sevens they need; 0: the count is wrong) */
static uint32_t bk_sevens(uint8_t *out, const uint8_t *in, uint32_t n)
{
    uint32_t acc = 0, bits = 0, w = 0, i;
    for (i = 0; i < n; i++) {
        acc = acc << 8 | in[i]; bits += 8u;
        while (bits >= 7u) { bits -= 7u; out[w++] = (uint8_t)(acc >> bits & 0x7Fu); }
    }
    if (bits) out[w++] = (uint8_t)(acc << (7u - bits) & 0x7Fu);
    return w;
}
static uint32_t bk_eights(uint8_t *out, uint32_t n, const uint8_t *in, uint32_t count)
{
    uint32_t acc = 0, bits = 0, w = 0, i;
    if (count != (n * 8u + 6u) / 7u) return 0;
    for (i = 0; i < count; i++) {
        acc = acc << 7 | (in[i] & 0x7Fu); bits += 7u;
        if (bits >= 8u) { bits -= 8u; if (w < n) out[w++] = (uint8_t)(acc >> bits); }
    }
    return w == n;
}
static uint32_t bk_sum(const uint8_t *p, uint32_t n)
{
    uint32_t s = 0, i;
    for (i = 0; i < n; i++) s += p[i];
    return s & 0x3FFFu;
}
/* the place a request names: its flash offset, or 0 */
static uint32_t bk_place(const uint8_t *q, uint32_t part)
{
    uint32_t area = q[0], sector = (uint32_t)q[1] | (uint32_t)q[2] << 7;
    if (area >= BK_AREAS || sector >= BK_AREA[area].sectors || part >= BK_PARTS) return 0;
    return BK_AREA[area].at + sector * 0x1000u + part * BK_PART;
}
static void bk_flush(void);                     /* (the shell's: write what waits) */
static int bk_transport(void);                  /* (the shell's: does the transport run) */
static void bk_hold(void);                      /* (the shell's: everything silent, the transport stopped) */

/* one request (the bytes between F0 and F7) -> its answer in bk_reply; the answer's length, 0: not for us */
static uint32_t bk_answer(const uint8_t *q, uint32_t n, int *again)
{
    uint32_t w = 0, i, at, took;
    uint8_t *r = bk_reply;
    if (n < 4u || q[0] != 0x7Du || q[1] != 'R' || q[2] != 'W') return 0;
    r[w++] = 0xF0; r[w++] = 0x7D; r[w++] = 'R'; r[w++] = 'W'; r[w++] = q[3];
    q += 4; n -= 4u;
    switch (r[4]) {
    case BK_ASK: {
        const char *v = APP_VER;
        uint32_t state = !flash_ok ? 2u : bk_transport() ? 1u : 0u;
        if (!state && !bk_held) bk_flush();
        r[w++] = 1; r[w++] = (uint8_t)state; r[w++] = (uint8_t)BK_AREAS;
        for (i = 0; i < BK_AREAS; i++) { r[w++] = BK_AREA[i].sectors & 0x7Fu; r[w++] = BK_AREA[i].sectors >> 7 & 0x7Fu; }
        for (i = 0; v[i] && i < 16u; i++) r[w++] = (uint8_t)v[i] & 0x7Fu;
        break;
    }
    case BK_GET:
        if (n != 4u) return 0;
        for (i = 0; i < 4u; i++) r[w++] = q[i];
        at = bk_place(q, q[3]);
        if (!at) { r[w++] = BK_BAD; break; }
        if (!flash_ok || st_read(at, bk_bytes, BK_PART)) { r[w++] = BK_FAILED; break; }
        r[w++] = BK_DONE;
        w += bk_sevens(r + w, bk_bytes, BK_PART);
        i = bk_sum(bk_bytes, BK_PART); r[w++] = i & 0x7Fu; r[w++] = (uint8_t)(i >> 7);
        break;
    case BK_WIPE:
        if (n != 3u) return 0;
        for (i = 0; i < 3u; i++) r[w++] = q[i];
        at = bk_place(q, 0);
        if (!at) { r[w++] = BK_BAD; break; }
        if (!bk_held) { bk_held = 1; bk_shown = 0; bk_hold(); }
        fm1_wdt_feed();
        r[w++] = flash_ok && !fl_erase4k(at, &took) ? BK_DONE : BK_FAILED;
        break;
    case BK_PUT:
        if (n < 4u) return 0;
        for (i = 0; i < 4u; i++) r[w++] = q[i];
        at = bk_place(q, q[3]);
        if (!at || n != 4u + BK_PACKED + 2u || !bk_eights(bk_bytes, BK_PART, q + 4, BK_PACKED)) { r[w++] = BK_BAD; break; }
        if (bk_sum(bk_bytes, BK_PART) != ((uint32_t)q[4u + BK_PACKED] | (uint32_t)q[5u + BK_PACKED] << 7)) { r[w++] = BK_SUM; break; }
        if (!bk_held) { r[w++] = BK_NOT_HELD; break; }
        fm1_wdt_feed();
        r[w++] = flash_ok && !fl_write(at, bk_bytes, BK_PART) ? BK_DONE : BK_FAILED;
        break;
    case BK_END:
        r[w++] = 0;
        *again = 1;
        break;
    default:
        return 0;
    }
    r[w++] = 0xF7;
    return w;
}

#ifndef RW_BACKUP_TEST
/* the main loop, every pass, before platform_poll: 1 while a file is being written back (nothing else runs) */
static int backup_poll(void)
{
    const uint8_t *q;
    uint32_t n, w;
    int again = 0;
    if (ota_frame_get(&q, &n) && (w = bk_answer(q, n, &again)) != 0) {
        ota_frame_done();
        if (usb.config) ota_wire_send(bk_reply, w);
        if (again) {                            /* the answer out, then from the start */
            uint32_t t0 = fm1_ms;
            while (so_w != so_r && fm1_ms - t0 < 500u) { fm1_wdt_feed(); platform_poll(); }
            fm1_delay_ms(50);
            fm1_reboot();
        }
    }
    if (bk_held && !bk_shown) {
        bk_shown = 1;
        lcd_fill(0, 0, 240, 240, C_BLACK);
        draw_text_box(0, 84, 240, &FONT_L, "RESTORING", RW_CREAM, 1);
        draw_text_box(0, 124, 240, &FONT_S, "A BACKUP IS BEING WRITTEN", RW_MUTED, 1);
        draw_text_box(0, 146, 240, &FONT_S, "KEEP THE CABLE IN", RW_MUTED, 1);
    }
    return bk_held;
}
#endif
#endif
