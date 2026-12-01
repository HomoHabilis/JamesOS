/* SPDX-License-Identifier: GPL-3.0-only */
/* Pure tests of the session v21 play-settings packing (firmware/src/smk37_play_save.h). */
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "smk37_play_save.h"

int main(void)
{
    uint32_t n = 0u, w, d, c, k, t, sc, v, clamps = 0u;
    br_play_settings_t s, u, def;
    uint8_t a, b;
    /* all-zero bytes are the defaults */
    br_play_defaults(&def);
    br_play_defaults(&u); br_play_unpack(0u, 0u, &u, &clamps);
    assert(!clamps && !memcmp(&u, &def, sizeof u));
    br_play_pack(&def, &a, &b, &clamps);
    assert(!clamps && a == 0u && b == 0u);
    /* every combination round-trips, with no clamp, in the documented bits */
    for (w = 0u; w < 8u; ++w) for (d = 0u; d < 2u; ++d) for (c = 0u; c < 2u; ++c) for (k = 0u; k < 2u; ++k)
    for (t = 0u; t < 12u; ++t) for (sc = 0u; sc < 2u; ++sc) for (v = 0u; v < 25u; ++v) {
        br_play_defaults(&s); br_play_defaults(&u);
        s.wheel_target = (uint8_t)w; s.pad_drums = (uint8_t)d; s.chord_on = (uint8_t)c; s.key_enabled = (uint8_t)k;
        s.tonic = (uint8_t)t; s.scale = (uint8_t)sc; s.voicing = (int8_t)((int)v - 12);
        br_play_pack(&s, &a, &b, &clamps);
        assert(!clamps);
        assert((a & 7u) == w && ((a >> 3u) & 1u) == d && ((a >> 4u) & 1u) == c && ((a >> 5u) & 1u) == k && ((a >> 6u) & 1u) == sc);
        assert((uint32_t)(((b >> 5u) & 7u) | ((a >> 7u) << 3u)) == t);
        assert((b & 31u) <= 24u);
        br_play_unpack(a, b, &u, &clamps);
        assert(!clamps && !memcmp(&u, &s, sizeof u));
        ++n;
    }
    assert(n == 8u * 2u * 2u * 2u * 12u * 2u * 25u);
    /* the ends of the voicing range and the middle */
    s = def; s.voicing = -12; br_play_pack(&s, &a, &b, &clamps); assert((b & 31u) == 13u);
    s.voicing = 12; br_play_pack(&s, &a, &b, &clamps); assert((b & 31u) == 12u);
    s.voicing = 0; br_play_pack(&s, &a, &b, &clamps); assert(b == 0u);
    /* invalid bytes: tonic 12..15 and voicing field 25..31 go to their defaults, one clamp each */
    for (t = 12u; t < 16u; ++t) {
        clamps = 0u;
        br_play_unpack((uint8_t)((t >> 3u) << 7u), (uint8_t)((t & 7u) << 5u), &u, &clamps);
        assert(clamps == 1u && u.tonic == 0u && u.voicing == 0);
    }
    for (v = 25u; v < 32u; ++v) {
        clamps = 0u;
        br_play_unpack(0u, (uint8_t)v, &u, &clamps);
        assert(clamps == 1u && u.voicing == 0 && u.tonic == 0u);
    }
    clamps = 0u; br_play_unpack(0xffu, 0xffu, &u, &clamps);   /* both bad at once */
    assert(clamps == 2u && u.wheel_target == 7u && u.pad_drums && u.chord_on && u.key_enabled && u.scale && u.tonic == 0u && u.voicing == 0);
    /* out-of-range members when packing are defaulted and counted */
    s = def; s.wheel_target = 8u; s.tonic = 12u; s.voicing = 13;
    clamps = 0u; br_play_pack(&s, &a, &b, &clamps);
    assert(clamps == 3u && a == 0u && b == 0u);
    s = def; s.voicing = -13; clamps = 0u; br_play_pack(&s, &a, &b, &clamps); assert(clamps == 1u && b == 0u);
    br_play_pack(&s, &a, &b, NULL);   /* NULL clamps is allowed */
    /* v22 chord bytes: every valid value round-trips; an invalid one defaults and counts */
    for (w = 0u; w < 3u; ++w) for (d = 0u; d < 2u; ++d) for (c = 0u; c < 3u; ++c) {
        uint8_t bytes[3], again[3];
        br_play_defaults(&s); s.style = (uint8_t)w; s.ext_add = (uint8_t)d; s.secrets = (uint8_t)c;
        clamps = 0u; br_play_chord_pack(&s, bytes, &clamps);
        assert(!clamps && bytes[0] == w && bytes[1] == d && bytes[2] == c);
        br_play_defaults(&u); br_play_chord_unpack(bytes, &u, &clamps);
        assert(!clamps && u.style == w && u.ext_add == d && u.secrets == c);
        br_play_chord_pack(&u, again, NULL); assert(!memcmp(bytes, again, 3u));
    }
    { static const uint8_t bad[3] = {3u, 2u, 3u}; uint8_t out[3];
      clamps = 0u; br_play_chord_unpack(bad, &u, &clamps); assert(clamps == 3u && !u.style && !u.ext_add && !u.secrets);
      br_play_defaults(&s); s.style = 3u; s.ext_add = 2u; s.secrets = 9u;
      clamps = 0u; br_play_chord_pack(&s, out, &clamps); assert(clamps == 3u && !out[0] && !out[1] && !out[2]); }
    br_play_defaults(&s); assert(!s.style && !s.ext_add && !s.secrets);
    printf("smk37 play save: %u combinations round trip, invalid bytes clamp\n", (unsigned)n);
    return 0;
}
