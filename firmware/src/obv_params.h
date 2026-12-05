/* SPDX-License-Identifier: GPL-3.0-only */
/* Rick Wright changes: Copyright (C) 2026 Rodrigo Albano. 2026-12-05: the engine selector (P_ENGINE) and three
 * engine-specific parameters (P_X1..P_X3) inserted before the effects; the patch layout changed with them, so the
 * stored formats carry new tags (obervave.c PS_TAG / PSN2_MAGIC, platform.c SETTINGS_MAGIC / SLOT_MAGIC). */
/* The parameter table: a patch is a byte per parameter plus a 10-character name. The UI, MIDI CC, the
 * randomizer and the storage all walk this table. */
enum {
    P_O1_WAVE, P_O1_PW, P_O1_LVL, P_NOISE,
    P_O2_WAVE, P_O2_PW, P_O2_LVL, P_O2_SEMI,
    P_SYNC, P_XMOD, P_ENV_O2, P_O2_FINE,
    P_CUTOFF, P_RESO, P_FENV_AMT, P_KEYTRK, P_FTYPE,
    P_DRIVE, P_VEL_FLT, P_VEL_AMP,
    P_FA, P_FD, P_FS, P_FR,
    P_AA, P_AD, P_AS, P_AR,
    P_LFO_SHAPE, P_LFO_RATE, P_LFO_DELAY, P_LFO_PHASE,
    P_LFO_PITCH, P_LFO_PWM, P_LFO_FLT, P_LFO_AMP, P_LFO_PITCH_TO, P_LFO_PWM_TO,
    P_MODE, P_UNI_N, P_UNI_DET, P_GLIDE,
    P_VINTAGE, P_SPREAD, P_BEND, P_VOLUME,
    P_MOD_DEPTH,
    P_ARP_MODE, P_ARP_DIV, P_ARP_OCT, P_ARP_GATE,
    P_FMORPH,                                   /* (appended: the MIDI CC numbers of the above stay) */
    P_ENGINE, P_X1, P_X2, P_X3,                 /* (Rick Wright) the track's engine and its own three knobs */
    P_CHO_RATE, P_CHO_DEPTH, P_CHO_MIX,
    P_DLY_TIME, P_DLY_FB, P_DLY_TONE, P_DLY_MIX,
    P_REV_SIZE, P_REV_DAMP, P_REV_PRE, P_REV_MIX,
    NPARAM
};
#define PATCH_NAME 10u
#define PATCH_BYTES 80u                         /* NPARAM values, the name at NPARAM, the rest spare */
#if NPARAM + PATCH_NAME > PATCH_BYTES
#error "the patch outgrew PATCH_BYTES"
#endif
#define NPROG 99u                               /* (Rick Wright 0.5) 1-48 the factory's two song banks, 49-58 its drum kits, 59-99 the user's (INIT until saved) */
#define NFACT 58u
#define NSONG 48u                               /* (the two banks of 24 before the kits) */

enum { K_NUM, K_BIP, K_ONOFF, K_WAVE, K_FTYPE, K_MODE, K_LSHAPE, K_LPHASE, K_TO, K_ARP, K_DIV, K_SEMI, K_MS, K_HZ,
       K_PCT, K_CUT, K_OCT, K_MORPH, K_DDIV, K_ENGINE };
enum { W_OFF, W_SAW, W_PLS, W_BOTH };
/* (Rick Wright) one engine per track. ENG_CLASSIC is OberVave's two-oscillator voice, unchanged; ENG_LEAD a
 * Minimoog-style mono lead (rw_lead.h); ENG_STRINGS a Solina-style divide-down string ensemble (rw_strings.h).
 * Organ, Sequence and Pad follow in later phases: new values go at the end, stored patches keep theirs. */
enum { ENG_CLASSIC, ENG_LEAD, ENG_STRINGS, ENG_DRUMS, NENGINE };   /* (0.5) DRUMS: rw_drums.h */
enum { F_LP12, F_HP12, F_BP12, F_NOTCH, F_LP24, F_SEM, NFTYPE };   /* SEM: LP .. notch .. HP by MORPH */
enum { M_POLY, M_DUAL, M_UNISON, M_MONO };
enum { L_TRI, L_SAW, L_RAMP, L_SQR, L_SH, L_RND };
enum { LP_SYNC, LP_FREE, LP_SPREAD };
enum { TO_O1, TO_O2, TO_BOTH };
enum { A_OFF, A_UP, A_DOWN, A_UPDN, A_RND, A_PLAY, NARPMODE };
enum { D_4, D_8, D_8T, D_16, D_16T, D_32, D_32T, NDIV };
enum { DD_16, DD_8T, DD_8, DD_8D, DD_4, DD_4D, DD_2, NDDIV };   /* the delay's note values */

