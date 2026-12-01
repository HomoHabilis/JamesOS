/* SPDX-License-Identifier: GPL-3.0-only */
#ifndef FM1_BRAIDS_WT_WAVES_PACK_H_
#define FM1_BRAIDS_WT_WAVES_PACK_H_

#include <stdint.h>

/* Decode Braids' immutable wavetable into its existing indexed symbol during
 * the pre-CPU1 resource initialization. Keep this opt-in until target memory
 * and startup timing are validated. */

#define FM1_BRAIDS_WT_WAVES_COUNT 256u
#define FM1_BRAIDS_WT_WAVE_SAMPLES 129u
#define FM1_BRAIDS_WT_WAVES_SAMPLE_COUNT 33024u
#define FM1_BRAIDS_WT_WAVES_PACKED_BYTES 27034u
#define FM1_BRAIDS_WT_WAVES_CRC32 0x97c79c9cu

#if FM1_BRAIDS_WT_WAVES_SAMPLE_COUNT != \
    FM1_BRAIDS_WT_WAVES_COUNT * FM1_BRAIDS_WT_WAVE_SAMPLES
#error "Braids wavetable dimensions do not match the packed format"
#endif

#if defined(__clang__)
#define FM1_BRAIDS_WT_WAVES_INIT_ATTR __attribute__((minsize, noinline))
#elif defined(__GNUC__)
#define FM1_BRAIDS_WT_WAVES_INIT_ATTR \
  __attribute__((optimize("Os"), noinline))
#else
#define FM1_BRAIDS_WT_WAVES_INIT_ATTR
#endif


#endif  // FM1_BRAIDS_WT_WAVES_PACK_H_
