/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Rodrigo Albano
 * Rick Wright 0.5 - the DRUMS engine: percussion synthesized from scratch, no samples of anything. One per track, as
 * the other engines; eight voices per track, each a drum struck (a drum struck again takes its own voice back).
 * Since 0.7 it stands on Rick Wright's own blocks (rw_dsp.h: pitch, the state-variable filter, tanh, noise).
 *
 *   a drum is up to four things sounding together, each with its own level and exponential decay:
 *     tone    a sine whose pitch starts SWEEP semitones up and falls to rest (an RC curve), through a tanh for the
 *             skin's bite: kicks, toms, rototoms, the heartbeat, blocks, bells, glasses
 *     noise   white noise through one two-pole filter (low / band / high-pass, its corner may sweep): snare wires,
 *             brushes, the air of a hat, wind and sweeps
 *     metal   six square oscillators at fixed inharmonic ratios through a band- or high-pass: hats, cymbals, the
 *             alarm, coins; quiet under a tone it is a bell's clang
 *     click   two milliseconds of unfiltered noise: the stick, a clock's tick
 *   and a RISE (the whole drum fades in before its decays start): cymbal swells, the reversed-feel cymbal, wind.
 *
 *   a kit is sixteen drums on the sixteen lowest keys (F3 .. G#4 at octave 0); the eleven keys above play the kit's
 *   tuned drum chromatically, five semitones down to five up (rototoms, toms, the glass). The map repeats every 27
 *   notes, so the sequencer, the arpeggiator and MIDI play it as any other track. Note-offs do nothing: a drum rings.
 *
 *   the sound's knobs: KIT (X1), TUNE (X2: +-12 semitones, 64 = as made), DECAY (X3: every decay shorter or longer,
 *   64 = as made), TONE (CUTOFF: 0 the tones alone .. 64 as made .. 127 the noise and metal alone). VOLUME, the
 *   track's fader, pan and sends are the track's as always; each drum has its own place left to right.
 *
 * The kits are named after what they are for, not sampled from it: TIME (tuned rototoms, clocks, a bell, an alarm),
 * SPEAK (a heartbeat, clocks, a till), NUMB (a dry seventies kit: deep kick, a big snare with a long tail), SHINE
 * (soft slow toms, brushes, cymbal swells, a glass), ONE (heavy toms and kick for the echo, a reversed-feel cymbal,
 * sweeps, wind). Every figure in the tables was chosen here; nothing is copied from a recording or another program.
 * Fixed point, integers only. RAM: 8 voices x 4 tracks, about 6 KiB. */
#define DR_VOICES 8u
#define DR_NDRUM 16u
enum { DN_LP, DN_BP, DN_HP };
typedef struct {
    char name[6];
    uint8_t pitch, sweep, swt, drv, tl, td;     /* tone: rest pitch (MIDI note), the drop and its time, bite 0..3, level, decay */
    uint8_t nl, nd, ncut, nq, ntype;            /* noise: level, decay, corner (MIDI note), resonance 0..127, DN_ */
    int8_t nsw;                                 /* its corner's sweep, x 10.8 semitones a second */
    uint8_t ml, md, mp, mcut;                   /* metal: level, decay, the lowest square (MIDI note), corner (>= 100: high-pass) */
    uint8_t ck, att;                            /* click level; the rise, x 10 ms */
    int8_t pan;                                 /* -64 .. 64 */
    uint8_t choke;                              /* drums of one group cut each other (a closed hat its open one) */
} drum_t;
/* a decay's (or the pitch drop's) time constant: 3 ms x 1.26^i, as the factor per control block (16 frames), Q16 */
static const uint16_t DR_K[32] = {58071, 59538, 60729, 61691, 62466, 63087, 63585, 63983, 64300, 64553, 64755, 64915, 65043, 65144, 65225, 65289,
    65340, 65380, 65412, 65438, 65458, 65474, 65487, 65497, 65505, 65511, 65517, 65521, 65524, 65526, 65528, 65530};
static const uint16_t DR_TAU_MS[32] = {3, 4, 5, 6, 8, 10, 12, 15, 19, 24, 30, 38, 48, 61, 76, 96, 121, 153, 192, 242, 305, 385, 484, 610, 769, 969, 1221, 1539,
    1939, 2443, 3078, 3878};
