/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Rodrigo Albano
 * Rick Wright - the POLY engine (0.6): its own polyphonic subtractive voice, written from scratch on rw_dsp.h. It
 * takes the place of the two-oscillator voice the fork started from; the parameters (and so the programs) are the
 * same ones, read the same way, so a program sounds as it did.
 *
 *   the voices      eight, shared by the four tracks. POLY takes them in turn; DUAL two per key, detuned and panned
 *                   apart; UNISON a group of 1 .. 8 for one key; MONO a group of one. Groups play legato (a key
 *                   still down: the pitch moves, nothing restarts) and fall back to the key still held
 *   one voice       two oscillators (sawtooth, pulse or both; OSC 2 with its interval and fine tune, hard sync to
 *                   OSC 1, OSC 2 bending OSC 1's frequency: X-MOD) and noise into a mixer; the mixer's output through
 *                   a tanh (DRIVE pushes into it) into the filter - the 12 dB state-variable one read as low, high,
 *                   band, notch or anywhere between low and high (SEM), or the 24 dB ladder; a knee; the amplifier;
 *                   its place in the stereo picture
 *   control         every 16 frames: two RC envelopes (filter, amplifier), the track's LFO as this voice sees it
 *                   (its own phase in SPREAD, its own fade-in), glide, key and velocity tracking, the wheel
 *   VINTAGE         each of the eight voices is a little off in tune, cutoff and envelope times, and wanders
 *
 * What a track's sound needs once per block for all its voices (the knobs turned into the numbers the voices use,
 * the LFO) is the part (part_t); the STRINGS and DRUMS engines read a few of its numbers too.
 * The LEAD engine (rw_lead.h) is a voice of this file with a third oscillator and a feedback path. */

/* ---- the envelope: an RC stage per segment, level Q24 */
#define RW_ENV_ONE (1 << 24)
#define RW_ENV_FLOOR 2048                       /* -78 dB: under this a fading voice is over */
enum { RW_REST, RW_RISING, RW_FALLING, RW_HOLDING, RW_FADING };
typedef struct { uint32_t seg; int32_t lvl; } rw_env_t;
#define RW_RC(lvl, to, k) ((int32_t)(((int64_t)((to) - (lvl)) * (int32_t)(k)) >> 24))

/* rise, fall, fade: the knobs 0 .. 127; hold: the sustain level Q24; stretch: this voice's times, +-n/128 */
static inline void rw_env_run(rw_env_t *e, uint32_t rise, uint32_t fall, int32_t hold, uint32_t fade, int32_t down, int32_t stretch)
{
    int32_t k;
    if (down && e->seg == RW_FADING) e->seg = RW_RISING;   /* (the key again while it fades: up from where it is) */
    if (!down && e->seg != RW_REST) e->seg = RW_FADING;
    switch (e->seg) {
    case RW_RISING:                             /* towards 1 3/8, cut at 1: the curve of a capacitor that never arrives */
        k = (int32_t)RW_RISE[rise & 127u]; k += (int32_t)(((int64_t)k * stretch) >> 7);
        e->lvl += RW_RC(e->lvl, RW_ENV_ONE + (RW_ENV_ONE * 3 >> 3), k);
        if (e->lvl >= RW_ENV_ONE) { e->lvl = RW_ENV_ONE; e->seg = RW_FALLING; }
        break;
    case RW_FALLING:                            /* towards the sustain level, and a slope of 1/2^20 a block so it gets there */
        k = (int32_t)RW_FALL[fall & 127u]; k += (int32_t)(((int64_t)k * stretch) >> 7);
        e->lvl += RW_RC(e->lvl, hold, k) - 16;
        if (e->lvl <= hold + 64) { e->lvl = hold; e->seg = RW_HOLDING; }
        break;
    case RW_HOLDING:
        e->lvl = hold;                          /* (the knob moves it) */
        break;
    case RW_FADING:
        k = (int32_t)RW_FALL[fade & 127u]; k += (int32_t)(((int64_t)k * stretch) >> 7);
        e->lvl += RW_RC(e->lvl, 0, k) - 32;     /* (the slope ends the tail: the RC alone never does) */
        if (e->lvl < RW_ENV_FLOOR) { e->lvl = 0; e->seg = RW_REST; }
        break;
    default:
        e->lvl = 0;
    }
}

