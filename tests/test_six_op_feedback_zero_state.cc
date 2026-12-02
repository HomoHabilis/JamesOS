/* SPDX-License-Identifier: GPL-3.0-only
 * Differential fixture for the actual Algorithms<6> renderer schedule.
 * Persist operators, feedback and scratch between calls. Record audible
 * buffer 0, every operator's phase/amplitude, feedback and RNG after each
 * call. Scratch is deliberately not serialized: later calls reuse it, so a
 * scratch value that is actually read can affect a subsequent comparison.
 */
#include <cstdint>
#include <cstdio>
#include <cstring>
#include "plaits/dsp/fm/algorithms.h"
#include "plaits/wavetable_pack.h"
#include "stmlib/utils/random.h"

namespace {
uint32_t next(uint32_t& x) { x = x * 1664525u + 1013904223u; return x; }
float value(uint32_t& x, float scale) {
  return static_cast<float>(static_cast<int32_t>(next(x) >> 16) - 32768) * scale;
}
bool emit(const void* p, size_t n) { return std::fwrite(p, 1, n, stdout) == n; }
struct Model {
  plaits::fm::Operator op[6];
  float feedback[2];
  float scratch[192];
};
}

int main() {
#if FM1_PLAITS_PACK_WAVES
  if (!fm1_plaits_waves_init(nullptr)) return 2;
#endif
  using namespace plaits::fm;
  static Algorithms<6> algorithms;
  algorithms.Init();
  plaits_stmlib::Random::Seed(0x7531bdf0u);
  uint32_t random = 0x66f1a228u;
#if FM1_SIX_OP_FEEDBACK_ZERO_DISPATCH
  uint32_t fast_hits = 0u;
#endif
  const size_t lengths[] = {24,24,1,1,7,12,24,16,2,23};
  for (int algorithm = 0; algorithm < 32; ++algorithm) {
    for (int fb = 0; fb < 8; ++fb) {
      Model voices[2] = {};
      for (unsigned v = 0; v < 2; ++v) {
        for (int i = 0; i < 6; ++i) {
          voices[v].op[i].phase = next(random);
          voices[v].op[i].amplitude = static_cast<float>(next(random) & 65535u) / 65536.0f;
        }
        voices[v].feedback[0] = value(random, 1.0f / 32768.0f);
        voices[v].feedback[1] = value(random, 1.0f / 32768.0f);
        for (float& x : voices[v].scratch) x = value(random, 1.0f / 65536.0f);
      }
      for (unsigned block = 0; block < 100; ++block) {
        Model& voice = voices[block & 1u];
        // Switch algorithms without clearing scratch, then return to the
        // primary algorithm, to expose stale scratch read across transitions.
        const int current = ((block / 2) % 17u == 16u) ? (algorithm + 1) % 32 : algorithm;
        const size_t n = lengths[(block / 2 + algorithm) % (sizeof(lengths) / sizeof(lengths[0]))];
        const uint32_t metadata[] = {static_cast<uint32_t>(algorithm),
            static_cast<uint32_t>(current), static_cast<uint32_t>(fb),
            block, static_cast<uint32_t>(n)};
        float f[6], a[6];
        for (int i = 0; i < 6; ++i) {
          f[i] = static_cast<float>(next(random) & 65535u) / 100000.0f;
          a[i] = static_cast<float>(next(random) & 65535u) / 16384.0f;
        }
        // Same alias relationship as fm::Voice::Render(temp, size).
        float* buffers[4] = {voice.scratch, voice.scratch + n,
                             voice.scratch + 2 * n, voice.scratch + 2 * n};
        for (size_t i = 0; i < n; ++i) {
          buffers[0][i] = value(random, 1.0f / 32768.0f);
          buffers[1][i] = 0.0f;
        }
        for (int op = 0; op < 6;) {
          const Algorithms<6>::RenderCall& call = algorithms.render_call(current, op);
          if (!call.render_fn || call.n <= 0 || op + call.n > 6) return 3;
#if FM1_SIX_OP_FEEDBACK_ZERO_DISPATCH
          if (fb == 0 && call.n == 1 && call.render_fn == &RenderOperators<1, 0, false> &&
              TryRenderFeedbackZero(&voice.op[op], f + op, a + op, voice.feedback,
                                    buffers[call.output_index], n)) ++fast_hits;
          else
#endif
          call.render_fn(&voice.op[op], f + op, a + op, voice.feedback, fb,
                         buffers[call.input_index], buffers[call.output_index], n);
          op += call.n;
        }
        if (!emit(metadata, sizeof metadata) || !emit(buffers[0], n * sizeof(float))) return 4;
        for (const Model& m : voices) {
          for (const Operator& op : m.op) {
            if (!emit(&op.phase, sizeof op.phase) || !emit(&op.amplitude, sizeof op.amplitude)) return 4;
          }
          if (!emit(m.feedback, sizeof m.feedback)) return 4;
        }
        const uint32_t rng = plaits_stmlib::Random::state();
        if (!emit(&rng, sizeof rng)) return 4;
      }
    }
  }
#if FM1_SIX_OP_FEEDBACK_ZERO_DISPATCH
  if (!fast_hits) return 5;
  std::fprintf(stderr, "feedback-zero single-operator dispatches: %u\n", fast_hits);
#endif
  return 0;
}
