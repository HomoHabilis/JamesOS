/* SPDX-License-Identifier: GPL-3.0-only
 * Binary differential for SquareNoise and the complete HiHat engine. */
#include <cstdint>
#include <cassert>
#include <cstdio>
#include <cstring>
#include "plaits/dsp/engine/hi_hat_engine.h"
#include "plaits/wavetable_pack.h"
#include "stmlib/utils/buffer_allocator.h"
#include "stmlib/utils/random.h"

static uint32_t random_bits = 0x1975acdeu;
static uint32_t next() { random_bits ^= random_bits << 13; random_bits ^= random_bits >> 17; random_bits ^= random_bits << 5; return random_bits; }
static bool emit(const void *p, size_t n) { return std::fwrite(p, 1, n, stdout) == n; }

int main() {
#if FM1_PLAITS_PACK_WAVES
  if (!fm1_plaits_waves_init(nullptr)) return 2;
#endif
  static plaits::SquareNoise square;
  static plaits::HiHatEngine engine;
  alignas(8) static uint8_t scratch[16384];
  static const uint32_t expected[7] = {0xbf800000u, 0xbf2b851eu, 0xbeae147au,
      0xbc23d700u, 0x3ea3d70cu, 0x3f266668u, 0x3f7ae148u};
  uint32_t seen = 0u;
  square.Init();
  for (unsigned block = 0; block < 6000; ++block) {
    const size_t n = 1u + next() % 24u;
    const float f0 = static_cast<float>(next() % 70000u) / 100000.0f;
    float out[24] = {};
    square.Render(f0, nullptr, nullptr, out, n);
    for (size_t i = 0; i < n; ++i) {
      uint32_t bits;
      std::memcpy(&bits, &out[i], sizeof bits);
      for (unsigned j = 0; j < 7; ++j) if (bits == expected[j]) seen |= 1u << j;
    }
    if (!emit(out, n * sizeof(float)) || !emit(&square, sizeof square)) return 3;
    if (block % 997u == 0u) square.Init();
  }
  assert(seen == 127u);
  for (unsigned scenario = 0; scenario < 128; ++scenario) {
    std::memset(scratch, 0, sizeof scratch);
    plaits_stmlib::BufferAllocator allocator(scratch, sizeof scratch);
    engine.Init(&allocator);
    plaits_stmlib::Random::Seed(0x86423019u + scenario);
    for (unsigned block = 0; block < 100; ++block) {
      plaits::EngineParameters p = {};
      p.note = static_cast<float>(20u + (next() % 100u)) + static_cast<float>(next() % 128u) / 128.0f;
      p.timbre = static_cast<float>(next() % 128u) / 127.0f;
      p.morph = static_cast<float>(next() % 128u) / 127.0f;
      p.harmonics = static_cast<float>(next() % 128u) / 127.0f;
      p.accent = static_cast<float>(next() % 128u) / 127.0f;
      p.trigger = block % 17u == 0u ? plaits::TRIGGER_RISING_EDGE : plaits::TRIGGER_LOW;
      const size_t n = 1u + next() % 24u;
      float out[24] = {}, aux[24] = {};
      bool env = true;
      engine.Render(p, out, aux, n, &env);
      // Canonicalize the vtable and allocated scratch pointer. The engine's
      // remaining bytes (including both noise/filter/envelope states) and the
      // scratch contents are compared after every render.
      uint8_t state[sizeof engine];
      std::memcpy(state, &engine, sizeof state);
      std::memset(state, 0, sizeof(void*));
      const uintptr_t base = reinterpret_cast<uintptr_t>(scratch);
      for (size_t i = sizeof(void*); i + sizeof(uintptr_t) <= sizeof state; ++i) {
        uintptr_t word;
        std::memcpy(&word, state + i, sizeof word);
        if (word >= base && word < base + sizeof scratch) {
          word = word - base + 1u;
          std::memcpy(state + i, &word, sizeof word);
          i += sizeof word - 1u;
        }
      }
      const uint32_t rng = plaits_stmlib::Random::state();
      if (!emit(out, n * sizeof(float)) || !emit(aux, n * sizeof(float)) ||
          !emit(state, sizeof state) || !emit(scratch, 48u * sizeof(float)) ||
          !emit(&rng, sizeof rng)) return 3;
    }
  }
  return 0;
}