typedef struct {
    const char *name;                           /* 8 characters at most (the knob label) */
    uint8_t max, def, kind, cc;                 /* cc: a fixed MIDI CC, 0 = taken from 20 up in table order */
} pdef_t;
static const pdef_t PDEF[NPARAM] = {
    [P_O1_WAVE] = {"WAVE", 3, W_SAW, K_WAVE, 0},
    [P_O1_PW] = {"PW", 127, 64, K_PCT, 0},
    [P_O1_LVL] = {"LEVEL", 127, 110, K_NUM, 0},
    [P_NOISE] = {"NOISE", 127, 0, K_NUM, 0},
    [P_O2_WAVE] = {"WAVE", 3, W_SAW, K_WAVE, 0},
    [P_O2_PW] = {"PW", 127, 64, K_PCT, 0},
    [P_O2_LVL] = {"LEVEL", 127, 100, K_NUM, 0},
    [P_O2_SEMI] = {"SEMI", 48, 24, K_SEMI, 0},
    [P_SYNC] = {"SYNC", 1, 0, K_ONOFF, 0},
    [P_XMOD] = {"X-MOD", 127, 0, K_NUM, 0},
    [P_ENV_O2] = {"ENV>O2", 127, 64, K_BIP, 0},
    [P_O2_FINE] = {"FINE", 127, 70, K_BIP, 0},
    [P_CUTOFF] = {"CUTOFF", 127, 80, K_CUT, 74},
    [P_RESO] = {"RESO", 127, 20, K_NUM, 71},
    [P_FENV_AMT] = {"ENV AMT", 127, 90, K_BIP, 0},
    [P_KEYTRK] = {"KEY TRK", 127, 64, K_PCT, 0},
    [P_FTYPE] = {"TYPE", NFTYPE - 1, F_LP24, K_FTYPE, 0},
    [P_DRIVE] = {"DRIVE", 127, 0, K_NUM, 0},
    [P_VEL_FLT] = {"VEL>FLT", 127, 40, K_NUM, 0},
    [P_VEL_AMP] = {"VEL>AMP", 127, 60, K_NUM, 0},
    [P_FA] = {"ATTACK", 127, 20, K_MS, 0},
    [P_FD] = {"DECAY", 127, 70, K_MS, 0},
    [P_FS] = {"SUSTAIN", 127, 40, K_NUM, 0},
    [P_FR] = {"RELEASE", 127, 60, K_MS, 0},
    [P_AA] = {"ATTACK", 127, 10, K_MS, 73},
    [P_AD] = {"DECAY", 127, 70, K_MS, 0},
    [P_AS] = {"SUSTAIN", 127, 100, K_NUM, 0},
    [P_AR] = {"RELEASE", 127, 60, K_MS, 72},
    [P_LFO_SHAPE] = {"SHAPE", 5, L_TRI, K_LSHAPE, 0},
    [P_LFO_RATE] = {"RATE", 127, 70, K_HZ, 0},
    [P_LFO_DELAY] = {"DELAY", 127, 0, K_NUM, 0},
    [P_LFO_PHASE] = {"PHASE", 2, LP_FREE, K_LPHASE, 0},
    [P_LFO_PITCH] = {"PITCH", 127, 0, K_NUM, 0},
    [P_LFO_PWM] = {"PWM", 127, 0, K_NUM, 0},
    [P_LFO_FLT] = {"FILTER", 127, 0, K_NUM, 0},
    [P_LFO_AMP] = {"AMP", 127, 0, K_NUM, 0},
    [P_LFO_PITCH_TO] = {"PITCH>", 2, TO_BOTH, K_TO, 0},
    [P_LFO_PWM_TO] = {"PWM>", 2, TO_BOTH, K_TO, 0},
    [P_MODE] = {"MODE", 3, M_POLY, K_MODE, 0},
    [P_UNI_N] = {"VOICES", 8, 4, K_NUM, 0},
    [P_UNI_DET] = {"DETUNE", 127, 30, K_NUM, 0},
    [P_GLIDE] = {"GLIDE", 127, 0, K_MS, 5},
    [P_VINTAGE] = {"VINTAGE", 127, 30, K_NUM, 0},
    [P_SPREAD] = {"SPREAD", 127, 60, K_NUM, 0},
    [P_BEND] = {"BEND", 24, 2, K_NUM, 0},
    [P_VOLUME] = {"VOLUME", 127, 100, K_NUM, 0},
    [P_MOD_DEPTH] = {"MOD DPT", 127, 0, K_NUM, 1},
    [P_ARP_MODE] = {"ARP", 5, A_OFF, K_ARP, 0},
    [P_ARP_DIV] = {"DIV", 6, D_16, K_DIV, 0},
    [P_ARP_OCT] = {"OCTAVES", 4, 1, K_OCT, 0},
    [P_ARP_GATE] = {"GATE", 127, 64, K_PCT, 0},
    [P_FMORPH] = {"MORPH", 127, 0, K_MORPH, 0},
    [P_ENGINE] = {"ENGINE", NENGINE - 1, ENG_CLASSIC, K_ENGINE, 0},
    [P_X1] = {"X1", 127, 0, K_NUM, 0},          /* (the labels and defaults per engine: ENG_X below) */
    [P_X2] = {"X2", 127, 0, K_NUM, 0},
    [P_X3] = {"X3", 127, 0, K_NUM, 0},
    [P_CHO_RATE] = {"RATE", 127, 40, K_NUM, 0},
    [P_CHO_DEPTH] = {"DEPTH", 127, 50, K_NUM, 0},
    [P_CHO_MIX] = {"MIX", 127, 0, K_NUM, 0},
    [P_DLY_TIME] = {"TIME", NDDIV - 1, DD_8D, K_DDIV, 0},
    [P_DLY_FB] = {"FEEDBACK", 127, 50, K_NUM, 0},
    [P_DLY_TONE] = {"TONE", 127, 70, K_NUM, 0},
    [P_DLY_MIX] = {"MIX", 127, 0, K_NUM, 0},
    [P_REV_SIZE] = {"SIZE", 127, 80, K_NUM, 0},
    [P_REV_DAMP] = {"DAMPING", 127, 60, K_NUM, 0},
    [P_REV_PRE] = {"PREDELAY", 127, 20, K_NUM, 0},
    [P_REV_MIX] = {"MIX", 127, 0, K_NUM, 0},
};