static const uint16_t DR_RATIO[6] = {4096, 6074, 7913, 10428, 10772, 15962};   /* the metal's squares: 1, 1.483, 1.932, 2.546, 2.630, 3.897 */

#define DR(name, p, sw, swt, drv, tl, td, nl, nd, nc, nq, nt, nsw, ml, md, mp, mc, ck, att, pan, ch) \
    {name, p, sw, swt, drv, tl, td, nl, nd, nc, nq, nt, nsw, ml, md, mp, mc, ck, att, pan, ch}
static const uint8_t DR_TUNED[DR_NKIT] = {5, 11, 5, 12, 5};   /* the drum the eleven upper keys play chromatically */
static const drum_t DR_KIT[DR_NKIT][DR_NDRUM] = {
    {   /* TIME: a tight kit, four tuned rototoms, the clocks, a bell and an alarm */
        DR("KICK",  34, 22, 6, 1, 127, 17,   20, 5, 100, 0, DN_LP, 0,     0, 0, 0, 0,       50, 0,   0, 0),
        DR("SNARE", 55, 8, 5, 0, 78, 13,     100, 16, 100, 20, DN_BP, 0,  0, 0, 0, 0,       26, 0,   0, 0),
        DR("HAT",   0, 0, 0, 0, 0, 0,        22, 6, 118, 0, DN_HP, 0,     73, 8, 96, 116,  0, 0,    20, 1),
        DR("OHAT",  0, 0, 0, 0, 0, 0,        21, 10, 118, 0, DN_HP, 0,    68, 19, 96, 114, 0, 0,    20, 1),
        DR("ROTO1", 50, 5, 10, 1, 114, 19,   24, 6, 96, 30, DN_BP, 0,     13, 12, 62, 90,   38, 0,   -30, 0),
        DR("ROTO2", 53, 5, 10, 1, 113, 19,   24, 6, 98, 30, DN_BP, 0,     13, 12, 65, 92,   38, 0,   -10, 0),
        DR("ROTO3", 57, 5, 10, 1, 108, 18,   23, 6, 100, 30, DN_BP, 0,    13, 12, 69, 94,   36, 0,   10, 0),
        DR("RIDE",  0, 0, 0, 0, 0, 0,        7, 12, 116, 0, DN_HP, 0,    59, 25, 93, 110,  13, 0,   25, 0),
        DR("TICK",  98, 0, 0, 0, 34, 2,      41, 1, 112, 40, DN_BP, 0,    0, 0, 0, 0,       55, 0,   -15, 0),
        DR("TOCK",  91, 0, 0, 0, 48, 3,      40, 2, 104, 40, DN_BP, 0,    0, 0, 0, 0,       56, 0,   15, 0),
        DR("BLOCK", 82, 3, 3, 0, 96, 6,     12, 2, 100, 40, DN_BP, 0,    0, 0, 0, 0,       48, 0,   0, 0),
        DR("BELL",  88, 0, 0, 0, 85, 26,    0, 0, 0, 0, DN_LP, 0,        30, 22, 76, 80,   26, 0,   -20, 0),
        DR("ALARM", 93, 0, 0, 0, 31, 24,     0, 0, 0, 0, DN_LP, 0,        68, 24, 81, 96,  25, 0,   20, 0),
        DR("CHIME", 96, 0, 0, 0, 95, 28,     0, 0, 0, 0, DN_LP, 0,        16, 20, 88, 99,   16, 0,   0, 0),
        DR("CRASH", 0, 0, 0, 0, 0, 0,        30, 20, 112, 0, DN_HP, 0,    55, 26, 90, 108, 5, 0,   -25, 0),
        DR("ROTO4", 60, 5, 10, 1, 108, 18,   22, 6, 102, 30, DN_BP, 0,    13, 12, 72, 96,   36, 0,   30, 0),
    },
    {   /* SPEAK: the heartbeat's two beats, clocks, a till and its coins, a hum, soft drums around them */
        DR("LUB",   29, 7, 9, 0, 127, 14,    12, 6, 60, 0, DN_LP, 0,      0, 0, 0, 0,       0, 0,    0, 0),
        DR("DUB",   27, 5, 8, 0, 127, 12,    10, 5, 58, 0, DN_LP, 0,       0, 0, 0, 0,       0, 0,    0, 0),
        DR("TICK",  100, 0, 0, 0, 27, 2,     41, 1, 114, 50, DN_BP, 0,    0, 0, 0, 0,       61, 0,   -25, 0),
        DR("TOCK",  93, 0, 0, 0, 41, 3,      41, 2, 106, 50, DN_BP, 0,    0, 0, 0, 0,       65, 0,   25, 0),
        DR("TICK2", 103, 0, 0, 0, 38, 1,     47, 1, 118, 50, DN_BP, 0,    0, 0, 0, 0,       66, 0,   0, 0),
        DR("KICK",  32, 14, 7, 0, 127, 16,   0, 0, 0, 0, DN_LP, 0,        0, 0, 0, 0,       17, 0,   0, 0),
        DR("TOM",   43, 4, 11, 0, 124, 19,   12, 6, 90, 10, DN_BP, 0,     0, 0, 0, 0,       19, 0,   -15, 0),
        DR("SWELL", 0, 0, 0, 0, 0, 0,        14, 24, 112, 0, DN_HP, 0,    55, 25, 91, 106,  0, 90,   15, 0),
        DR("TILL",  95, 0, 0, 0, 35, 21,     17, 4, 110, 30, DN_BP, 0,    52, 17, 88, 104,  41, 0,   -10, 0),
        DR("COINS", 0, 0, 0, 0, 0, 0,        15, 5, 116, 30, DN_BP, 0,    81, 12, 98, 112, 37, 0,   10, 0),
        DR("BELL",  86, 0, 0, 0, 85, 27,    0, 0, 0, 0, DN_LP, 0,        26, 22, 74, 82,   21, 0,   20, 0),
        DR("CHIME", 93, 0, 0, 0, 98, 28,     0, 0, 0, 0, DN_LP, 0,        13, 20, 85, 98,   13, 0,   -20, 0),
        DR("HUM",   24, 0, 0, 0, 110, 28,    0, 0, 0, 0, DN_LP, 0,        0, 0, 0, 0,       0, 30,   0, 0),
        DR("BLOCK", 79, 3, 3, 0, 91, 6,     12, 2, 98, 40, DN_BP, 0,     0, 0, 0, 0,       41, 0,   0, 0),
        DR("SWEEP", 0, 0, 0, 0, 0, 0,        90, 23, 70, 70, DN_BP, 3,   0, 0, 0, 0,       0, 60,   0, 0),
        DR("SNARE", 54, 6, 5, 0, 81, 12,     93, 15, 98, 15, DN_BP, 0,    0, 0, 0, 0,       23, 0,   0, 0),
    },
    {   /* NUMB: dry and wide - a deep kick, a big snare whose wires ring on like a plate, dead toms */
        DR("KICK",  30, 18, 7, 1, 127, 19,   15, 4, 90, 0, DN_LP, 0,      0, 0, 0, 0,       45, 0,   0, 0),
        DR("SNARE", 54, 7, 6, 1, 77, 14,    98, 21, 97, 15, DN_BP, 0,   0, 0, 0, 0,       27, 0,   0, 0),
        DR("HAT",   0, 0, 0, 0, 0, 0,        20, 5, 119, 0, DN_HP, 0,     74, 7, 97, 117,   0, 0,    25, 1),
        DR("OHAT",  0, 0, 0, 0, 0, 0,        18, 10, 119, 0, DN_HP, 0,    65, 20, 97, 115,  0, 0,    25, 1),
        DR("FLOOR", 36, 6, 10, 1, 127, 18,   18, 5, 88, 10, DN_BP, 0,     0, 0, 0, 0,       35, 0,   35, 0),
        DR("TOM2",  41, 6, 10, 1, 125, 17,   18, 5, 92, 10, DN_BP, 0,     0, 0, 0, 0,       35, 0,   10, 0),
        DR("TOM1",  46, 6, 10, 1, 120, 16,   18, 5, 96, 10, DN_BP, 0,     0, 0, 0, 0,       35, 0,   -20, 0),
        DR("RIDE",  0, 0, 0, 0, 0, 0,        6, 12, 116, 0, DN_HP, 0,    55, 25, 92, 109,  13, 0,   30, 0),
        DR("RIM",   76, 2, 2, 0, 77, 4,     23, 2, 104, 50, DN_BP, 0,    0, 0, 0, 0,       69, 0,   -10, 0),
        DR("SNAR2", 56, 6, 5, 0, 86, 11,    95, 13, 100, 15, DN_BP, 0,  0, 0, 0, 0,       30, 0,   0, 0),
        DR("KICK2", 33, 14, 6, 0, 127, 16,   11, 4, 90, 0, DN_LP, 0,      0, 0, 0, 0,       33, 0,   0, 0),
        DR("CRASH", 0, 0, 0, 0, 0, 0,        32, 22, 112, 0, DN_HP, 0,    59, 27, 89, 107, 5, 0,   -30, 0),
        DR("CHINA", 0, 0, 0, 0, 0, 0,        60, 20, 104, 20, DN_BP, 0,   74, 23, 82, 98,  11, 0,   30, 0),
        DR("LOW",   32, 5, 11, 1, 127, 20,   15, 5, 84, 10, DN_BP, 0,     0, 0, 0, 0,       30, 0,   40, 0),
        DR("TAMB",  0, 0, 0, 0, 0, 0,        26, 8, 120, 0, DN_HP, 0,     46, 11, 101, 118, 10, 0,   -35, 0),
        DR("SLAP",  0, 0, 0, 0, 0, 0,        127, 10, 86, 40, DN_BP, 0,   0, 0, 0, 0,       60, 0,   0, 0),
    },
    {   /* SHINE: soft, wide and slow - mallets on toms, brushes, cymbals that swell, a glass */
        DR("KICK",  31, 10, 8, 0, 127, 18,   0, 0, 0, 0, DN_LP, 0,        0, 0, 0, 0,       9, 0,    0, 0),
        DR("BRUSH", 0, 0, 0, 0, 0, 0,        127, 17, 101, 5, DN_BP, 0,   0, 0, 0, 0,       0, 4,    -10, 0),
        DR("HAT",   0, 0, 0, 0, 0, 0,        18, 6, 118, 0, DN_HP, 0,     55, 8, 95, 115,   0, 0,    25, 1),
        DR("OHAT",  0, 0, 0, 0, 0, 0,        18, 12, 118, 0, DN_HP, 0,    54, 21, 95, 113,  0, 0,    25, 1),
        DR("TOM3",  38, 4, 13, 0, 127, 22,   8, 8, 80, 0, DN_LP, 0,       0, 0, 0, 0,       11, 0,   45, 0),
        DR("TOM2",  43, 4, 13, 0, 127, 21,   9, 8, 84, 0, DN_LP, 0,       0, 0, 0, 0,       11, 0,   0, 0),
        DR("TOM1",  47, 4, 13, 0, 127, 21,   9, 8, 88, 0, DN_LP, 0,       0, 0, 0, 0,       11, 0,   -45, 0),
        DR("SWELL", 0, 0, 0, 0, 0, 0,        15, 26, 112, 0, DN_HP, 0,    55, 27, 90, 106,  0, 150,  -20, 0),
        DR("SWEL2", 0, 0, 0, 0, 0, 0,        56, 27, 100, 10, DN_BP, 0,   48, 28, 84, 100,  0, 250,  20, 0),
        DR("RIDE",  94, 0, 0, 0, 24, 22,     0, 0, 0, 0, DN_LP, 0,        48, 26, 91, 108,  8, 0,   30, 0),
        DR("GHOST", 55, 5, 5, 0, 40, 11,     57, 13, 100, 10, DN_BP, 0,   0, 0, 0, 0,       8, 0,   0, 0),
        DR("MALLT", 0, 0, 0, 0, 0, 0,        14, 22, 110, 0, DN_HP, 0,    76, 25, 88, 104,  0, 40,   0, 0),
        DR("GLASS", 84, 0, 0, 0, 108, 28,    0, 0, 0, 0, DN_LP, 0,        0, 0, 0, 0,       0, 12,   0, 0),
        DR("GLAS2", 91, 0, 0, 0, 108, 28,     0, 0, 0, 0, DN_LP, 0,        0, 0, 0, 0,       0, 12,   15, 0),
        DR("SHAKE", 0, 0, 0, 0, 0, 0,        64, 7, 116, 10, DN_BP, 0,    0, 0, 0, 0,       0, 2,    -30, 0),
        DR("KICK2", 34, 8, 8, 0, 127, 16,    0, 0, 0, 0, DN_LP, 0,        0, 0, 0, 0,       10, 0,    0, 0),
    },
    {   /* ONE: heavy - a kick and toms made for the echo, a cymbal that rises and cuts, sweeps, wind */
        DR("KICK",  29, 30, 6, 2, 107, 20,   21, 5, 96, 0, DN_LP, 0,      0, 0, 0, 0,       76, 0,   0, 0),
        DR("SNARE", 53, 10, 6, 2, 80, 14,   92, 18, 96, 20, DN_BP, 0,   0, 0, 0, 0,       36, 0,   0, 0),
        DR("HAT",   0, 0, 0, 0, 0, 0,        24, 6, 117, 0, DN_HP, 0,     69, 8, 94, 115,  0, 0,    20, 1),
        DR("OHAT",  0, 0, 0, 0, 0, 0,        21, 11, 117, 0, DN_HP, 0,    59, 20, 94, 113, 0, 0,    20, 1),
        DR("TOM3",  36, 10, 9, 2, 111, 21,   17, 6, 86, 10, DN_BP, 0,     0, 0, 0, 0,       44, 0,   40, 0),
        DR("TOM2",  40, 10, 9, 2, 111, 20,   18, 6, 90, 10, DN_BP, 0,     0, 0, 0, 0,       44, 0,   0, 0),
        DR("TOM1",  45, 10, 9, 2, 111, 19,   18, 6, 94, 10, DN_BP, 0,     0, 0, 0, 0,       45, 0,   -40, 0),
        DR("REV",   0, 0, 0, 0, 0, 0,        21, 6, 112, 0, DN_HP, 0,     59, 7, 90, 106,  0, 120,  0, 0),
        DR("SWPUP", 0, 0, 0, 0, 0, 0,        109, 24, 60, 90, DN_BP, 4,   0, 0, 0, 0,       0, 30,   -20, 0),
        DR("SWPDN", 0, 0, 0, 0, 0, 0,        56, 24, 112, 90, DN_BP, -4, 0, 0, 0, 0,       0, 5,    20, 0),
        DR("WIND",  0, 0, 0, 0, 0, 0,        87, 27, 84, 60, DN_BP, 1,   0, 0, 0, 0,       0, 100,  0, 0),
        DR("CRASH", 0, 0, 0, 0, 0, 0,        33, 23, 110, 0, DN_HP, 0,    52, 27, 88, 106, 7, 0,   -30, 0),
        DR("THUD",  24, 12, 10, 1, 127, 23,  0, 0, 0, 0, DN_LP, 0,        0, 0, 0, 0,       20, 0,   0, 0),
        DR("ZAP",   60, 48, 8, 1, 110, 13,   0, 0, 0, 0, DN_LP, 0,        0, 0, 0, 0,       10, 0,   10, 0),
        DR("RIDE",  0, 0, 0, 0, 0, 0,        7, 12, 115, 0, DN_HP, 0,    61, 25, 91, 109,  17, 0,   30, 0),
        DR("KICK2", 31, 24, 5, 1, 120, 16,   15, 4, 96, 0, DN_LP, 0,      0, 0, 0, 0,       70, 0,   0, 0),
    },
};
#undef DR

