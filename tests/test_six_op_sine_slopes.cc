/* Exact boot-table + SinePM differential, all segment indices and random phases. */
#include <cassert>
#include <cstdint>
#include <cstring>
#include "plaits/dsp/oscillator/sine_oscillator.h"
#include "plaits/wavetable_pack.h"
static uint32_t bits(float f) { uint32_t w; std::memcpy(&w, &f, 4); return w; }
static uint32_t rng(uint32_t& x) { x = x * 1664525u + 1013904223u; return x; }
static void check(uint32_t phase, float modulation, bool barrier) {
  plaits::fm1_sine_slopes_test_enabled = 0u;
  float old = plaits::SinePM(phase, modulation, barrier);
  plaits::fm1_sine_slopes_test_enabled = 1u;
  float slope = plaits::SinePM(phase, modulation, barrier);
  assert(bits(old) == bits(slope));
}
int main() {
  uint32_t crc;
  assert(fm1_plaits_waves_init(&crc) && crc == 0x8e3e64cbu);
  for (uint32_t i = 0; i < 512u; ++i) {
    const float expected = plaits::lut_sine[i+1u] - plaits::lut_sine[i];
    assert(bits(expected) == bits(plaits::fm1_sine_slopes[i]));
  }
  const uint32_t fraction[] = {0u,1u,2u,0x12345u,0x3fffffu,0x400000u,0x7ffffeu,0x7fffffu};
  const float modulation[] = {0.0f,-0.0f,.125f,-.125f,1.0f,-1.0f,31.0f,-31.0f};
  for (uint32_t i = 0; i < 512u; ++i) for (uint32_t f : fraction)
    for (float m : modulation) { check((i << 23) | f, m, false); check((i << 23) | f, m, true); }
  uint32_t x = 0x997ab321u;
  for (unsigned i = 0; i < 1000000u; ++i) {
    const uint32_t phase = rng(x);
    const float m = float(int32_t(rng(x) % 62001u) - 31000) * (1.0f / 1000.0f);
    check(phase, m, (i & 1u) != 0u);
  }
  return 0;
}
