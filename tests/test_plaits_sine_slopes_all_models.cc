/* SPDX-License-Identifier: GPL-3.0-only
 * Binary-output fixture for run_six_op_shared_postprocess.py. Both channels
 * and global RNG state are recorded across FM and non-FM model transitions. */
#include <cstdint>
#include <cstdio>
#include <cstring>
#include "plaits/dsp/voice.h"
#include "plaits/wavetable_pack.h"
#include "stmlib/utils/buffer_allocator.h"
#include "stmlib/utils/random.h"

int main() {
#if FM1_PLAITS_PACK_WAVES
  if (!fm1_plaits_waves_init(nullptr)) return 2;
#endif
  alignas(8) static uint8_t scratch[32768] = {};
  static plaits::Voice voice;
  plaits_stmlib::BufferAllocator allocator(scratch, sizeof scratch);
  plaits_stmlib::Random::Seed(0x137cae51u);
  voice.Init(&allocator);
  plaits::Patch p = {};
  p.note = 60.0f;
  p.decay = 0.5f;
  p.lpg_colour = 0.5f;
  plaits::Modulations m = {};
  m.trigger_patched = true;
  m.level_patched = true;
  m.level = 0.8f;
  // Precede and follow FM with engines that have different channel histories.
  const int models[] = {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13,
                        14, 15, 16, 17, 18, 19, 20, 21, 22, 23, 3, 0};
  // Include runs of equal sizes and levels to exercise cache hits, plus
  // changes that force misses. Both signs of zero are intentional.
  const size_t sizes[] = {12, 12, 12, 12, 1, 1, 5, 11, 6, 12, 3, 9};
  for (unsigned run = 0; run < sizeof(models) / sizeof(models[0]); ++run) {
    p.engine = models[run];
    for (unsigned b = 0; b < 160; ++b) {
      p.harmonics = float((b / 11 + run * 3) % 32) / 31.0f;
      p.timbre = float((b * 11 + run) % 128) / 127.0f;
      p.morph = float((b * 7 + run) % 128) / 127.0f;
      p.note = 40.0f + float((b / 13 + run) % 36);
      m.trigger = b % 31 < 15 ? 1.0f : 0.0f;
      switch ((b / 9) % 6) {
        case 0: m.level = 0.0f; break;
        case 1: m.level = -0.0f; break;
        default: m.level = 0.3f + 0.7f * float((b / 9 + run) % 17) / 16.0f; break;
      }
      p.decay = float((b / 23 + run) % 17) / 16.0f;
      const size_t n = sizes[(b + run) % (sizeof(sizes) / sizeof(sizes[0]))];
      plaits::Voice::Frame frames[12] = {};
      voice.Render(p, m, frames, n);
      if (std::fwrite(frames, sizeof(frames[0]), n, stdout) != n) return 1;
      const uint32_t rng = plaits_stmlib::Random::state();
      if (std::fwrite(&rng, sizeof rng, 1, stdout) != 1) return 1;
    }
  }
  return 0;
}