/* ---- a track's sound, once per block */
/* (0.3) VOLUME 101 .. 127 goes on above the square law in steps of 2/3 dB (2^((v - 100) / 9), Q12), taken in the
 * mixer before the track's output stage */
static const uint16_t RW_VOL_OVER[28] = {4096, 4424, 4778, 5161, 5574, 6020, 6502, 7023, 7585, 8192, 8848, 9556, 10321, 11148,
    12040, 13004, 14045, 15170, 16384, 17696, 19112, 20643, 22295, 24080, 26008, 28090, 30339, 32768};
typedef struct {
    const patch_t *p;
    uint32_t eng;                               /* the track's engine this block, ENG_* */
    /* the LFO: one per track */
    uint32_t lfo_ph, lfo_was, lfo_next, lfo_seed;   /* the phase; the random shapes' last and next value */
    int32_t lfo_val;                            /* this block, -32768 .. 32767 */
    /* what moves slowly */
    int32_t cut_sm, res_sm;                     /* CUTOFF and RESO, Q8, gliding to the knob in ~25 ms */
    int32_t bend_sm, bend8;                     /* the bend gliding (Q16 semitones, ~6 ms), and in Q8 */
    int32_t last_pitch16;                       /* the key before: where a glide starts */
    /* the knobs as the voices use them */
    uint32_t shape[2], pw[2], sync, xmod, kind, glide;
    int32_t mix[3], mix_noise, push;            /* the mixer's levels 0 .. 126 (the third: LEAD's OSC 3), DRIVE's gain Q12 */
    int32_t damp, fb;                           /* the resonance as the 12 dB filter takes it (2R, Q12) and the ladder (Q10) */
    int32_t w_lo, w_band, w_hi;                 /* how the 12 dB filter's three outputs are read, /128 */
    int32_t o2_off8, o2_env;                    /* OSC 2: its interval and fine tune (Q8), the filter envelope on its pitch */
    int32_t env_cut, key_cut, vel_cut;          /* onto the cutoff */
    int32_t lfo_pd, lfo_cut, lfo_pw, lfo_amp, wheel_q;
    int32_t hold_f, hold_a;                     /* the sustain levels, Q24 */
    int32_t age;                                /* VINTAGE 0 .. 127 */
    int32_t gain_q12, boost_q12;                /* VOLUME: in the voices (to 100), in the mixer (above) */
    int32_t o3_off8, loop_q;                    /* (LEAD) OSC 3's detune Q8, the feedback 0 .. 127 */
} part_t;
static part_t pt[NPART] = {
    {.p = &live_p[0], .last_pitch16 = 60 << 16, .lfo_seed = 0x2545F491u}, {.p = &live_p[1], .last_pitch16 = 60 << 16, .lfo_seed = 0x9E3779B9u},
    {.p = &live_p[2], .last_pitch16 = 60 << 16, .lfo_seed = 0x7F4A7C15u}, {.p = &live_p[3], .last_pitch16 = 60 << 16, .lfo_seed = 0x165667B1u}};

static inline uint32_t part_engine(uint32_t part) { return patch_engine(pt[part].p->v); }
/* the voice mode a track plays in: the LEAD is always MONO */
static inline uint32_t part_mode(uint32_t part)
{
    return part_engine(part) == ENG_LEAD ? (uint32_t)M_MONO : pt[part].p->v[P_MODE];
}

/* the LFO's wave at a phase: every shape starts where a key-synced vibrato should (the triangle at zero, rising) */
static int32_t rw_lfo_wave(const part_t *g, uint32_t ph, uint32_t shape)
{
    int32_t s;
    switch (shape) {
    case L_TRI:
        s = (int32_t)(ph + 0x40000000u) >> 15;  /* -65536 .. 65535, folded */
        return (s < 0 ? -s - 1 : s) - 32768;
    case L_SAW: return 32767 - (int32_t)(ph >> 16);
    case L_RAMP: return (int32_t)(ph >> 16) - 32768;
    case L_SQR: return ph >> 31 ? -32767 : 32767;
    case L_SH: return (int32_t)g->lfo_next - 32768;
    default:                                    /* RANDOM: a straight line from one random value to the next */
        return (int32_t)g->lfo_was - 32768 + (int32_t)((((int32_t)g->lfo_next - (int32_t)g->lfo_was) * (int32_t)(ph >> 17)) >> 15);
    }
}

