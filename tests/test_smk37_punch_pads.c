/* SPDX-License-Identifier: GPL-3.0-only */
#include <assert.h>
#include "smk37_punch_pads.h"

int main(void)
{
    smk_punch_pads_t s = {0};
    assert(smk_punch_pads_update(&s, 1u, 1u, 1) == 1); /* loop */
    assert(smk_punch_pads_update(&s, 0x10u, 0x11u, 1) == 1); /* same effect */
    assert(smk_punch_pads_update(&s, 2u, 0x13u, 1) == 1); /* other effect ignored */
    assert(smk_punch_pads_update(&s, 0u, 0x12u, 1) == 1);
    assert(smk_punch_pads_update(&s, 0u, 2u, 1) == 0); /* ignored pad cannot start later */
    assert(smk_punch_pads_update(&s, 4u, 4u, 1) == 3);
    assert(smk_punch_pads_update(&s, 0u, 4u, 0) == 0); /* leaving performance */
    assert(smk_punch_pads_update(&s, 0u, 4u, 1) == 0); /* held across return */
    assert(smk_punch_pads_update(&s, 8u, 8u, 1) == 4);
    assert(smk_punch_pads_update(&s, 0u, 0u, 1) == 0);

    /* Mode = the pad's rank among the pads of its effect in reading order (pad 0 top-left, 0..7 top row):
     * pad / 4. Each effect's four pads are columns e, e+4, e+8, e+12. */
    for (unsigned pad = 0; pad < 16; ++pad) {
        smk_punch_pads_t t = {0};
        uint16_t bit = (uint16_t)(1u << pad);
        assert(smk_punch_pads_update(&t, bit, bit, 1) == pad % 4u + 1u);
        assert(smk_punch_pads_mode(&t) == pad / 4u && smk_punch_pad_mode(pad) == pad / 4u);
        assert(smk_punch_pads_update(&t, 0u, 0u, 1) == 0 && smk_punch_pads_mode(&t) == 0);
    }
    {   /* slide: the newest pad rules, a release falls back; other effects are ignored */
        smk_punch_pads_t t = {0};
        assert(smk_punch_pads_update(&t, 1u << 2, 1u << 2, 1) == 3 && smk_punch_pads_mode(&t) == 0);         /* FILTER LP */
        assert(smk_punch_pads_update(&t, 1u << 10, (1u << 2) | (1u << 10), 1) == 3 && smk_punch_pads_mode(&t) == 2);
        assert(smk_punch_pads_update(&t, 1u << 6, (1u << 2) | (1u << 10) | (1u << 6), 1) == 3 && smk_punch_pads_mode(&t) == 1);
        assert(smk_punch_pads_update(&t, 1u << 3, (1u << 2) | (1u << 10) | (1u << 6) | (1u << 3), 1) == 3 && smk_punch_pads_mode(&t) == 1);
        assert(smk_punch_pads_update(&t, 0u, (1u << 2) | (1u << 10) | (1u << 3), 1) == 3 && smk_punch_pads_mode(&t) == 2);   /* 6 up */
        assert(smk_punch_pads_update(&t, 0u, (1u << 2) | (1u << 3), 1) == 3 && smk_punch_pads_mode(&t) == 0);              /* 10 up: pad 2 */
        assert(smk_punch_pads_update(&t, 0u, 1u << 3, 1) == 0);                          /* last FILTER pad up: stops */
        assert(smk_punch_pads_mode(&t) == 0 && t.n == 0);
    }
    {   /* pressing the same held pad again moves it to the newest */
        smk_punch_pads_t t = {0};
        assert(smk_punch_pads_update(&t, 1u << 0, 1u << 0, 1) == 1);
        assert(smk_punch_pads_update(&t, 1u << 8, 0x101u, 1) == 1 && smk_punch_pads_mode(&t) == 2);
        assert(smk_punch_pads_update(&t, 1u << 0, 0x101u, 1) == 1 && smk_punch_pads_mode(&t) == 0 && t.n == 2);
        assert(smk_punch_pads_update(&t, 0u, 0u, 0) == 0 && t.n == 0);
    }
}