typedef struct {
    const drum_t *d;                            /* 0: the voice is free */
    uint32_t ph, seed, age;
    uint32_t mph[6], minc[6];
    int32_t base8, poff;                        /* the rest pitch and what is left of the drop, Q8 semitones */
    int32_t at, an, am, ac;                     /* the four levels now, Q23 */
    int32_t et, en, em;                         /* as the last block left them at its end (x the rise), Q15 */
    int32_t rise, rstep;                        /* Q15 */
    int32_t ncut8;
    rw_sv_k cn, cm;
    rw_sv_s sn, sm;
    uint16_t kt, kn, km, kp;
    int16_t gl, gr;
    uint8_t id, choke;
} drvoice_t;
typedef struct { drvoice_t v[DR_VOICES]; uint32_t busy, age; } drpart_t;
static drpart_t drp[NPART];
static volatile uint8_t dr_ui_last[NPART];      /* the drum struck last (0..15) and, in bit 7 .. 4, its key of the tuned
                                                 * eleven + 1 (0: not one of them): the play page's curves */

static inline int32_t dr_tune8(const uint8_t *pv) { return ((int32_t)sp_in(pv, SP_E2, 192) - 96) * 32; }   /* TUNE: an eighth of a semitone a step, Q8 */
static uint32_t dr_kit(const uint8_t *pv) { return pv[SP_E1] < DR_NKIT ? pv[SP_E1] : DR_NKIT - 1u; }
/* note -> the kit's drum; *semi: the tuned keys' transposition */
static uint32_t dr_map(uint32_t kit, uint32_t note, int32_t *semi)
{
    uint32_t k = (note + 82u) % 27u;            /* (53, the FM-1's lowest key at octave 0, is drum 0) */
    *semi = 0;
    if (k < DR_NDRUM) return k;
    *semi = (int32_t)k - 21;
    return DR_TUNED[kit];
}
static uint32_t dr_dec(uint32_t idx, const uint8_t *pv)   /* a decay with the sound's DECAY knob: +-8 steps of 1.26 */
{
    return (uint32_t)clampi((int32_t)idx + (int32_t)sp_in(pv, SP_E3, 16) - 8, 0, 31);
}
static void dr_tone_bal(const uint8_t *pv, int32_t *tone, int32_t *noise)   /* TONE: Q7 gains */
{
    int32_t t = pv[SP_CUTOFF] >> 1;         /* (the track's CUTOFF value, 0 .. 254) */
    *tone = t <= 64 ? 128 : (127 - t) * 128 / 63;
    *noise = t >= 64 ? 128 : t * 2;
}