static void part_prepare(part_t *g)
{
    const uint8_t *pv = g->p->v;
    uint32_t before = g->lfo_ph;
    int32_t d, t;
    g->eng = patch_engine(pv);
    /* the LFO */
    g->lfo_ph += RW_LFO_STEP[pv[P_LFO_RATE] & 127u];
    if (g->lfo_ph < before) { g->lfo_was = g->lfo_next; g->lfo_next = rw_noise(&g->lfo_seed); }
    g->lfo_val = rw_lfo_wave(g, g->lfo_ph, pv[P_LFO_SHAPE]);
    /* the knobs that glide */
    g->cut_sm += ((pv[P_CUTOFF] << 8) - g->cut_sm) >> 6;
    g->res_sm += ((pv[P_RESO] << 8) - g->res_sm) >> 6;
    t = ((ctl_bend * pv[P_BEND] * 256) >> 13) << 8;   /* the wheel's range, Q16 semitones */
    g->bend_sm += (t - g->bend_sm) >> 4;
    if (g->bend_sm - t < 16 && t - g->bend_sm < 16) g->bend_sm = t;
    g->bend8 = (g->bend_sm + 128) >> 8;
    /* oscillators and mixer: the levels by a square law */
    g->shape[0] = pv[P_O1_WAVE] & 3u;
    g->shape[1] = pv[P_O2_WAVE] & 3u;
    g->pw[0] = ((uint32_t)pv[P_O1_PW] << 25) + (1u << 24);
    g->pw[1] = ((uint32_t)pv[P_O2_PW] << 25) + (1u << 24);
    d = pv[P_O1_LVL]; g->mix[0] = (d * d) >> 7;
    d = pv[P_O2_LVL]; g->mix[1] = (d * d) >> 7;
    d = pv[P_NOISE]; g->mix_noise = (d * d) >> 7;
    d = pv[P_DRIVE]; g->push = 4096 + (d * d * 15 * 4096 / 16129);   /* 1 .. 16 times */
    g->o2_off8 = ((int32_t)pv[P_O2_SEMI] - 24) * 256 + ((int32_t)pv[P_O2_FINE] - 64) * 2;
    g->o2_env = (int32_t)pv[P_ENV_O2] - 64;
    g->sync = pv[P_SYNC];
    d = pv[P_XMOD]; g->xmod = (uint32_t)((d * d) >> 7);
    g->glide = pv[P_GLIDE] ? RW_GLIDE[pv[P_GLIDE] & 127u] : 0u;
    /* the filter */
    g->kind = pv[P_FTYPE];
    g->damp = 8192 - g->res_sm * 8400 / (127 * 256);   /* 2R: 2 .. a little under 0 */
    g->fb = (8192 - g->damp) >> 1;              /* the ladder's loop, Q10: 0 .. 4.1 */
    g->w_lo = g->w_band = g->w_hi = 0;
    switch (g->kind) {
    case F_HP12: g->w_hi = 128; break;
    case F_BP12: g->w_band = 128; break;
    case F_NOTCH: g->w_lo = g->w_hi = 128; break;
    case F_SEM: g->w_hi = pv[P_FMORPH]; g->w_lo = 128 - g->w_hi; break;   /* low .. notch .. high */
    default: g->w_lo = 128; break;
    }
    g->env_cut = (int32_t)pv[P_FENV_AMT] - 64;
    g->key_cut = pv[P_KEYTRK];
    g->vel_cut = pv[P_VEL_FLT];
    /* the LFO's ways, square law on the three that are heard as intervals */
    d = pv[P_LFO_PITCH]; g->lfo_pd = (d * d) >> 7;
    d = pv[P_LFO_FLT]; g->lfo_cut = (d * d) >> 7;
    d = pv[P_LFO_PWM]; g->lfo_pw = (d * d) >> 7;
    g->lfo_amp = pv[P_LFO_AMP];
    g->wheel_q = pv[P_MOD_DEPTH];               /* (the knob and the mod wheel are one value) */
    g->hold_f = pv[P_FS] * (RW_ENV_ONE / 127);
    g->hold_a = pv[P_AS] * (RW_ENV_ONE / 127);
    g->age = pv[P_VINTAGE];
    d = pv[P_VOLUME];
    g->gain_q12 = d <= 100 ? (d * d) >> 2 : 2500;
    g->boost_q12 = d <= 100 ? 4096 : RW_VOL_OVER[d - 100];
    if (g->eng == ENG_LEAD) {                   /* (rw_lead.h) always the ladder, no sync, no X-MOD */
        g->kind = F_LP24;
        d = pv[P_X1]; g->mix[2] = (d * d) >> 7;
        g->o3_off8 = pv[P_X2] >> 1;             /* 0 .. +25 cents */
        g->loop_q = pv[P_X3];
    }
}

