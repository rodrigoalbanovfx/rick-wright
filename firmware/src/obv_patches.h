/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Rodrigo Albano
 * Rick Wright 0.2 - the factory bank. Every program here is Rick Wright's own: written for this firmware on its three
 * voices (LEAD, rw_lead.h; STRINGS, rw_strings.h; and the two-oscillator poly voice OberVave calls CLASSIC, used here
 * as one voice among ours). OberVave's 64 programs and VIBE's drums and pianos are no longer in the bank. The names are
 * Pink Floyd songs, a nod to the keyboard parts they are after - none of them is a copy of a recording.
 *
 * The form is OberVave's (Copyright (C) 2026 zvenson): a program is a name and the parameters that differ from the
 * defaults (obv_params.h), as (parameter, value) pairs ended by 255.
 *
 *   1-24   BANK 1 / DAWN    the signature sounds: leads, strings, electric pianos, organs
 *   25-48  BANK 2 / PRISM   pads, basses, arpeggios, textures
 *   49-58  BANK 3 / BEAT    (0.5) the drum kits (DRUMS, rw_drums.h): five kits and five turns of them
 *   59-99  BANK 4 / USER    INIT until saved (49-99 until 0.4: a sound saved in 49-58 moves up at the first start)
 * (0.5.2) The effects are the PROGRAM's: every program has its chorus, echo and reverb settings with it. The factory's
 * all start from one echo and plate (obv_params.h patch_from_factory: program 1's of 0.2-0.5.1, which every sound of
 * track A was heard and balanced with); a program that wants another writes it in its list.
 *
 * (0.3) Every VOLUME here was set by measurement (ITU-R BS.1770 loudness of a phrase, the peak under program 5's):
 * the bank plays at one loudness, WELCOME's. See PHASE2B_REPORT.md; change a sound, then balance it again.
 * (0.3.1) Four set by ear on the unit instead: SAUCERFUL, OBSCURED and CIRRUS MIN up (dark sounds read too loud on
 * that meter), HIGH HOPES down until one hard key stays under the track stage's knee.
 * (0.7) Balanced again with the A-weighted meter and the output limiter (rw_fx.h): a program may now lean up to 3 dB
 * (held) or 6 dB (struck) on the limiter and 6 / 9 dB into the track stage to reach WELCOME's level. Left where they
 * were: HIGH HOPES (the owner's setting), and GREAT GIG, ATOM HEART, ECLIPSE, YOUNG LUST and the HEARTBEAT kit, whose
 * rise would have come through the track stage and its low intermodulation (0.8 gives them a gain behind it). */
#define X 255
#define LEAD(o3, tune, fb) P_ENGINE, ENG_LEAD, P_X1, (o3), P_X2, (tune), P_X3, (fb)
#define STRINGS(ft8, ft4, ens) P_ENGINE, ENG_STRINGS, P_X1, (ft8), P_X2, (ft4), P_X3, (ens)
static const uint8_t PF_INIT[] = {X};

/* ---- BANK 1 / DAWN */
/* 1 SHINE ON (LEAD): three sawtooths, OSC 2 a hair sharp, OSC 3 an octave below; the ladder half open with a slow
 * contour, a long glide; the wheel brings the vibrato in. The first start's echo and plate are set here */
static const uint8_t PF_SHINE_ON[] = {LEAD(100, 26, 0),
    P_O1_WAVE, W_SAW, P_O1_LVL, 110, P_O2_WAVE, W_SAW, P_O2_LVL, 104, P_O2_SEMI, 24, P_O2_FINE, 67,
    P_CUTOFF, 62, P_RESO, 28, P_FENV_AMT, 86, P_KEYTRK, 70, P_FA, 30, P_FD, 80, P_FS, 70, P_FR, 62,
    P_AA, 12, P_AD, 70, P_AS, 120, P_AR, 58, P_GLIDE, 38, P_VEL_FLT, 30, P_VEL_AMP, 30,
    P_LFO_SHAPE, L_TRI, P_LFO_RATE, 82, P_LFO_PITCH, 0, P_LFO_DELAY, 0, P_MOD_DEPTH, 10, P_DRIVE, 10,
    P_VINTAGE, 20, P_SPREAD, 0, P_VOLUME, 104,
    P_CHO_RATE, 36, P_CHO_DEPTH, 44, P_CHO_MIX, 0, P_DLY_TIME, DD_8D, P_DLY_FB, 46, P_DLY_TONE, 58, P_DLY_MIX, 30,
    P_REV_SIZE, 96, P_REV_DAMP, 62, P_REV_PRE, 26, P_REV_MIX, 38, X};
/* 2 US & THEM (STRINGS): both registers, the ensemble full, a slow bow and a long release, the top rolled off */
static const uint8_t PF_US_AND_THEM[] = {STRINGS(110, 84, 127),
    P_CUTOFF, 82, P_AA, 62, P_AR, 78, P_VEL_AMP, 0, P_LFO_PITCH, 0, P_MOD_DEPTH, 0, P_VOLUME, 109, X};
/* 3 ANY COLOUR (LEAD): a pulse against a sawtooth, more resonance, the feedback on for the thick overdriven edge */
static const uint8_t PF_ANY_COLOUR[] = {LEAD(90, 40, 60),
    P_O1_WAVE, W_SAW, P_O1_LVL, 110, P_O2_WAVE, W_PLS, P_O2_PW, 52, P_O2_LVL, 100, P_O2_SEMI, 24, P_O2_FINE, 69,
    P_CUTOFF, 74, P_RESO, 52, P_FENV_AMT, 100, P_KEYTRK, 80, P_FA, 4, P_FD, 66, P_FS, 55, P_FR, 55,
    P_AA, 4, P_AD, 70, P_AS, 115, P_AR, 50, P_GLIDE, 24, P_VEL_FLT, 50, P_VEL_AMP, 40,
    P_LFO_SHAPE, L_TRI, P_LFO_RATE, 84, P_MOD_DEPTH, 14, P_DRIVE, 30, P_VINTAGE, 25, P_SPREAD, 0, P_VOLUME, 92, X};
/* 4 ECHOES (STRINGS): the 4' register forward - quicker, brighter, for lines over a pad */
static const uint8_t PF_ECHOES[] = {STRINGS(84, 118, 127),
    P_CUTOFF, 100, P_AA, 44, P_AR, 66, P_VEL_AMP, 0, P_LFO_PITCH, 0, P_MOD_DEPTH, 0, P_VOLUME, 105, X};
/* 5 WELCOME (LEAD): a buzzing saw and a narrow pulse, the resonant ladder opening slowly on every note, vibrato
 * coming in by itself */
static const uint8_t PF_WELCOME[] = {LEAD(110, 50, 20),
    P_O1_WAVE, W_SAW, P_O1_LVL, 110, P_O2_WAVE, W_PLS, P_O2_PW, 40, P_O2_LVL, 100, P_O2_SEMI, 24, P_O2_FINE, 70,
    P_CUTOFF, 56, P_RESO, 60, P_FENV_AMT, 104, P_KEYTRK, 60, P_FA, 58, P_FD, 84, P_FS, 50, P_FR, 70,
    P_AA, 20, P_AD, 70, P_AS, 120, P_AR, 64, P_GLIDE, 30, P_VEL_FLT, 20, P_VEL_AMP, 30,
    P_LFO_SHAPE, L_TRI, P_LFO_RATE, 90, P_LFO_PITCH, 10, P_LFO_DELAY, 40, P_MOD_DEPTH, 8, P_DRIVE, 25,
    P_VINTAGE, 30, P_SPREAD, 0, P_VOLUME, 100, X};
/* 6 COMF. NUMB (STRINGS): the orchestra - both registers full, darker, a slower bow, a long tail */
static const uint8_t PF_COMF_NUMB[] = {STRINGS(120, 100, 127),
    P_CUTOFF, 74, P_AA, 76, P_AR, 88, P_VEL_AMP, 0, P_LFO_PITCH, 0, P_MOD_DEPTH, 0, P_VOLUME, 115, X};
/* 7 TIME (poly): an electric piano - a square fundamental under a closed 24 dB filter, a thin tine two octaves up;
 * harder is brighter and louder; tremolo across the stereo */
static const uint8_t PF_TIME[] = {P_O1_WAVE, W_PLS, P_O1_PW, 64, P_O1_LVL, 116, P_O2_WAVE, W_PLS, P_O2_PW, 12, P_O2_SEMI, 48,
    P_O2_LVL, 34, P_O2_FINE, 64, P_FTYPE, F_LP24, P_CUTOFF, 54, P_RESO, 4, P_FENV_AMT, 98, P_KEYTRK, 96,
    P_FA, 0, P_FD, 74, P_FS, 16, P_FR, 68, P_AA, 0, P_AD, 100, P_AS, 22, P_AR, 76, P_VEL_FLT, 105, P_VEL_AMP, 95,
    P_LFO_SHAPE, L_TRI, P_LFO_RATE, 88, P_LFO_PHASE, LP_SPREAD, P_LFO_AMP, 26, P_VINTAGE, 20, P_SPREAD, 80, P_VOLUME, 119, X};
/* 8 GREAT GIG (poly): a drawbar organ - two square waves an octave apart, no contour, a slow rotor in level and pitch */
static const uint8_t PF_GREAT_GIG[] = {P_O1_WAVE, W_PLS, P_O1_PW, 64, P_O1_LVL, 110, P_O2_WAVE, W_PLS, P_O2_PW, 64, P_O2_SEMI, 36,
    P_O2_LVL, 80, P_O2_FINE, 64, P_FTYPE, F_LP12, P_CUTOFF, 84, P_RESO, 0, P_FENV_AMT, 64, P_KEYTRK, 64,
    P_AA, 4, P_AD, 64, P_AS, 127, P_AR, 40, P_VEL_FLT, 0, P_VEL_AMP, 0,
    P_LFO_SHAPE, L_TRI, P_LFO_RATE, 61, P_LFO_PHASE, LP_SPREAD, P_LFO_AMP, 18, P_LFO_PITCH, 2, P_VINTAGE, 10, P_SPREAD, 60, P_VOLUME, 82, X};
/* 9 HAVE CIGAR (LEAD): funk - a short snap of the resonant ladder on every note, velocity opens it, some drive */
static const uint8_t PF_HAVE_CIGAR[] = {LEAD(80, 20, 35),
    P_O1_WAVE, W_SAW, P_O1_LVL, 110, P_O2_WAVE, W_SAW, P_O2_LVL, 100, P_O2_SEMI, 24, P_O2_FINE, 68,
    P_CUTOFF, 50, P_RESO, 70, P_FENV_AMT, 112, P_KEYTRK, 80, P_FA, 0, P_FD, 60, P_FS, 25, P_FR, 50,
    P_AA, 2, P_AD, 70, P_AS, 110, P_AR, 44, P_GLIDE, 12, P_VEL_FLT, 80, P_VEL_AMP, 40,
    P_LFO_RATE, 88, P_MOD_DEPTH, 10, P_DRIVE, 45, P_VINTAGE, 20, P_SPREAD, 0, P_VOLUME, 100, X};
/* 10 DOGS (LEAD): hollow - square waves an octave apart over a soft sub, a slow contour, a long glide */
static const uint8_t PF_DOGS[] = {LEAD(70, 10, 0),
    P_O1_WAVE, W_PLS, P_O1_PW, 64, P_O1_LVL, 110, P_O2_WAVE, W_PLS, P_O2_PW, 64, P_O2_LVL, 60, P_O2_SEMI, 36, P_O2_FINE, 66,
    P_CUTOFF, 66, P_RESO, 20, P_FENV_AMT, 80, P_KEYTRK, 70, P_FA, 40, P_FD, 80, P_FS, 80, P_FR, 66,
    P_AA, 30, P_AD, 70, P_AS, 120, P_AR, 66, P_GLIDE, 44, P_VEL_FLT, 30, P_VEL_AMP, 30,
    P_LFO_RATE, 86, P_MOD_DEPTH, 14, P_VINTAGE, 20, P_SPREAD, 0, P_VOLUME, 102, X};
/* 11 SHEEP (poly): the dark electric piano - a closed filter, a deep slow tremolo from side to side */
static const uint8_t PF_SHEEP[] = {P_O1_WAVE, W_PLS, P_O1_PW, 64, P_O1_LVL, 120, P_O2_WAVE, W_PLS, P_O2_PW, 20, P_O2_SEMI, 36,
    P_O2_LVL, 36, P_O2_FINE, 64, P_FTYPE, F_LP24, P_CUTOFF, 46, P_RESO, 8, P_FENV_AMT, 96, P_KEYTRK, 90,
    P_FA, 0, P_FD, 80, P_FS, 30, P_FR, 70, P_AA, 0, P_AD, 104, P_AS, 40, P_AR, 84, P_VEL_FLT, 110, P_VEL_AMP, 90,
    P_LFO_SHAPE, L_TRI, P_LFO_RATE, 94, P_LFO_PHASE, LP_SPREAD, P_LFO_AMP, 50, P_VINTAGE, 25, P_SPREAD, 110, P_VOLUME, 113, X};
/* 12 MONEY (poly): a reed piano - a narrow pulse with an octave above, drive for the bark, a quick tremolo */
static const uint8_t PF_MONEY[] = {P_O1_WAVE, W_PLS, P_O1_PW, 34, P_O1_LVL, 110, P_O2_WAVE, W_PLS, P_O2_PW, 60, P_O2_SEMI, 36,
    P_O2_LVL, 44, P_O2_FINE, 64, P_FTYPE, F_LP12, P_CUTOFF, 56, P_RESO, 18, P_FENV_AMT, 100, P_KEYTRK, 80,
    P_FA, 0, P_FD, 62, P_FS, 20, P_FR, 56, P_AA, 0, P_AD, 92, P_AS, 28, P_AR, 60, P_DRIVE, 40, P_VEL_FLT, 100, P_VEL_AMP, 90,
    P_LFO_SHAPE, L_TRI, P_LFO_RATE, 97, P_LFO_PHASE, LP_SYNC, P_LFO_AMP, 40, P_VINTAGE, 25, P_SPREAD, 40, P_VOLUME, 102, X};
/* 13 ON THE RUN (LEAD): the sequence - hold a few keys: sixteenths climbing through them, a short bright snap each,
 * the filter drifting slowly by itself */
static const uint8_t PF_ON_THE_RUN[] = {LEAD(0, 0, 0),
    P_O1_WAVE, W_SAW, P_O1_LVL, 110, P_O2_WAVE, W_SAW, P_O2_LVL, 96, P_O2_SEMI, 24, P_O2_FINE, 66,
    P_CUTOFF, 66, P_RESO, 50, P_FENV_AMT, 100, P_KEYTRK, 70, P_FA, 0, P_FD, 48, P_FS, 10, P_FR, 40,
    P_AA, 0, P_AD, 60, P_AS, 90, P_AR, 30, P_GLIDE, 0, P_VEL_FLT, 20, P_VEL_AMP, 20,
    P_ARP_MODE, A_UP, P_ARP_DIV, D_16, P_ARP_OCT, 1, P_ARP_GATE, 65,
    P_LFO_SHAPE, L_TRI, P_LFO_RATE, 30, P_LFO_FLT, 40, P_VINTAGE, 20, P_SPREAD, 0, P_VOLUME, 121, X};
/* 14 1 OF THESE (LEAD): the bass - saw, pulse and a strong sub, a short contour, driven */
static const uint8_t PF_ONE_OF_THESE[] = {LEAD(110, 10, 25),
    P_O1_WAVE, W_SAW, P_O1_LVL, 115, P_O2_WAVE, W_PLS, P_O2_PW, 50, P_O2_LVL, 90, P_O2_SEMI, 24, P_O2_FINE, 66,
    P_CUTOFF, 48, P_RESO, 30, P_FENV_AMT, 96, P_KEYTRK, 40, P_FA, 0, P_FD, 62, P_FS, 30, P_FR, 40,
    P_AA, 0, P_AD, 76, P_AS, 90, P_AR, 36, P_GLIDE, 0, P_VEL_FLT, 40, P_VEL_AMP, 40, P_DRIVE, 50,
    P_VINTAGE, 15, P_SPREAD, 0, P_VOLUME, 106, X};
/* 15 SEE EMILY (poly): a combo organ - two narrow pulses an octave apart, bright, a quick vibrato, no velocity */
static const uint8_t PF_SEE_EMILY[] = {P_O1_WAVE, W_PLS, P_O1_PW, 30, P_O1_LVL, 110, P_O2_WAVE, W_PLS, P_O2_PW, 30, P_O2_SEMI, 36,
    P_O2_LVL, 100, P_O2_FINE, 64, P_FTYPE, F_LP12, P_CUTOFF, 100, P_RESO, 10, P_FENV_AMT, 64, P_KEYTRK, 64,
    P_AA, 2, P_AD, 64, P_AS, 127, P_AR, 30, P_VEL_FLT, 0, P_VEL_AMP, 0,
    P_LFO_SHAPE, L_TRI, P_LFO_RATE, 98, P_LFO_PHASE, LP_SYNC, P_LFO_PITCH, 16, P_VINTAGE, 15, P_SPREAD, 30, P_VOLUME, 79, X};
/* 16 ASTRONOMY (poly): the combo organ's other tab - saw and pulse, a pulse two octaves up, a notch in the middle,
 * a faster and deeper vibrato */
static const uint8_t PF_ASTRONOMY[] = {P_O1_WAVE, W_BOTH, P_O1_PW, 50, P_O1_LVL, 104, P_O2_WAVE, W_PLS, P_O2_PW, 20, P_O2_SEMI, 48,
    P_O2_LVL, 70, P_O2_FINE, 64, P_FTYPE, F_SEM, P_FMORPH, 40, P_CUTOFF, 88, P_RESO, 20, P_FENV_AMT, 64, P_KEYTRK, 64,
    P_AA, 2, P_AD, 64, P_AS, 127, P_AR, 36, P_VEL_FLT, 0, P_VEL_AMP, 0,
    P_LFO_SHAPE, L_TRI, P_LFO_RATE, 100, P_LFO_PHASE, LP_SYNC, P_LFO_PITCH, 22, P_LFO_AMP, 20, P_VINTAGE, 20, P_SPREAD, 40, P_VOLUME, 103, X};
/* 17 SAUCERFUL (STRINGS): the 8' register alone, dark and slow - a choir of reeds for long chords */
static const uint8_t PF_SAUCERFUL[] = {STRINGS(124, 0, 110),
    P_CUTOFF, 72, P_AA, 84, P_AR, 92, P_VEL_AMP, 0, P_LFO_PITCH, 0, P_MOD_DEPTH, 0, P_VOLUME, 127, X};
/* 18 ATOM HEART (poly): a brass section - two saws, the filter opening on the attack, vibrato late in the note */
static const uint8_t PF_ATOM_HEART[] = {P_O1_WAVE, W_SAW, P_O1_LVL, 110, P_O2_WAVE, W_SAW, P_O2_LVL, 104, P_O2_FINE, 72,
    P_FTYPE, F_LP24, P_CUTOFF, 50, P_RESO, 12, P_FENV_AMT, 106, P_KEYTRK, 60, P_FA, 52, P_FD, 78, P_FS, 50, P_FR, 60,
    P_AA, 36, P_AD, 70, P_AS, 110, P_AR, 52, P_VEL_FLT, 70, P_VEL_AMP, 60,
    P_LFO_SHAPE, L_TRI, P_LFO_RATE, 90, P_LFO_PITCH, 8, P_LFO_DELAY, 70, P_VINTAGE, 40, P_SPREAD, 70, P_VOLUME, 104, X};
/* 19 BREATHE (poly): soft keys - a square and a quiet saw under a nearly closed filter, a slow release, a gentle sway */
static const uint8_t PF_BREATHE[] = {P_O1_WAVE, W_PLS, P_O1_PW, 64, P_O1_LVL, 100, P_O2_WAVE, W_SAW, P_O2_LVL, 50, P_O2_FINE, 72,
    P_FTYPE, F_LP24, P_CUTOFF, 44, P_RESO, 6, P_FENV_AMT, 84, P_KEYTRK, 80, P_FA, 20, P_FD, 90, P_FS, 40, P_FR, 84,
    P_AA, 28, P_AD, 100, P_AS, 80, P_AR, 88, P_VEL_FLT, 80, P_VEL_AMP, 70,
    P_LFO_SHAPE, L_TRI, P_LFO_RATE, 70, P_LFO_PHASE, LP_SPREAD, P_LFO_AMP, 14, P_VINTAGE, 45, P_SPREAD, 110, P_VOLUME, 111, X};
/* 20 ECLIPSE (poly): the full organ - saw and square with a twelfth above, overdriven, the rotor fast */
static const uint8_t PF_ECLIPSE[] = {P_O1_WAVE, W_BOTH, P_O1_PW, 64, P_O1_LVL, 110, P_O2_WAVE, W_PLS, P_O2_PW, 64, P_O2_SEMI, 43,
    P_O2_LVL, 70, P_O2_FINE, 64, P_FTYPE, F_LP12, P_CUTOFF, 92, P_RESO, 6, P_FENV_AMT, 64, P_KEYTRK, 64, P_DRIVE, 60,
    P_AA, 2, P_AD, 64, P_AS, 127, P_AR, 34, P_VEL_FLT, 0, P_VEL_AMP, 0,
    P_LFO_SHAPE, L_TRI, P_LFO_RATE, 99, P_LFO_PHASE, LP_SPREAD, P_LFO_AMP, 30, P_LFO_PITCH, 6, P_VINTAGE, 15, P_SPREAD, 100, P_VOLUME, 57, X};
/* 21 MAROONED (LEAD): one square wave, nearly pure, a very long glide and a whole octave of bend */
static const uint8_t PF_MAROONED[] = {LEAD(0, 0, 0),
    P_O1_WAVE, W_PLS, P_O1_PW, 64, P_O1_LVL, 110, P_O2_WAVE, W_OFF, P_O2_LVL, 0,
    P_CUTOFF, 70, P_RESO, 10, P_FENV_AMT, 70, P_KEYTRK, 100, P_FA, 30, P_FD, 80, P_FS, 100, P_FR, 70,
    P_AA, 24, P_AD, 70, P_AS, 127, P_AR, 70, P_GLIDE, 72, P_BEND, 12, P_VEL_FLT, 20, P_VEL_AMP, 30,
    P_LFO_SHAPE, L_TRI, P_LFO_RATE, 88, P_MOD_DEPTH, 18, P_VINTAGE, 10, P_SPREAD, 0, P_VOLUME, 102, X};
/* 22 HIGH HOPES (poly): a bell - cross-modulation for the clang, no sustain, a long ring */
static const uint8_t PF_HIGH_HOPES[] = {P_O1_WAVE, W_PLS, P_O1_PW, 64, P_O1_LVL, 100, P_O2_WAVE, W_SAW, P_O2_SEMI, 41, P_O2_LVL, 30,
    P_XMOD, 85, P_FTYPE, F_LP12, P_CUTOFF, 104, P_RESO, 5, P_FENV_AMT, 90, P_KEYTRK, 100, P_FA, 0, P_FD, 92, P_FS, 0, P_FR, 90,
    P_AA, 0, P_AD, 100, P_AS, 0, P_AR, 96, P_VEL_FLT, 60, P_VEL_AMP, 80, P_VINTAGE, 20, P_SPREAD, 80, P_VOLUME, 102, X};
/* 23 WEARING (LEAD): a reed - a narrow pulse over a quiet saw, the breath in the velocity, vibrato late */
static const uint8_t PF_WEARING[] = {LEAD(40, 10, 10),
    P_O1_WAVE, W_PLS, P_O1_PW, 30, P_O1_LVL, 110, P_O2_WAVE, W_SAW, P_O2_LVL, 60, P_O2_SEMI, 24, P_O2_FINE, 66,
    P_CUTOFF, 58, P_RESO, 35, P_FENV_AMT, 92, P_KEYTRK, 80, P_FA, 30, P_FD, 70, P_FS, 70, P_FR, 56,
    P_AA, 16, P_AD, 70, P_AS, 115, P_AR, 56, P_GLIDE, 20, P_VEL_FLT, 90, P_VEL_AMP, 70,
    P_LFO_SHAPE, L_TRI, P_LFO_RATE, 90, P_LFO_PITCH, 6, P_LFO_DELAY, 70, P_MOD_DEPTH, 10, P_VINTAGE, 20, P_SPREAD, 0, P_VOLUME, 106, X};
/* 24 SORROW (poly, unison): six voices on one key, an octave below under them, driven: a wall */
static const uint8_t PF_SORROW[] = {P_MODE, M_UNISON, P_UNI_N, 6, P_UNI_DET, 44, P_O1_WAVE, W_SAW, P_O1_LVL, 110,
    P_O2_WAVE, W_SAW, P_O2_SEMI, 12, P_O2_LVL, 100, P_O2_FINE, 66, P_FTYPE, F_LP24, P_CUTOFF, 58, P_RESO, 18,
    P_FENV_AMT, 84, P_KEYTRK, 60, P_FA, 30, P_FD, 90, P_FS, 70, P_FR, 70, P_DRIVE, 55,
    P_AA, 10, P_AD, 70, P_AS, 120, P_AR, 70, P_GLIDE, 20, P_VINTAGE, 60, P_SPREAD, 120, P_VOLUME, 81, X};

/* ---- BANK 2 / PRISM */
/* 25 OBSCURED (poly, unison): a drone - four voices, the filter pulsed by a square LFO */
static const uint8_t PF_OBSCURED[] = {P_MODE, M_UNISON, P_UNI_N, 4, P_UNI_DET, 30, P_O1_WAVE, W_SAW, P_O1_LVL, 110,
    P_O2_WAVE, W_PLS, P_O2_PW, 40, P_O2_SEMI, 12, P_O2_LVL, 90, P_FTYPE, F_LP24, P_CUTOFF, 44, P_RESO, 40, P_FENV_AMT, 64,
    P_KEYTRK, 50, P_LFO_SHAPE, L_SQR, P_LFO_RATE, 84, P_LFO_PHASE, LP_SYNC, P_LFO_FLT, 50,
    P_AA, 60, P_AD, 70, P_AS, 127, P_AR, 100, P_VEL_FLT, 0, P_VEL_AMP, 20, P_VINTAGE, 70, P_SPREAD, 110, P_VOLUME, 116, X};
/* 26 CIRRUS MIN (poly): a quiet organ pad - squares an octave apart behind a closed filter, hardly moving */
static const uint8_t PF_CIRRUS_MIN[] = {P_O1_WAVE, W_PLS, P_O1_PW, 64, P_O1_LVL, 100, P_O2_WAVE, W_PLS, P_O2_PW, 64, P_O2_SEMI, 36,
    P_O2_LVL, 50, P_O2_FINE, 66, P_FTYPE, F_LP24, P_CUTOFF, 58, P_RESO, 0, P_FENV_AMT, 64, P_KEYTRK, 70,
    P_AA, 44, P_AD, 64, P_AS, 127, P_AR, 80, P_VEL_FLT, 0, P_VEL_AMP, 0,
    P_LFO_SHAPE, L_TRI, P_LFO_RATE, 92, P_LFO_PHASE, LP_FREE, P_LFO_PITCH, 5, P_LFO_AMP, 8, P_VINTAGE, 30, P_SPREAD, 90, P_VOLUME, 119, X};
/* 27 CAREFUL AX (poly): the thin organ - very narrow pulses through a high-pass, a nervous vibrato */
static const uint8_t PF_CAREFUL_AX[] = {P_O1_WAVE, W_PLS, P_O1_PW, 18, P_O1_LVL, 100, P_O2_WAVE, W_PLS, P_O2_PW, 18, P_O2_SEMI, 36,
    P_O2_LVL, 60, P_O2_FINE, 64, P_FTYPE, F_HP12, P_CUTOFF, 50, P_RESO, 10, P_FENV_AMT, 64, P_KEYTRK, 64,
    P_AA, 6, P_AD, 64, P_AS, 127, P_AR, 50, P_VEL_FLT, 0, P_VEL_AMP, 0,
    P_LFO_SHAPE, L_TRI, P_LFO_RATE, 97, P_LFO_PHASE, LP_SYNC, P_LFO_PITCH, 14, P_VINTAGE, 20, P_SPREAD, 40, P_VOLUME, 100, X};
/* 28 MAIN THEME (poly, dual): an organ drone that phases - two pulses whose widths drift against each other */
static const uint8_t PF_MAIN_THEME[] = {P_MODE, M_DUAL, P_UNI_DET, 30, P_O1_WAVE, W_PLS, P_O1_PW, 50, P_O1_LVL, 104,
    P_O2_WAVE, W_PLS, P_O2_PW, 70, P_O2_LVL, 100, P_O2_FINE, 70, P_LFO_SHAPE, L_TRI, P_LFO_RATE, 44, P_LFO_PHASE, LP_SPREAD,
    P_LFO_PWM, 70, P_FTYPE, F_SEM, P_FMORPH, 30, P_CUTOFF, 80, P_RESO, 30, P_FENV_AMT, 64,
    P_AA, 50, P_AD, 64, P_AS, 127, P_AR, 90, P_VEL_FLT, 0, P_VEL_AMP, 0, P_VINTAGE, 40, P_SPREAD, 127, P_VOLUME, 86, X};
/* 29 CHILDHOOD (LEAD): an arpeggio in the order played, eighths over two octaves, pulses whose width moves */
static const uint8_t PF_CHILDHOOD[] = {LEAD(60, 10, 0),
    P_O1_WAVE, W_PLS, P_O1_PW, 50, P_O1_LVL, 110, P_O2_WAVE, W_PLS, P_O2_PW, 80, P_O2_LVL, 96, P_O2_SEMI, 24, P_O2_FINE, 70,
    P_CUTOFF, 64, P_RESO, 40, P_FENV_AMT, 90, P_KEYTRK, 80, P_FA, 0, P_FD, 56, P_FS, 20, P_FR, 50,
    P_AA, 0, P_AD, 66, P_AS, 50, P_AR, 50, P_VEL_FLT, 30, P_VEL_AMP, 30,
    P_ARP_MODE, A_PLAY, P_ARP_DIV, D_8, P_ARP_OCT, 2, P_ARP_GATE, 70,
    P_LFO_SHAPE, L_TRI, P_LFO_RATE, 60, P_LFO_PWM, 40, P_VINTAGE, 20, P_SPREAD, 0, P_VOLUME, 116, X};
/* 30 MUDMEN (STRINGS): the 4' register nearly alone, wide open - glass over the band */
static const uint8_t PF_MUDMEN[] = {STRINGS(60, 124, 127),
    P_CUTOFF, 110, P_AA, 56, P_AR, 72, P_VEL_AMP, 0, P_LFO_PITCH, 0, P_MOD_DEPTH, 0, P_VOLUME, 103, X};
/* 31 SYSYPHUS (STRINGS): the ensemble off - the divide-down oscillators bare, as a string machine's reedy organ
 * tab, with a vibrato of its own */
static const uint8_t PF_SYSYPHUS[] = {STRINGS(118, 96, 0),
    P_CUTOFF, 92, P_AA, 30, P_AR, 50, P_VEL_AMP, 0, P_LFO_SHAPE, L_TRI, P_LFO_RATE, 94, P_LFO_PITCH, 8, P_MOD_DEPTH, 0,
    P_VOLUME, 102, X};
/* 32 MOONHEAD (poly): eerie - a fifth between the oscillators, a notch wandering through them, very slow */
static const uint8_t PF_MOONHEAD[] = {P_O1_WAVE, W_SAW, P_O1_LVL, 90, P_O2_WAVE, W_SAW, P_O2_SEMI, 31, P_O2_LVL, 80, P_O2_FINE, 76,
    P_FTYPE, F_NOTCH, P_CUTOFF, 70, P_RESO, 50, P_FENV_AMT, 64, P_KEYTRK, 40,
    P_LFO_SHAPE, L_TRI, P_LFO_RATE, 36, P_LFO_PHASE, LP_SPREAD, P_LFO_FLT, 40,
    P_AA, 90, P_AD, 64, P_AS, 127, P_AR, 104, P_VEL_FLT, 0, P_VEL_AMP, 20, P_VINTAGE, 80, P_SPREAD, 127, P_VOLUME, 109, X};
/* 33 FREE FOUR (LEAD): the buzz - three saws spread apart, the output fed back hard into the mixer, driven */
static const uint8_t PF_FREE_FOUR[] = {LEAD(120, 60, 90),
    P_O1_WAVE, W_SAW, P_O1_LVL, 110, P_O2_WAVE, W_SAW, P_O2_LVL, 104, P_O2_SEMI, 24, P_O2_FINE, 72,
    P_CUTOFF, 60, P_RESO, 40, P_FENV_AMT, 84, P_KEYTRK, 60, P_FA, 0, P_FD, 70, P_FS, 60, P_FR, 50,
    P_AA, 2, P_AD, 70, P_AS, 120, P_AR, 40, P_GLIDE, 16, P_VEL_FLT, 30, P_VEL_AMP, 30, P_DRIVE, 70,
    P_LFO_RATE, 88, P_MOD_DEPTH, 10, P_VINTAGE, 30, P_SPREAD, 0, P_VOLUME, 88, X};
/* 34 PIGS (poly, mono): a voice - a resonant band-pass swept by the contour and a slow LFO, one note at a time */
static const uint8_t PF_PIGS[] = {P_MODE, M_MONO, P_O1_WAVE, W_SAW, P_O1_LVL, 110, P_O2_WAVE, W_PLS, P_O2_PW, 30, P_O2_LVL, 90,
    P_O2_FINE, 68, P_FTYPE, F_BP12, P_CUTOFF, 56, P_RESO, 80, P_FENV_AMT, 110, P_KEYTRK, 50, P_FA, 30, P_FD, 64, P_FS, 40, P_FR, 50,
    P_LFO_SHAPE, L_TRI, P_LFO_RATE, 80, P_LFO_FLT, 30, P_AA, 4, P_AD, 70, P_AS, 120, P_AR, 40, P_GLIDE, 20, P_DRIVE, 30,
    P_VEL_FLT, 60, P_VINTAGE, 20, P_SPREAD, 20, P_VOLUME, 107, X};
/* 35 BRICK PT 2 (poly): a clavinet - narrow pulses, the filter snapping shut, key tracking full, dying away under the finger */
static const uint8_t PF_BRICK_PT_2[] = {P_O1_WAVE, W_PLS, P_O1_PW, 22, P_O1_LVL, 110, P_O2_WAVE, W_PLS, P_O2_PW, 22, P_O2_LVL, 100,
    P_O2_FINE, 67, P_FTYPE, F_LP12, P_CUTOFF, 66, P_RESO, 44, P_FENV_AMT, 100, P_KEYTRK, 120, P_FA, 0, P_FD, 66, P_FS, 10, P_FR, 34,
    P_AA, 0, P_AD, 94, P_AS, 0, P_AR, 34, P_VEL_FLT, 80, P_VEL_AMP, 80, P_VINTAGE, 15, P_SPREAD, 50, P_VOLUME, 107, X};
/* 36 YOUNG LUST (poly): the organ driven hard - a click of the filter on every key, a twelfth above, the rotor fast */
static const uint8_t PF_YOUNG_LUST[] = {P_O1_WAVE, W_PLS, P_O1_PW, 64, P_O1_LVL, 110, P_O2_WAVE, W_PLS, P_O2_PW, 64, P_O2_SEMI, 43,
    P_O2_LVL, 80, P_O2_FINE, 64, P_FTYPE, F_LP12, P_CUTOFF, 76, P_RESO, 10, P_FENV_AMT, 90, P_KEYTRK, 64,
    P_FA, 0, P_FD, 40, P_FS, 0, P_FR, 40, P_DRIVE, 75, P_AA, 0, P_AD, 64, P_AS, 127, P_AR, 30, P_VEL_FLT, 0, P_VEL_AMP, 0,
    P_LFO_SHAPE, L_TRI, P_LFO_RATE, 99, P_LFO_PHASE, LP_SPREAD, P_LFO_AMP, 20, P_VINTAGE, 15, P_SPREAD, 80, P_VOLUME, 60, X};
/* 37 HEY YOU (poly): a warm pad - two pulses whose widths drift, a slow filter, wide */
static const uint8_t PF_HEY_YOU[] = {P_O1_WAVE, W_PLS, P_O1_PW, 50, P_O1_LVL, 104, P_O2_WAVE, W_PLS, P_O2_PW, 78, P_O2_LVL, 100,
    P_O2_FINE, 73, P_LFO_SHAPE, L_TRI, P_LFO_RATE, 46, P_LFO_PHASE, LP_SPREAD, P_LFO_PWM, 50,
    P_FTYPE, F_LP24, P_CUTOFF, 56, P_RESO, 10, P_FENV_AMT, 82, P_KEYTRK, 70, P_FA, 84, P_FD, 96, P_FS, 60, P_FR, 96,
    P_AA, 80, P_AD, 80, P_AS, 120, P_AR, 100, P_VEL_FLT, 20, P_VEL_AMP, 30, P_VINTAGE, 55, P_SPREAD, 120, P_VOLUME, 103, X};
/* 38 THE TRIAL (STRINGS): the orchestra playing short - a quick bow, a short release, bright, velocity counts */
static const uint8_t PF_THE_TRIAL[] = {STRINGS(110, 110, 100),
    P_CUTOFF, 104, P_AA, 36, P_AR, 56, P_VEL_AMP, 60, P_LFO_PITCH, 0, P_MOD_DEPTH, 0, P_VOLUME, 106, X};
/* 39 MOTHER (poly): a reed organ - one soft pulse, no contour, a breath of tremolo */
static const uint8_t PF_MOTHER[] = {P_O1_WAVE, W_PLS, P_O1_PW, 40, P_O1_LVL, 110, P_O2_WAVE, W_OFF, P_O2_LVL, 0,
    P_FTYPE, F_LP12, P_CUTOFF, 66, P_RESO, 5, P_FENV_AMT, 64, P_KEYTRK, 70,
    P_AA, 20, P_AD, 64, P_AS, 127, P_AR, 60, P_VEL_FLT, 0, P_VEL_AMP, 10,
    P_LFO_SHAPE, L_TRI, P_LFO_RATE, 90, P_LFO_PHASE, LP_FREE, P_LFO_AMP, 10, P_VINTAGE, 20, P_SPREAD, 50, P_VOLUME, 104, X};
/* 40 VERA (STRINGS): a pad - a second to arrive, longer to leave, soft */
static const uint8_t PF_VERA[] = {STRINGS(104, 70, 127),
    P_CUTOFF, 68, P_AA, 90, P_AR, 100, P_VEL_AMP, 0, P_LFO_PITCH, 0, P_MOD_DEPTH, 0, P_VOLUME, 124, X};
/* 41 SIGNS LIFE (poly): the slow sweep - two saws, the resonant filter opening over seconds and closing again */
static const uint8_t PF_SIGNS_LIFE[] = {P_O1_WAVE, W_SAW, P_O1_LVL, 106, P_O2_WAVE, W_SAW, P_O2_LVL, 100, P_O2_FINE, 75,
    P_FTYPE, F_LP24, P_CUTOFF, 32, P_RESO, 24, P_FENV_AMT, 124, P_KEYTRK, 50, P_FA, 108, P_FD, 104, P_FS, 60, P_FR, 100,
    P_AA, 88, P_AD, 80, P_AS, 127, P_AR, 104, P_VEL_FLT, 0, P_VEL_AMP, 20,
    P_LFO_SHAPE, L_TRI, P_LFO_RATE, 30, P_LFO_FLT, 12, P_VINTAGE, 60, P_SPREAD, 115, P_VOLUME, 106, X};
/* 42 TERMINAL F (poly): glass - a pulse and a saw an octave up through the state-variable filter turned towards
 * high-pass, the pulse width drifting */
static const uint8_t PF_TERMINAL_F[] = {P_O1_WAVE, W_PLS, P_O1_PW, 50, P_O1_LVL, 104, P_O2_WAVE, W_SAW, P_O2_SEMI, 36, P_O2_LVL, 80,
    P_O2_FINE, 72, P_FTYPE, F_SEM, P_FMORPH, 100, P_CUTOFF, 60, P_RESO, 30, P_FENV_AMT, 76, P_FA, 70, P_FD, 90, P_FS, 60, P_FR, 90,
    P_AA, 70, P_AD, 80, P_AS, 120, P_AR, 100, P_VEL_FLT, 20, P_VEL_AMP, 30,
    P_LFO_SHAPE, L_TRI, P_LFO_RATE, 50, P_LFO_PHASE, LP_SPREAD, P_LFO_PWM, 30, P_VINTAGE, 50, P_SPREAD, 127, P_VOLUME, 109, X};
/* 43 CLUSTER 1 (poly): soft piano-like keys - a saw and a thin pulse above, struck and decaying, all in the touch */
static const uint8_t PF_CLUSTER_1[] = {P_O1_WAVE, W_SAW, P_O1_LVL, 115, P_O2_WAVE, W_PLS, P_O2_PW, 26, P_O2_SEMI, 36, P_O2_LVL, 50,
    P_O2_FINE, 66, P_FTYPE, F_LP24, P_CUTOFF, 60, P_RESO, 8, P_FENV_AMT, 100, P_KEYTRK, 100, P_FA, 0, P_FD, 76, P_FS, 14, P_FR, 66,
    P_AA, 0, P_AD, 98, P_AS, 40, P_AR, 70, P_VEL_FLT, 110, P_VEL_AMP, 100, P_VINTAGE, 30, P_SPREAD, 70, P_VOLUME, 117, X};
/* 44 ALLONS-Y (poly): a plucked arpeggio, up and down in sixteenths - made for the echo */
static const uint8_t PF_ALLONS_Y[] = {P_ARP_MODE, A_UPDN, P_ARP_DIV, D_16, P_ARP_OCT, 1, P_ARP_GATE, 60,
    P_O1_WAVE, W_SAW, P_O1_LVL, 106, P_O2_WAVE, W_PLS, P_O2_PW, 40, P_O2_LVL, 96, P_O2_FINE, 68,
    P_FTYPE, F_LP12, P_CUTOFF, 68, P_RESO, 30, P_FENV_AMT, 112, P_KEYTRK, 90, P_FA, 0, P_FD, 62, P_FS, 0, P_FR, 40,
    P_AA, 0, P_AD, 76, P_AS, 0, P_AR, 40, P_VEL_FLT, 40, P_VEL_AMP, 40, P_VINTAGE, 30, P_SPREAD, 90, P_VOLUME, 117, X};
/* 45 TALKIN HAW (poly, dual): voices - a band-pass that does not follow the keys, a little breath, slow to speak */
static const uint8_t PF_TALKIN_HAW[] = {P_MODE, M_DUAL, P_UNI_DET, 36, P_O1_WAVE, W_SAW, P_O1_LVL, 100, P_O2_WAVE, W_PLS, P_O2_PW, 64,
    P_O2_LVL, 70, P_O2_FINE, 72, P_NOISE, 14, P_FTYPE, F_BP12, P_CUTOFF, 74, P_RESO, 46, P_FENV_AMT, 70, P_KEYTRK, 20,
    P_FA, 70, P_FD, 90, P_FS, 80, P_FR, 90, P_AA, 72, P_AD, 80, P_AS, 127, P_AR, 96, P_VEL_FLT, 0, P_VEL_AMP, 20,
    P_LFO_SHAPE, L_TRI, P_LFO_RATE, 88, P_LFO_PHASE, LP_SPREAD, P_LFO_PITCH, 6, P_LFO_DELAY, 60, P_LFO_FLT, 8,
    P_VINTAGE, 60, P_SPREAD, 120, P_VOLUME, 107, X};
/* 46 AUTUMN 68 (poly, dual): the pipe organ - squares at 16' and 8', two ranks a little apart, the hall is the reverb's */
static const uint8_t PF_AUTUMN_68[] = {P_MODE, M_DUAL, P_UNI_DET, 14, P_O1_WAVE, W_PLS, P_O1_PW, 64, P_O1_LVL, 110,
    P_O2_WAVE, W_PLS, P_O2_PW, 64, P_O2_SEMI, 12, P_O2_LVL, 110, P_O2_FINE, 64, P_FTYPE, F_LP12, P_CUTOFF, 96, P_RESO, 0,
    P_FENV_AMT, 64, P_KEYTRK, 64, P_AA, 30, P_AD, 64, P_AS, 127, P_AR, 70, P_VEL_FLT, 0, P_VEL_AMP, 0,
    P_VINTAGE, 10, P_SPREAD, 100, P_VOLUME, 69, X};
/* 47 QUICKSILVR (poly): wind - noise through a resonant band-pass that follows the keys and wanders */
static const uint8_t PF_QUICKSILVR[] = {P_NOISE, 110, P_O1_WAVE, W_OFF, P_O2_WAVE, W_OFF, P_FTYPE, F_BP12, P_CUTOFF, 50, P_RESO, 84,
    P_FENV_AMT, 100, P_KEYTRK, 127, P_FA, 110, P_FD, 110, P_FS, 80, P_FR, 110, P_AA, 100, P_AD, 80, P_AS, 127, P_AR, 110,
    P_LFO_SHAPE, L_RND, P_LFO_RATE, 40, P_LFO_PHASE, LP_SPREAD, P_LFO_FLT, 30, P_VEL_FLT, 0, P_VEL_AMP, 20,
    P_VINTAGE, 40, P_SPREAD, 127, P_VOLUME, 108, X};
/* 48 BIKE (poly, mono): clockwork - a sample-and-hold LFO throws the pitch and a ringing filter about */
static const uint8_t PF_BIKE[] = {P_MODE, M_MONO, P_O1_WAVE, W_PLS, P_O1_PW, 64, P_O1_LVL, 110, P_O2_WAVE, W_OFF, P_O2_LVL, 0,
    P_FTYPE, F_LP12, P_CUTOFF, 60, P_RESO, 90, P_FENV_AMT, 64, P_KEYTRK, 0,
    P_LFO_SHAPE, L_SH, P_LFO_RATE, 100, P_LFO_PHASE, LP_SYNC, P_LFO_FLT, 90, P_LFO_PITCH, 40,
    P_AA, 0, P_AD, 64, P_AS, 127, P_AR, 30, P_VEL_FLT, 0, P_VEL_AMP, 20, P_VINTAGE, 0, P_SPREAD, 30, P_VOLUME, 107, X};

/* ---- BANK 3 / BEAT (0.5): the DRUMS engine's kits. KIT, TUNE, DECAY, and TONE (the CUTOFF knob: 64 = as made, lower
 * = less noise and metal, higher = less tone). Sixteen drums from the lowest key up, then eleven keys of one tuned drum */
#define DRUMS(kit, tune, decay, tone) P_ENGINE, ENG_DRUMS, P_X1, (kit), P_X2, (tune), P_X3, (decay), P_CUTOFF, (tone)
/* 49 KIT TIME: a dry seventies kit, rototoms on the tuned keys, clocks and bells above */
static const uint8_t PF_KIT_TIME[] = {DRUMS(0, 64, 64, 64), P_VOLUME, 110, X};
/* 50 KIT SPEAK: the heartbeat, clocks, a till and coins, a hum - the sounds before the first chord */
static const uint8_t PF_KIT_SPEAK[] = {DRUMS(1, 64, 64, 64), P_VOLUME, 114, X};
/* 51 KIT NUMB: the big slow kit - a deep kick, a long snare, wide toms */
static const uint8_t PF_KIT_NUMB[] = {DRUMS(2, 64, 64, 64), P_VOLUME, 113, X};
/* 52 KIT SHINE: brushes and mallets, swells, glass */
static const uint8_t PF_KIT_SHINE[] = {DRUMS(3, 64, 64, 64), P_VOLUME, 113, X};
/* 53 KIT ONE: the hard one - a tight kick, sweeps and wind, a reversed cymbal */
static const uint8_t PF_KIT_ONE[] = {DRUMS(4, 64, 64, 64), P_VOLUME, 109, X};
/* 54 ROTOTOMS: KIT TIME tuned up and ringing, the tone forward */
static const uint8_t PF_ROTOTOMS[] = {DRUMS(0, 80, 84, 50), P_VOLUME, 111, X};
/* 55 HEARTBEAT: KIT SPEAK a fourth down, long and dark */
static const uint8_t PF_HEARTBEAT[] = {DRUMS(1, 38, 88, 44), P_VOLUME, 105, X};
/* 56 NUMB BIG: KIT NUMB lower and longer still */
static const uint8_t PF_NUMB_BIG[] = {DRUMS(2, 48, 92, 60), P_VOLUME, 112, X};
/* 57 BRUSHES: KIT SHINE short and bright, the noise forward */
static const uint8_t PF_BRUSHES[] = {DRUMS(3, 72, 44, 84), P_VOLUME, 118, X};
/* 58 ONE HEAVY: KIT ONE a third down, the decays long */
static const uint8_t PF_ONE_HEAVY[] = {DRUMS(4, 44, 80, 58), P_VOLUME, 110, X};
#undef DRUMS
#undef LEAD
#undef STRINGS
#undef X

static const factory_t FACT_INIT = {"INIT", PF_INIT};   /* 59-99 until saved */
static const factory_t FACTORY[NFACT] = {
    {"SHINE ON", PF_SHINE_ON}, {"US & THEM", PF_US_AND_THEM}, {"ANY COLOUR", PF_ANY_COLOUR}, {"ECHOES", PF_ECHOES},
    {"WELCOME", PF_WELCOME}, {"COMF. NUMB", PF_COMF_NUMB}, {"TIME", PF_TIME}, {"GREAT GIG", PF_GREAT_GIG},
    {"HAVE CIGAR", PF_HAVE_CIGAR}, {"DOGS", PF_DOGS}, {"SHEEP", PF_SHEEP}, {"MONEY", PF_MONEY},
    {"ON THE RUN", PF_ON_THE_RUN}, {"1 OF THESE", PF_ONE_OF_THESE}, {"SEE EMILY", PF_SEE_EMILY}, {"ASTRONOMY", PF_ASTRONOMY},
    {"SAUCERFUL", PF_SAUCERFUL}, {"ATOM HEART", PF_ATOM_HEART}, {"BREATHE", PF_BREATHE}, {"ECLIPSE", PF_ECLIPSE},
    {"MAROONED", PF_MAROONED}, {"HIGH HOPES", PF_HIGH_HOPES}, {"WEARING", PF_WEARING}, {"SORROW", PF_SORROW},
    {"OBSCURED", PF_OBSCURED}, {"CIRRUS MIN", PF_CIRRUS_MIN}, {"CAREFUL AX", PF_CAREFUL_AX}, {"MAIN THEME", PF_MAIN_THEME},
    {"CHILDHOOD", PF_CHILDHOOD}, {"MUDMEN", PF_MUDMEN}, {"SYSYPHUS", PF_SYSYPHUS}, {"MOONHEAD", PF_MOONHEAD},
    {"FREE FOUR", PF_FREE_FOUR}, {"PIGS", PF_PIGS}, {"BRICK PT 2", PF_BRICK_PT_2}, {"YOUNG LUST", PF_YOUNG_LUST},
    {"HEY YOU", PF_HEY_YOU}, {"THE TRIAL", PF_THE_TRIAL}, {"MOTHER", PF_MOTHER}, {"VERA", PF_VERA},
    {"SIGNS LIFE", PF_SIGNS_LIFE}, {"TERMINAL F", PF_TERMINAL_F}, {"CLUSTER 1", PF_CLUSTER_1}, {"ALLONS-Y", PF_ALLONS_Y},
    {"TALKIN HAW", PF_TALKIN_HAW}, {"AUTUMN 68", PF_AUTUMN_68}, {"QUICKSILVR", PF_QUICKSILVR}, {"BIKE", PF_BIKE},
    {"KIT TIME", PF_KIT_TIME}, {"KIT SPEAK", PF_KIT_SPEAK}, {"KIT NUMB", PF_KIT_NUMB}, {"KIT SHINE", PF_KIT_SHINE},
    {"KIT ONE", PF_KIT_ONE}, {"ROTOTOMS", PF_ROTOTOMS}, {"HEARTBEAT", PF_HEARTBEAT}, {"NUMB BIG", PF_NUMB_BIG},
    {"BRUSHES", PF_BRUSHES}, {"ONE HEAVY", PF_ONE_HEAVY},
};