static const char *const ENGINE_NAME[NENGINE] = {"CLASSIC", "LEAD", "STRINGS", "DRUMS"};
/* what P_X1..P_X3 are in each engine (the knob label, the value a sound gets when the engine is chosen) */
typedef struct { const char *name; uint8_t def; } xdef_t;
static const xdef_t ENG_X[NENGINE][3] = {
    [ENG_CLASSIC] = {{"-", 0}, {"-", 0}, {"-", 0}},
    [ENG_LEAD] = {{"OSC 3", 100}, {"O3 TUNE", 24}, {"FEEDBK", 0}},      /* the third oscillator an octave below, its
                                                 * detune (0 .. +25 cents), the output fed back into the mixer */
    [ENG_STRINGS] = {{"8 FT", 110}, {"4 FT", 90}, {"ENSEMBLE", 127}},    /* the two registers, the ensemble (0 = dry) */
    [ENG_DRUMS] = {{"KIT", 0}, {"TUNE", 64}, {"DECAY", 64}},             /* (0.5) the kit 0..4, +-12 semitones, the decays (64 = as made) */
};
static inline uint32_t patch_engine(const uint8_t *pv) { return pv[P_ENGINE] < NENGINE ? pv[P_ENGINE] : (uint32_t)ENG_CLASSIC; }
static inline const char *param_label(const uint8_t *pv, uint32_t p)   /* the knob's label for this sound */
{
    return p >= P_X1 && p <= P_X3 ? ENG_X[patch_engine(pv)][p - P_X1].name : PDEF[p].name;
}
static inline void engine_defaults(uint8_t *pv)  /* the engine was changed: its three knobs start where they sound */
{
    uint32_t i, e = patch_engine(pv);
    for (i = 0; i < 3u; i++) pv[P_X1 + i] = ENG_X[e][i].def;
}
static const char *const WAVE_NAME[4] = {"OFF", "SAW", "PULSE", "SAW+PLS"};
static const char *const FTYPE_NAME[NFTYPE] = {"LP 12", "HP 12", "BP 12", "NOTCH", "LP 24", "SEM"};
static const char *const MODE_NAME[4] = {"POLY", "DUAL", "UNISON", "MONO"};
static const char *const LSHAPE_NAME[6] = {"TRI", "SAW", "RAMP", "SQUARE", "S&H", "RANDOM"};
static const char *const LPHASE_NAME[3] = {"SYNC", "FREE", "SPREAD"};
static const char *const TO_NAME[3] = {"OSC1", "OSC2", "BOTH"};
static const char *const ARP_NAME[NARPMODE] = {"OFF", "UP", "DOWN", "UP/DN", "RANDOM", "PLAYED"};
static const char *const DIV_NAME[NDIV] = {"1/4", "1/8", "1/8T", "1/16", "1/16T", "1/32", "1/32T"};
static const uint8_t DIV_PER_QUARTER[NDIV] = {1, 2, 3, 4, 6, 8, 12};
static const char *const DDIV_NAME[NDDIV] = {"1/16", "1/8T", "1/8", "1/8.", "1/4", "1/4.", "1/2"};
static const uint8_t DDIV_NUM[NDDIV] = {1, 1, 1, 3, 1, 3, 2}, DDIV_DEN[NDDIV] = {4, 3, 2, 4, 1, 2, 1};   /* of a quarter */