/* ---- the eight voices */
typedef struct {
    rw_osc_t osc[3];                            /* (the third: LEAD's) */
    uint32_t step[3], pw[2];                    /* this block's phase steps and pulse widths */
    uint32_t seed;                              /* its noise, its wandering */
    rw_env_t env_f, env_a;
    rw_sv_s sv; rw_sv_k svk;
    rw_lad_s lad; rw_lad_k ladk;
    int32_t loop, loop_dc;                      /* (LEAD) the output on its way back in, its DC */
    int32_t gain_from, gain_to;                 /* the amplifier over this block, Q15 */
    int32_t pitch16, goal16;                    /* Q16 semitones: where the glide is, where it goes */
    int32_t off8;                               /* its detune in a DUAL or UNISON, Q8 */
    int32_t left, right;                        /* Q12 */
    int32_t wander;                             /* VINTAGE: a slow random walk */
    uint32_t lfo_age;                           /* blocks since its key (the LFO's DELAY) */
    int32_t lfo_in;                             /* how far the LFO has faded in, Q15 */
    uint32_t born;                              /* the order the voices were taken in */
    uint8_t key, vel, down;                     /* down: a key, the arpeggiator or the sequencer holds it */
    uint8_t track;
    uint8_t tied;                               /* it belongs to its track's MONO / UNISON group */
} pvoice_t;
static pvoice_t pvc[NV];
static uint32_t pv_clock, pv_turn;              /* the counter behind `born`; whose turn it is in POLY */
static uint8_t pv_group[NPART][NV];             /* each track's group: its voices in the order of the detune / pan spread */
static uint32_t pv_group_n[NPART];

/* what makes the eight differ (VINTAGE scales it): tune in 1/256 semitone, cutoff in 1/256 semitone, envelope
 * times in 1/128; and where each stands between the speakers at full SPREAD, -64 .. 64 */
static const int16_t PV_OFF_TUNE[NV] = {-17, 9, 19, -12, 4, -21, 14, -6};
static const int16_t PV_OFF_CUT[NV] = {210, -340, 90, 300, -150, -260, 360, 40};
static const int8_t PV_OFF_TIME[NV] = {-9, 13, 5, -15, 11, -4, 16, -7};
static const int8_t PV_PLACE[NV] = {-28, 28, -48, 48, -14, 14, -60, 60};

#define PV_SILENT(v) ((v)->env_a.seg == RW_REST && !(v)->down)

static void pv_place(pvoice_t *v, int32_t pan)  /* -64 .. 64 */
{
    uint32_t at = (uint32_t)(rw_lim(pan, -64, 64) + 64);
    v->left = RW_PAN[128u - at];
    v->right = RW_PAN[at];
}

static void pv_strike(pvoice_t *v, uint32_t track, uint32_t key, uint32_t vel, int32_t off8, int32_t pan)
{
    const uint8_t *pv = pt[track].p->v;
    v->track = (uint8_t)track;
    v->key = (uint8_t)key;
    v->vel = (uint8_t)vel;
    v->down = 1;
    v->born = ++pv_clock;
    v->off8 = off8;
    v->goal16 = NOTE16(key);
    v->pitch16 = pv[P_GLIDE] ? pt[track].last_pitch16 : v->goal16;
    v->env_f.seg = v->env_a.seg = RW_RISING;    /* (from the level they are at: no click on a stolen voice) */
    v->lfo_age = 0;
    v->lfo_in = pv[P_LFO_DELAY] ? 0 : 32767;
    pv_place(v, pan);
}

