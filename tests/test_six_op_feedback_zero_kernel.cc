/* Isolated overwrite-kernel differential, including fallback sizes/states. */
#include <cassert>
#include <cstdint>
#include <cstring>
#include <cmath>
#include <initializer_list>
#include "plaits/dsp/fm/operator.h"
#include "plaits/wavetable_pack.h"
using namespace plaits::fm;
static uint32_t next(uint32_t& x) { x = 1664525u * x + 1013904223u; return x; }
int main() {
#if FM1_PLAITS_PACK_WAVES
  if (!fm1_plaits_waves_init(nullptr)) return 2;
#endif
  uint32_t r = 0x8a231bcdu, hits = 0;
  for (unsigned trial = 0; trial < 250000u; ++trial) {
    Operator original = {next(r), float(next(r) % 4097u) / 1024.0f};
    Operator candidate = original;
    float f = float(next(r) % 65537u) / 131072.0f;
    float a = float(next(r) % 4097u) / 1024.0f;
    float fb0[2] = {float(int(next(r) % 8193u) - 4096) / 1024.0f,
                    float(int(next(r) % 8193u) - 4096) / 1024.0f};
    float fb1[2]; std::memcpy(fb1, fb0, sizeof fb0);
    float out0[24] = {}, out1[24] = {};
    RenderOperators<1, 0, false>(&original, &f, &a, fb0, 0, nullptr, out0, 24);
    assert(TryRenderFeedbackZero(&candidate, &f, &a, fb1, out1, 24)); ++hits;
    assert(!std::memcmp(&original, &candidate, sizeof original));
    assert(!std::memcmp(fb0, fb1, sizeof fb0));
    assert(!std::memcmp(out0, out1, sizeof out0));
  }
  Operator op = {123u, 0.5f}, before = op; float f = .1f, a = .5f;
  float feedback[2] = {0.1f, -0.1f}, before_fb[2], out[24] = {};
  std::memcpy(before_fb, feedback, sizeof feedback);
  for (size_t n : {size_t(0), size_t(1), size_t(2), size_t(23), size_t(25)}) {
    assert(!TryRenderFeedbackZero(&op, &f, &a, feedback, out, n));
    assert(!std::memcmp(&op, &before, sizeof op));
    assert(!std::memcmp(feedback, before_fb, sizeof feedback));
  }
  for (uint32_t bits : {0x7f800000u, 0x7fc00000u, 0xff800000u, 0x40800001u}) {
    std::memcpy(&feedback[0], &bits, sizeof bits);
    assert(!TryRenderFeedbackZero(&op, &f, &a, feedback, out, 24));
  }
  /* Exercise every guarded operand with signed zero, subnormals, exact
   * boundaries, next-outside values, infinities and quiet NaNs. */
  const uint32_t patterns[] = {0x00000000u, 0x80000000u, 0x00000001u, 0x80000001u,
      0x007fffffu, 0x807fffffu, 0x3f000000u, 0x3f000001u, 0x40800000u,
      0xc0800000u, 0x40800001u, 0xc0800001u, 0x7f800000u, 0xff800000u,
      0x7fc00000u, 0xffc00000u};
  for (unsigned field = 0; field < 5u; ++field) for (uint32_t bits : patterns) {
    Operator ref = {0xdeadbeefu, 0.5f}, got = ref;
    float freq = .125f, amp = .75f, fb_ref[2] = {.25f, -.25f}, fb_got[2];
    float ref_out[24] = {}, got_out[24] = {};
    float* slot = field == 0 ? &freq : field == 1 ? &amp : field == 2 ? &ref.amplitude :
                  field == 3 ? &fb_ref[0] : &fb_ref[1];
    std::memcpy(slot, &bits, sizeof bits); got = ref;
    std::memcpy(fb_got, fb_ref, sizeof fb_ref);
    const uint32_t magnitude = bits & 0x7fffffffu;
    const bool eligible = field == 0 ? bits <= 0x3f000000u : magnitude <= 0x40800000u;
    const bool accepted = TryRenderFeedbackZero(&got, &freq, &amp, fb_got, got_out, 24);
    assert(accepted == eligible);
    if (accepted) {
      RenderOperators<1, 0, false>(&ref, &freq, &amp, fb_ref, 0, nullptr, ref_out, 24);
      assert(!std::memcmp(&ref, &got, sizeof ref));
      assert(!std::memcmp(fb_ref, fb_got, sizeof fb_ref));
      assert(!std::memcmp(ref_out, got_out, sizeof ref_out));
    } else {
      assert(!std::memcmp(&ref, &got, sizeof ref));
      assert(!std::memcmp(fb_ref, fb_got, sizeof fb_ref));
      for (float x : got_out) assert(x == 0.0f);
    }
  }
  assert(hits == 250000u);
  return 0;
}