/* the pages: four knobs each (-1 = no knob) */
typedef struct { const char *title; int8_t p[4]; } page_t;
enum { PG_PERFORM, PG_ENGINE, PG_OSC1, PG_OSC2, PG_VOICE, PG_OSCMOD, PG_FILTER, PG_FILTER2, PG_FENV, PG_AENV, PG_LFO, PG_LFODEST,
       PG_LFO2, PG_ARP, PG_DELAY, PG_REVERB, PG_CHORUS, PG_DRIVE, PG_OUTPUT, PG_GLOBAL, PG_CLOCK, PG_SCALE,   /* (3.6: SCALE after GLOBAL) (3.3, as native 3.2) VOICE under EDIT, after OSC 2 */
       PG_MIXER, PG_SEQ, PG_BROWSER, PG_SAVE, NPAGE };   /* (Rick Wright 0.2) EFFECTS in the design's order; CLOCK; the browser, the save dialog */
                    /* the mixer (VIBE), the sequencer's step view: drawn by hand */
static const page_t PAGE[NPAGE] = {
    [PG_PERFORM] = {"PERFORM", {-1, -1, -1, -1}},   /* (Rick Wright 0.2) the play page: four knobs per engine, obervave.c PERF */   /* (ALGORITHM picks the track now, as sloopDX) */
    [PG_ENGINE] = {"ENGINE", {P_ENGINE, P_X1, P_X2, P_X3}},   /* (Rick Wright) EDIT's first page */
    [PG_OSC1] = {"OSC 1", {P_O1_WAVE, P_O1_PW, P_O1_LVL, P_NOISE}},
    [PG_OSC2] = {"OSC 2", {P_O2_WAVE, P_O2_PW, P_O2_LVL, P_O2_SEMI}},
    [PG_OSCMOD] = {"OSC MOD", {P_SYNC, P_XMOD, P_ENV_O2, P_O2_FINE}},
    [PG_FILTER] = {"FILTER", {P_RESO, P_FENV_AMT, P_KEYTRK, P_FTYPE}},
    [PG_FILTER2] = {"FILTER +", {P_DRIVE, P_VEL_FLT, P_VEL_AMP, P_FMORPH}},
    [PG_FENV] = {"FILTER ENV", {P_FA, P_FD, P_FS, P_FR}},
    [PG_AENV] = {"AMP ENV", {P_AA, P_AD, P_AS, P_AR}},
    [PG_LFO] = {"LFO", {P_LFO_SHAPE, P_LFO_RATE, P_LFO_DELAY, P_LFO_PHASE}},
    [PG_LFODEST] = {"LFO DEST", {P_LFO_PITCH, P_LFO_PWM, P_LFO_FLT, P_LFO_AMP}},
    [PG_LFO2] = {"LFO +", {P_LFO_PITCH_TO, P_LFO_PWM_TO, -1, -1}},
    [PG_VOICE] = {"VOICE", {P_MODE, P_UNI_N, P_UNI_DET, P_GLIDE}},
    [PG_OUTPUT] = {"OUTPUT", {P_VINTAGE, P_SPREAD, P_BEND, P_VOLUME}},
    [PG_ARP] = {"ARP", {P_ARP_MODE, P_ARP_DIV, P_ARP_OCT, P_ARP_GATE}},
    [PG_CHORUS] = {"CHORUS", {P_CHO_RATE, P_CHO_DEPTH, P_CHO_MIX, -1}},
    [PG_DELAY] = {"ECHO", {P_DLY_TIME, P_DLY_FB, P_DLY_MIX, P_DLY_TONE}},   /* (Rick Wright 0.4) the design's cards: MIX third (its fourth, HEADS, is not this echo's: TONE) */
    [PG_REVERB] = {"REVERB", {P_REV_SIZE, P_REV_DAMP, P_REV_MIX, P_REV_PRE}},   /* (0.4) DECAY, DAMPING, MIX, PREDELAY */
    [PG_DRIVE] = {"DRIVE", {-1, -1, -1, -1}},   /* (VIBE) the drive send: TYPE, DRIVE, TONE, MIX – the settings', drawn by hand */
    [PG_CLOCK] = {"CLOCK", {-1, -1, -1, -1}},   /* (Rick Wright 0.2) tempo, click, sync: they left GLOBAL to the design's four cards */
    [PG_BROWSER] = {"PRESETS", {-1, -1, -1, -1}},
    [PG_SAVE] = {"SAVE", {-1, -1, -1, -1}},
    [PG_GLOBAL] = {"GLOBAL", {-1, -1, -1, -1}},   /* tempo, MIDI channel, tune, CPU: globals, drawn by hand */
    [PG_SCALE] = {"SCALE", {-1, -1, -1, -1}},   /* (3.6) KEY, SCALE, CHORD, TUNING: the settings', obv_scale.h */
    [PG_MIXER] = {"MIXER", {-1, -1, -1, -1}},   /* level, pan, send per track (VIBE): drawn by hand */
    [PG_SEQ] = {"SEQUENCER", {-1, -1, -1, -1}},   /* length, note value, swing, transpose; a held step: its own four */
};