/* the voice to take next. Every voice gets a class, the lowest class wins, inside a class the oldest (among the
 * silent ones in POLY: the next in turn, so a chord spreads over the eight).
 *   a group asking (MONO / UNISON): 0 its own voices, 1 silent, 2 released, 3 sounding and nobody's group, 4 another group's
 *   a single voice asking (POLY / DUAL): 1 silent, 2 released, 3 sounding, 4 another track's group while its key is down
 * so a held bass or lead is the last thing a chord cuts. `not`: voices already taken in this call */
static uint32_t pv_take(uint32_t track, uint32_t group, uint32_t not)
{
    uint32_t i, pick = 0, pick_class = 9, pick_rank = 0;
    for (i = 0; i < NV; i++) {
        const pvoice_t *v = &pvc[i];
        uint32_t cls, rank = v->born;
        if (not >> i & 1u) continue;
        if (group && v->tied && v->track == track) cls = 0;
        else if (PV_SILENT(v)) { cls = 1; if (!group) rank = (i + NV - pv_turn % NV) % NV; }
        else if (!v->down) cls = 2;
        else if (group) cls = v->tied ? 4 : 3;
        else cls = v->tied && v->track != track ? 4 : 3;
        if (cls < pick_class || (cls == pick_class && rank < pick_rank)) { pick = i; pick_class = cls; pick_rank = rank; }
    }
    if (!group) pv_turn = pick + 1u;
    return pick;
}

static uint32_t pv_group_size(uint32_t track)
{
    uint32_t m = part_mode(track);
    return m == M_MONO ? 1u : m == M_UNISON ? (uint32_t)rw_lim(pt[track].p->v[P_UNI_N], 1, (int32_t)NV) : 0u;
}

static void str_note_on(uint32_t p, uint32_t note, uint32_t vel);   /* the STRINGS engine (rw_strings.h) */
static void str_note_off(uint32_t p, uint32_t note);
static void str_release_part(uint32_t p);
static void str_key_up(uint32_t p, uint32_t note);
static void str_sustain_up(uint32_t p);
static int str_quiet(void);
static void dr_note_on(uint32_t p, uint32_t note, uint32_t vel);   /* the DRUMS engine (rw_drums.h) */
static void dr_release_part(uint32_t p);
static int dr_quiet(void);

/* a note starts on a track: to its engine */
static void rw_note_on(uint32_t track, uint32_t key, uint32_t vel)
{
    const uint8_t *pv = pt[track].p->v;
    uint32_t eng = part_engine(track), mode = part_mode(track), n, i, legato = 0;
    int32_t wide = (pv[P_UNI_DET] * pv[P_UNI_DET]) >> 6, spread = pv[P_SPREAD];   /* the detune, 1/256 semitone */
    if (eng == ENG_STRINGS) { str_note_on(track, key, vel); pt[track].last_pitch16 = NOTE16(key); return; }
    if (eng == ENG_DRUMS) { dr_note_on(track, key, vel); return; }
    if (mode == M_POLY) {
        i = pv_take(track, 0, 0);
        pv_strike(&pvc[i], track, key, vel, 0, (PV_PLACE[i] * spread) >> 7);
        pvc[i].tied = 0;
    } else if (mode == M_DUAL) {
        uint32_t a = pv_take(track, 0, 0), b;
        pv_strike(&pvc[a], track, key, vel, -wide / 2, (-48 * spread) >> 7);
        pvc[a].tied = 0;
        b = pv_take(track, 0, 0);               /* (a is sounding now: never the first choice) */
        pv_strike(&pvc[b], track, key, vel, wide / 2, (48 * spread) >> 7);
        pvc[b].tied = 0;
    } else {
        n = pv_group_size(track);
        if (pv_group_n[track] == n) {           /* legato: the group is whole and one of its keys is still down */
            uint32_t whole = 1, held_down = 0;
            for (i = 0; i < n; i++) {
                const pvoice_t *v = &pvc[pv_group[track][i]];
                if (v->track != track || !v->tied) whole = 0;
                else if (v->down) held_down = 1;
            }
            legato = whole & held_down;
        }
        if (!legato) {
            uint32_t taken = 0;
            for (i = 0; i < pv_group_n[track]; i++) {   /* (what it had: let go; it may take them again) */
                pvoice_t *v = &pvc[pv_group[track][i]];
                if (v->track == track && v->tied) v->down = 0;
            }
            for (i = 0; i < n; i++) {
                pv_group[track][i] = (uint8_t)pv_take(track, 1, taken);
                taken |= 1u << pv_group[track][i];
            }
            pv_group_n[track] = n;
        }
        for (i = 0; i < n; i++) {               /* spread over the detune and the stereo width, end to end */
            pvoice_t *v = &pvc[pv_group[track][i]];
            int32_t off = n > 1u ? wide * (int32_t)(2u * i) / (int32_t)(n - 1u) - wide : 0;
            int32_t pan = n > 1u ? (((int32_t)(128u * i) / (int32_t)(n - 1u) - 64) * spread) >> 7 : 0;
            if (legato) {
                v->key = (uint8_t)key;
                v->goal16 = NOTE16(key);
                if (!pv[P_GLIDE]) v->pitch16 = v->goal16;
                v->off8 = off;
                v->down = 1;
                pv_place(v, pan);
            } else
                pv_strike(v, track, key, vel, off, pan);
            v->tied = 1;
        }
    }
    pt[track].last_pitch16 = NOTE16(key);
    if (pv[P_LFO_PHASE] == LP_SYNC && !legato) {   /* the first key of a chord starts the LFO over */
        for (i = 0; i < NV; i++)
            if (pvc[i].down && pvc[i].track == track && pvc[i].key != key) break;
        if (i == NV) pt[track].lfo_ph = 0;
    }
}