static void dr_note_on(uint32_t p, uint32_t note, uint32_t vel)
{
    drpart_t *s = &drp[p];
    const uint8_t *pv = pt[p].p->v;
    uint32_t kit = dr_kit(pv), i, best = 0, j;
    int32_t semi, velq = (int32_t)(vel * vel * 2u), tg, ng, lvl;
    uint32_t id = dr_map(kit, note, &semi);
    const drum_t *d = &DR_KIT[kit][id];
    drvoice_t *w = 0;
    dr_tone_bal(pv, &tg, &ng);
    for (i = 0; i < DR_VOICES; i++) {           /* its own voice back; else a free one; else the oldest */
        drvoice_t *q = &s->v[i];
        if (q->d && q->choke && q->choke == d->choke && q->id != id) { q->kt = q->kn = q->km = DR_K[3]; q->rise = 32768; }
        if (q->d == d && q->base8 == ((int32_t)d->pitch + semi) * 256 + dr_tune8(pv)) w = q;
    }
    if (!w) {
        for (i = 0; i < DR_VOICES; i++) {
            if (!s->v[i].d) { best = i; break; }
            if (s->v[i].age < s->v[best].age) best = i;
        }
        w = &s->v[best];
        w->sn.s1 = w->sn.s2 = w->sm.s1 = w->sm.s2 = 0;
        w->et = w->en = w->em = 0;
    }
    w->d = d; w->id = (uint8_t)id; w->choke = d->choke; w->age = ++s->age;
    w->ph = 0;
    if (!w->seed) w->seed = 0x9E3779B9u ^ (uint32_t)(p * 977u + (uint32_t)(w - s->v) * 131u + 1u);
    w->base8 = ((int32_t)d->pitch + semi) * 256 + dr_tune8(pv);
    w->poff = (int32_t)d->sweep * 256;
    lvl = velq >> 2;                            /* Q13 at full velocity: 8064 */
    w->at = ((lvl * d->tl / 127) * tg >> 7) << 10;   /* Q23 */
    w->an = ((lvl * d->nl / 127) * ng >> 7) << 10;
    w->am = ((lvl * d->ml / 127) * ng >> 7) << 10;
    w->ac = (lvl * d->ck / 127) << 10;
    w->kt = DR_K[dr_dec(d->td, pv)]; w->kn = DR_K[dr_dec(d->nd, pv)]; w->km = DR_K[dr_dec(d->md, pv)];
    w->kp = DR_K[d->swt & 31u];
    w->rise = d->att ? 0 : 32768;
    w->rstep = d->att ? (int32_t)(32768u * 16u * 100u / ((uint32_t)d->att * 44100u)) + 1 : 0;   /* per block: 10 ms x att */
    w->ncut8 = clampi(((int32_t)d->ncut + (d->ncut ? semi : 0)) * 256 + dr_tune8(pv) / 3, 0, 136 << 8);
    rw_sv_set(&w->cn, w->ncut8, 8192 - (int32_t)d->nq * 60);
    rw_sv_set(&w->cm, clampi(((int32_t)d->mcut + semi) * 256, 0, 136 << 8), 5000);
    if (d->ml) {
        uint32_t inc0 = rw_pitch(((int32_t)d->mp + semi) * 256 + dr_tune8(pv));
        for (j = 0; j < 6u; j++) w->minc[j] = (uint32_t)(((uint64_t)inc0 * DR_RATIO[j]) >> 12);
    }
    {
        int32_t pan = d->pan;
        w->gl = (int16_t)(4096 - (pan > 0 ? pan : 0) * 48);
        w->gr = (int16_t)(4096 + (pan < 0 ? pan : 0) * 48);
    }
    s->busy = 1;
    dr_ui_last[p] = (uint8_t)(id | ((note + 82u) % 27u >= DR_NDRUM ? (uint32_t)(semi + 6) << 4 : 0u));
}