typedef struct { uint8_t v[PATCH_BYTES]; } patch_t;   /* v[0..NPARAM) the parameters, v[NPARAM..] the name */

static void patch_defaults(patch_t *p)
{
    uint32_t i;
    for (i = 0; i < NPARAM; i++) p->v[i] = PDEF[i].def;
    for (; i < PATCH_BYTES; i++) p->v[i] = ' ';
}

/* a factory patch: a name and a list of (parameter, value) pairs over the defaults, ended by 255 */
typedef struct { const char *name; const uint8_t *set; } factory_t;
static void patch_from_factory(patch_t *p, const factory_t *f)
{
    const uint8_t *s = f->set;
    uint32_t i;
    static const uint8_t HOUSE[] = {            /* (Rick Wright 0.5.2) the effects are the program's. The factory's programs
                                                 * all start from the echo and the plate the bank was balanced with (0.2-0.5.1:
                                                 * program 1's, heard on every sound of track A); a program may set its own */
        P_CHO_RATE, 36, P_CHO_DEPTH, 44, P_CHO_MIX, 0, P_DLY_TIME, DD_8D, P_DLY_FB, 46, P_DLY_TONE, 58, P_DLY_MIX, 30,
        P_REV_SIZE, 96, P_REV_DAMP, 62, P_REV_PRE, 26, P_REV_MIX, 38, 255};
    const uint8_t *h = HOUSE;
    patch_defaults(p);
    while (h[0] != 255u) { p->v[h[0]] = h[1]; h += 2; }
    while (s[0] != 255u) { p->v[s[0]] = s[1]; s += 2; }
    for (i = 0; i < PATCH_NAME && f->name[i]; i++) p->v[NPARAM + i] = (uint8_t)f->name[i];
}