/* a note ends (the key, the arpeggiator, the sequencer). A group whose sounding key is let go while others are held
 * goes back to the last of those, legato */
static void rw_note_off(uint32_t track, uint32_t key, uint32_t from_arp)
{
    const uint8_t *pv = pt[track].p->v;
    uint32_t i, eng = part_engine(track), n = pv_group_size(track);
    str_note_off(track, key);                   /* (a STRINGS key if it is one - also after the engine was changed) */
    if (n && eng != ENG_STRINGS && eng != ENG_DRUMS && !from_arp && nheld[track] && pv[P_ARP_MODE] == A_OFF) {
        const pvoice_t *first = &pvc[pv_group[track][0]];
        if (pv_group_n[track] && first->down && first->track == track && first->tied && first->key == key) {
            for (i = 0; i < pv_group_n[track]; i++) {
                pvoice_t *v = &pvc[pv_group[track][i]];
                if (v->track != track || !v->tied) continue;   /* (another track took it meanwhile) */
                v->key = held[track][nheld[track] - 1u].note;
                v->goal16 = NOTE16(v->key);
                if (!pv[P_GLIDE]) v->pitch16 = v->goal16;
            }
            pt[track].last_pitch16 = first->goal16;
        }
        return;
    }
    for (i = 0; i < NV; i++)                    /* (also a voice that still sounds from before another engine was chosen) */
        if (pvc[i].down && pvc[i].key == key && pvc[i].track == track) pvc[i].down = 0;
}

static void rw_notes_off_track(uint32_t track)
{
    uint32_t i;
    for (i = 0; i < NV; i++)
        if (pvc[i].track == track) pvc[i].down = 0;
    str_release_part(track);
    dr_release_part(track);
}
static void rw_notes_off(void)
{
    uint32_t i;
    for (i = 0; i < NV; i++) pvc[i].down = 0;
    for (i = 0; i < NPART; i++) { str_release_part(i); dr_release_part(i); }
}

/* a pulse width under the LFO: never narrower than 1/64 of the cycle */
static inline uint32_t pv_width(uint32_t base, int32_t mod)
{
    int64_t w = (int64_t)base + (int64_t)mod * 256;
    const int64_t edge = 1 << 26;
    return (uint32_t)(w < edge ? edge : w > 0xFFFFFFFFll - edge ? 0xFFFFFFFFll - edge : w);
}

static void lead_control(pvoice_t *v, const part_t *g, int32_t p1);   /* (rw_lead.h) */