static void dr_release_part(uint32_t p)         /* another sound, panic: the drums stop within a few ms */
{
    uint32_t i;
    for (i = 0; i < DR_VOICES; i++)
        if (drp[p].v[i].d) { drvoice_t *q = &drp[p].v[i]; q->kt = q->kn = q->km = DR_K[3]; q->rise = 32768; }
}
static int dr_quiet(void)
{
    uint32_t p;
    for (p = 0; p < NPART; p++)
        if (drp[p].busy) return 0;
    return 1;
}

static int dr_render(uint32_t p, int32_t *out)
{
    drpart_t *s = &drp[p];
    /* (0.9.2) the kit sounds SP_LIFT (6 dB) louder at the same VOLUME, so that a sound switched to DRUMS on the edit
     * pages is about as loud as it was: VOLUME is read SP_LIFT steps up. As for every engine the part to 0 dB is in
     * the voices, before DRIVE, and the part above behind it - the first SP_LIFT steps of that here (`post`), the
     * rest in the mixer as always. A stored kit had SP_LIFT taken off its VOLUME (rw_store.h) and sounds as it did */
    int32_t d = (int32_t)sp_in(pt[p].p->v, SP_LEVEL, 200), post = d <= 128 - SP_LIFT ? 4096 : rw_db_q12(d >= 128 ? SP_LIFT : d - (128 - SP_LIFT));
    int32_t gain = !d ? 0 : d >= 128 - SP_LIFT ? 2500 : (2500 * rw_db_q12(d - (128 - SP_LIFT))) >> 12;
    uint32_t i, k, busy = 0;
    if (!s->busy) return 0;
    if (!pt[p].p->v[SP_PUSH]) gain = (gain * post) >> 12;   /* (no DRIVE: all of it in the voices) */
    for (k = 0; k < DR_VOICES; k++) {
        drvoice_t *w = &s->v[k];
        const drum_t *d = w->d;
        int32_t et0, en0, em0, det, den, dem, ec, gl, gr, drv, hp_m;
        uint32_t ph, inc, seed, nt;
        if (!d) continue;
        busy++;
        et0 = w->et; en0 = w->en; em0 = w->em;
        /* the block's end: the rise first, the decays once it is up; the pitch falls from the stroke */
        if (w->rise < 32768) { w->rise += w->rstep; if (w->rise > 32768) w->rise = 32768; }
        else {
            w->at = (int32_t)(((int64_t)w->at * w->kt) >> 16);
            w->an = (int32_t)(((int64_t)w->an * w->kn) >> 16);
            w->am = (int32_t)(((int64_t)w->am * w->km) >> 16);
        }
        w->et = (int32_t)(((int64_t)(w->at >> 8) * w->rise) >> 15);
        w->en = (int32_t)(((int64_t)(w->an >> 8) * w->rise) >> 15);
        w->em = (int32_t)(((int64_t)(w->am >> 8) * w->rise) >> 15);
        ec = w->ac >> 8;
        w->ac = (w->ac >> 1) + (w->ac >> 2);    /* the click: gone in 2 ms */
        w->poff = (int32_t)(((int64_t)w->poff * w->kp) >> 16);
        if (d->nsw && d->nl) {
            w->ncut8 = clampi(w->ncut8 + d->nsw, 24 << 8, 130 << 8);
            rw_sv_set(&w->cn, w->ncut8, 8192 - (int32_t)d->nq * 60);
        }
        if (w->rise >= 32768 && w->et + w->en + w->em < 6 && ec < 6 && et0 + en0 + em0 < 6) { w->d = 0; continue; }
        det = (w->et - et0) >> 4; den = (w->en - en0) >> 4; dem = (w->em - em0) >> 4;
        inc = d->tl ? rw_pitch(w->base8 + w->poff) : 0;
        ph = w->ph; seed = w->seed; nt = d->ntype; drv = d->drv; hp_m = d->mcut >= 100;
        gl = w->gl; gr = w->gr;
        for (i = 0; i < CTL; i++) {
            int32_t x = 0, n = 0, lp, bp, hp;
            if (et0 | det) {
                int32_t t = rw_sin(ph);
                if (drv) t = rw_tanh(t << drv);
                x = (t * et0) >> 15;
                ph += inc;
            }
            if (en0 | den | ec) {
                n = (int32_t)rw_noise(&seed) - 32768;
                if (en0 | den) {
                    rw_sv_run(&w->cn, &w->sn, n, &lp, &bp, &hp);
                    x += ((nt == DN_LP ? lp : nt == DN_BP ? bp : hp) * en0) >> 14;
                }
                x += (n * ec) >> 15;
            }
            if (em0 | dem) {
                int32_t m = 0;
                uint32_t *mp = w->mph;
                mp[0] += w->minc[0]; m += (int32_t)(mp[0] >> 31);
                mp[1] += w->minc[1]; m += (int32_t)(mp[1] >> 31);
                mp[2] += w->minc[2]; m += (int32_t)(mp[2] >> 31);
                mp[3] += w->minc[3]; m += (int32_t)(mp[3] >> 31);
                mp[4] += w->minc[4]; m += (int32_t)(mp[4] >> 31);
                mp[5] += w->minc[5]; m += (int32_t)(mp[5] >> 31);
                rw_sv_run(&w->cm, &w->sm, (m - 3) * 8192, &lp, &bp, &hp);
                x += ((hp_m ? hp : bp) * em0) >> 14;
            }
            et0 += det; en0 += den; em0 += dem;
            x = (clampi(x, -131071, 131071) * gain) >> 13;
            out[2u * i] += (x * gl) >> 12;
            out[2u * i + 1u] += (x * gr) >> 12;
        }
        w->ph = ph; w->seed = seed;
    }
    if (pt[p].p->v[SP_PUSH]) {                  /* (0.7) DRIVE, the play page's fourth knob: the kit through 2 tanh(x / 2), 0 .. 24 dB in, the level kept */
        int32_t push = rw_db_q12((int32_t)sp_in(pt[p].p->v, SP_PUSH, 96)) >> 4, back = (32768 * 512) / (256 + push);
        for (i = 0; i < 2u * CTL; i++) out[i] = (int32_t)(((int64_t)((rw_loop((rw_lim(out[i], -131071, 131071) * push) >> 8) * back) >> 15) * post) >> 12);
    }
    s->busy = busy;
    return busy != 0;
}
