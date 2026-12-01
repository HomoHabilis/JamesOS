/* SPDX-License-Identifier: GPL-3.0-only */
#pragma once
#include <stdint.h>

/* Four effects repeat across each row (pad 0 is top-left, 0..7 the top row, 8..15 the bottom row).
 * The four pads of an effect are its four modes, slow to fast in reading order: mode = pad / 4.
 * The mode follows the most recently struck pad still held. Only pads struck in this mode count;
 * holding a pad across a screen change cannot start an unintended effect. */
typedef struct { uint16_t held; uint8_t active; uint8_t n; uint8_t order[16]; } smk_punch_pads_t;
static inline uint8_t smk_punch_pad_mode(unsigned pad) { return (uint8_t)(pad / 4u); }
/* Mode of the newest held pad of the running effect (0 when none). */
static inline uint8_t smk_punch_pads_mode(const smk_punch_pads_t *s)
{
    return s->n ? smk_punch_pad_mode(s->order[s->n - 1u]) : 0u;
}
/* The newest held pad of the running effect, or -1. */
static inline int smk_punch_pads_live_pad(const smk_punch_pads_t *s)
{
    return s->n ? (int)s->order[s->n - 1u] : -1;
}
static inline uint8_t smk_punch_pads_update(smk_punch_pads_t *s, uint16_t pressed,
                                             uint16_t down, int enabled)
{
    if (!enabled) { s->held = 0; s->active = 0; s->n = 0; return 0; }
    s->held &= down;
    {   /* forget the pads that were let go */
        unsigned i, o = 0;
        for (i = 0; i < s->n; ++i) if (s->held & (1u << s->order[i])) s->order[o++] = s->order[i];
        s->n = (uint8_t)o;
    }
    if (s->active && !(s->held & (0x1111u << (s->active - 1u)))) s->active = 0;
    for (unsigned pad = 0; pad < 16; ++pad) {
        uint16_t bit = (uint16_t)(1u << pad);
        unsigned effect = pad % 4u + 1u;
        if (!(pressed & bit)) continue;
        if (!s->active) s->active = (uint8_t)effect;
        if (s->active == effect && (down & bit)) {
            unsigned i, o = 0;
            s->held |= bit;
            for (i = 0; i < s->n; ++i) if (s->order[i] != pad) s->order[o++] = s->order[i];
            s->order[o++] = (uint8_t)pad; s->n = (uint8_t)o;
        }
    }
    if (!s->held) { s->active = 0; s->n = 0; }
    return s->active;
}