/* ---- one block of control for a voice: where its pitch, its filter and its amplifier stand for the next 16 frames */
static void pv_control(pvoice_t *v, uint32_t n)
{
    const part_t *g = &pt[v->track];
    const uint8_t *pv = g->p->v;
    int32_t age = g->age, stretch = (age * PV_OFF_TIME[n]) >> 7;
    int32_t lfo, env, pitch, vib, p1, p2, cut, level;
    /* glide: an RC towards the key */
    if (v->pitch16 != v->goal16) {
        int32_t way = v->goal16 - v->pitch16;
        if (!g->glide || (way > -64 && way < 64)) v->pitch16 = v->goal16;
        else v->pitch16 += (int32_t)(((int64_t)way * g->glide) >> 16);
    }
    rw_env_run(&v->env_f, pv[P_FA], pv[P_FD], g->hold_f, pv[P_FR], v->down, stretch);
    rw_env_run(&v->env_a, pv[P_AA], pv[P_AD], g->hold_a, pv[P_AR], v->down, stretch);
    env = v->env_f.lvl >> 9;                    /* Q15 */
    /* the LFO as this voice has it: its own phase in SPREAD (an eighth of a cycle apart), fading in after DELAY */
    lfo = pv[P_LFO_PHASE] == LP_SPREAD ? rw_lfo_wave(g, g->lfo_ph + (n << 29), pv[P_LFO_SHAPE]) : g->lfo_val;
    if (v->lfo_in < 32767) {
        uint32_t wait = RW_LFO_WAIT[pv[P_LFO_DELAY] & 127u];
        if (v->lfo_age >= wait) {               /* the fade takes half the delay again */
            v->lfo_in += 32767 / (int32_t)(wait / 2u + 1u) + 1;
            if (v->lfo_in > 32767) v->lfo_in = 32767;
        }
        v->lfo_age++;
    }
    lfo = (lfo * v->lfo_in) >> 15;
    /* VINTAGE: a random walk that is pulled back to the middle */
    v->wander += (int32_t)(rw_noise(&v->seed) & 31u) - 16;
    v->wander -= v->wander >> 11;
    /* pitch, Q8 semitones */
    pitch = (v->pitch16 >> 8) + g->bend8 + ctl_tune8 + v->off8 + ((PV_OFF_TUNE[n] * age) >> 7) + ((v->wander * age) >> 10);
    pitch += (lfo * g->wheel_q * 4) >> 15;      /* the wheel: vibrato on both */
#if BOARD_SMK37
    pitch += (lfo * ctl_vib) >> 15;
#endif
    vib = (lfo * g->lfo_pd * 24) >> 15;
    p1 = pitch + (pv[P_LFO_PITCH_TO] != TO_O2 ? vib : 0);
    p2 = pitch + (pv[P_LFO_PITCH_TO] != TO_O1 ? vib : 0) + g->o2_off8 + ((env * g->o2_env * 97) >> 15);
    v->step[0] = rw_pitch(p1);
    v->step[1] = rw_pitch(p2);
    v->pw[0] = pv_width(g->pw[0], pv[P_LFO_PWM_TO] != TO_O2 ? lfo * g->lfo_pw : 0);
    v->pw[1] = pv_width(g->pw[1], pv[P_LFO_PWM_TO] != TO_O1 ? lfo * g->lfo_pw : 0);
    /* cutoff, Q8 semitones: the knob (8 semitones up: 0 is 13 Hz), the envelope, the key, the velocity, the LFO */
    cut = g->cut_sm + (8 << 8) + ((env * g->env_cut * 390) >> 15)
        + ((int32_t)v->key - 60) * g->key_cut * 2 + ((((int32_t)v->vel - 64) * g->vel_cut) >> 1)
        + ((lfo * g->lfo_cut * 97) >> 15) + ((lfo * g->wheel_q * 48) >> 15)
        + ((PV_OFF_CUT[n] * age) >> 7) + ((v->wander * age) >> 7);
    if (g->kind == F_LP24) rw_lad_set(&v->ladk, cut, g->fb, 1);
    else rw_sv_set(&v->svk, cut, g->damp);
    if (g->eng == ENG_LEAD) lead_control(v, g, p1);
    /* the amplifier: envelope x velocity x tremolo x VOLUME */
    level = v->env_a.lvl >> 9;
    level = (level * (32767 - ((((127 - (int32_t)v->vel) * (int32_t)pv[P_VEL_AMP]) >> 7) * 258))) >> 15;
    level = (level * (32767 - (((32767 - lfo) * g->lfo_amp) >> 8))) >> 15;
    v->gain_from = v->gain_to;
    v->gain_to = (level * g->gain_q12) >> 12;
    ui_vlevel[n] = level;
    ui_vnote[n] = v->key;
}

