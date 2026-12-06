/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Rodrigo Albano
 * Rick Wright - a sound stored by 0.2 .. 0.7 into 0.8's form. Those versions kept the fork's layout (67 values of
 * 0 .. 127, the name behind them, 80 bytes - the size is the same); every new value is looked up from one old value
 * in the tables tools/rw_migrate.py wrote (it says how each was found). Used once per stored sound, at the first
 * start after the update. */
#include "rw_migrate.h"

static uint8_t mg_look(uint32_t tab, uint32_t v)
{
    uint32_t n = MG_AT[tab].n;
    return MG_TAB[MG_AT[tab].at + (v < n ? v : n - 1u)];
}

static void sound_from_old(sound_t *s)          /* in place */
{
    uint8_t o[MG_OLD_BYTES];
    uint32_t i, eng;
    for (i = 0; i < MG_OLD_BYTES; i++) o[i] = s->v[i];
    eng = o[MG_OLD_ENGINE] < NENGINE ? o[MG_OLD_ENGINE] : 0u;
    for (i = 0; i < NSP; i++) {
        const mg_row_t *r = &MG_ROW[i];
        if (r->how == MG_FIXED) s->v[i] = r->from;
        else if (r->how == MG_ENGINE) s->v[i] = mg_look(MG_ENG[eng][i - SP_E1], o[MG_OLD_X1 + i - SP_E1]);
        else s->v[i] = mg_look(r->how, o[r->from]);
    }
    if (eng == EG_DRUMS) s->v[SP_PUSH] = mg_look(MG_DRUMS_PUSH, o[MG_OLD_DRIVE]);
    for (i = 0; i < SOUND_NAME; i++) s->v[NSP + i] = o[MG_OLD_NAME + i];
    for (i = NSP + SOUND_NAME; i < SOUND_BYTES; i++) s->v[i] = 0;
}
