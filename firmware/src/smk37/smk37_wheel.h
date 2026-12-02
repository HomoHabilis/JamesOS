/* SPDX-License-Identifier: GPL-3.0-only */
#ifndef SMK37_WHEEL_H
#define SMK37_WHEEL_H
#include <stdint.h>
/* The SMK-37 mod wheel's targets: pure math (host-tested by tests/test_smk_home_page.c). w is the wheel,
 * 0..127. The wheel never writes a stored setting: each consumer applies these to its own copy. */
enum { SMK_WHEEL_FILTER, SMK_WHEEL_HEAT, SMK_WHEEL_TIMBRE, SMK_WHEEL_HARMONICS, SMK_WHEEL_MORPH,
       SMK_WHEEL_OSC_MIX, SMK_WHEEL_LFO1_RATE, SMK_WHEEL_LFO2_RATE, SMK_WHEEL_TARGETS };
/* The wheel's target names, in order, as the WHEEL knob shows them. */
static const char *const smk_wheel_name[SMK_WHEEL_TARGETS] = {
    "FILTER", "HEAT", "TIMBRE", "HARMONICS", "MORPH", "OSC MIX", "LFO 1 RATE", "LFO 2 RATE"};

/* A 0..127 value pushed towards 127 by the wheel (the old timbre push). */
static inline uint32_t smk_wheel_toward_max(uint32_t v, uint32_t w)
{
    if (v > 127u) v = 127u;
    if (w > 127u) w = 127u;
    return v + ((127u - v) * w + 63u) / 127u;
}
/* The global filter (0..62 low-pass, 63/64 bypass, 65..127 high-pass): the wheel sweeps it from the stored
 * setting down towards a closed low-pass (0). w = 0 changes nothing. */
static inline uint32_t smk_wheel_filter(uint32_t f, uint32_t w)
{
    if (f > 127u) f = 127u;
    if (w > 127u) w = 127u;
    return f - (f * w + 63u) / 127u;
}
/* An LFO's rate knob (0..127) pushed towards 127, in the modulation's Q8 knob units. */
static inline int32_t smk_wheel_lfo_rate_q8(uint32_t rate, uint32_t w)
{
    if (rate > 127u) rate = 127u;
    if (w > 127u) w = 127u;
    return (int32_t)(((127u - rate) * w * 256u + 63u) / 127u);
}
#endif