/* ---- the 16 frames of a voice, added into its track's bus */
static void pv_render(pvoice_t *v, int32_t *out)
{
    const part_t *g = &pt[v->track];
    uint32_t i, s1 = v->step[0], s2 = v->step[1], pw1 = v->pw[0], pw2 = v->pw[1], sh1 = g->shape[0], sh2 = g->shape[1];
    uint32_t xmod = g->xmod, sync = g->sync, ladder = g->kind == F_LP24;
    int32_t m1 = g->mix[0], m2 = g->mix[1], mn = g->mix_noise, push = g->push;
    int32_t wl = g->w_lo, wb = g->w_band, wh = g->w_hi;
    int32_t gain = v->gain_from, slope = v->gain_to - v->gain_from, left = v->left, right = v->right;
    for (i = 0; i < RW_BLK; i++) {
        uint32_t s = s1;
        int32_t a, b, x, y;
        if (xmod) {                             /* X-MOD: OSC 2's wave bends OSC 1's step (never under a 16th of it) */
            int32_t bent = (int32_t)s1 + (int32_t)(s1 >> 8 > 0x200000u ? 0x200000u : s1 >> 8) * (((v->osc[1].late >> 8) * (int32_t)xmod) >> 6);
            s = bent < (int32_t)(s1 >> 4) ? s1 >> 4 : (uint32_t)bent;
        }
        a = rw_osc_run(&v->osc[0], s, pw1, sh1);
        if (sync && v->osc[0].ph < s && (s >> 15))   /* OSC 1 came round in this frame: OSC 2 starts over with it */
            b = rw_osc_reset(&v->osc[1], s2, pw2, sh2, v->osc[0].ph / (s >> 15));
        else
            b = rw_osc_run(&v->osc[1], s2, pw2, sh2);
        x = a * m1 + b * m2;
        if (mn) x += ((int32_t)rw_noise(&v->seed) - 32768) * mn;
        x = rw_into_filter((((x >> 7) >> 3) * push) >> 9);
        if (ladder)
            y = rw_lad_run(&v->ladk, &v->lad, x);
        else {
            int32_t lo, band, hi;
            rw_sv_run(&v->svk, &v->sv, x, &lo, &band, &hi);
            y = (lo * wl + band * wb + hi * wh) >> 7;
        }
        y = (rw_knee(y) * (gain + ((slope * (int32_t)i) >> 4))) >> 16;
        out[2u * i] += (y * left) >> 12;
        out[2u * i + 1u] += (y * right) >> 12;
    }
}

#include "rw_lead.h"                           /* the LEAD engine's voice */

/* one block of all the voices into the tracks' buses (bus[track] + the block's offset); returns the tracks that sound */
static uint32_t pv_run(int32_t (*bus_)[2u * HALF_FRAMES], uint32_t at)
{
    uint32_t i, used = 0;
    for (i = 0; i < NV; i++) {
        pvoice_t *v = &pvc[i];
        uint32_t t;
        if (PV_SILENT(v)) {
            if (ui_vlevel[i]) { ui_vlevel[i] = 0; v->gain_from = v->gain_to = 0; }
            continue;
        }
        t = v->track % NPART;
        used |= 1u << t;
        pv_control(v, i);
        if (pt[t].eng == ENG_LEAD) lead_render(v, bus_[t] + 2u * at);
        else pv_render(v, bus_[t] + 2u * at);
    }
    return used;
}

static int pv_quiet(void)
{
    uint32_t i;
    for (i = 0; i < NV; i++)
        if (!PV_SILENT(&pvc[i])) return 0;
    return 1;
}

static void pv_init(void)
{
    uint32_t i;
    for (i = 0; i < NV; i++) {
        pvoice_t *v = &pvc[i];
        v->seed = 0x6C078965u * (i + 1u) + 0x3C6EF372u;
        v->osc[0].ph = rw_noise(&v->seed) << 16;   /* free-running oscillators: anywhere in their cycle */
        v->osc[1].ph = rw_noise(&v->seed) << 16;
        v->osc[2].ph = rw_noise(&v->seed) << 16;
        v->left = v->right = RW_PAN[64];
    }
    for (i = 0; i < NPART; i++) {
        pt[i].lfo_was = rw_noise(&pt[i].lfo_seed);
        pt[i].lfo_next = rw_noise(&pt[i].lfo_seed);
    }
}
