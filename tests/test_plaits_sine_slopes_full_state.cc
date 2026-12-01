/* Same-address fork comparison of raw Voice state, arena, PCM and RNG for
 * every model and model switches, using host-only test selector. */
#include <cassert>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <new>
#include <sys/types.h>
#include <sys/wait.h>
#include <unistd.h>
#include "plaits/dsp/voice.h"
#include "plaits/wavetable_pack.h"
#include "stmlib/utils/buffer_allocator.h"
#include "stmlib/utils/random.h"
alignas(8) static uint8_t scratch[32768];
static plaits::Voice voice;
static plaits_stmlib::BufferAllocator allocator;
static void emit(FILE* f, const void* p, size_t n) { assert(std::fwrite(p, 1, n, f) == n); }
static void child(FILE* f, uint32_t enabled) {
  plaits::fm1_sine_slopes_test_enabled = enabled;
  for (unsigned initial = 0; initial < 24u; ++initial) {
    voice.~Voice(); std::memset(&voice, 0, sizeof voice); new (&voice) plaits::Voice;
    std::memset(scratch, 0, sizeof scratch); allocator.Init(scratch, sizeof scratch);
    plaits_stmlib::Random::Seed(0x12345678u + initial); voice.Init(&allocator);
    plaits::Patch p = {}; p.decay = .5f; p.lpg_colour = .5f;
    plaits::Modulations m = {}; m.trigger_patched = true; m.level_patched = true;
    const size_t sizes[] = {0,1,2,7,11,12,12,12};
    for (unsigned block = 0; block < 96u; ++block) {
      p.engine = block >= 32u && block < 48u ? (initial + 3u) % 24u : initial;
      p.note = 40.0f + float((block / 8u + initial) % 48u);
      p.harmonics = float((block / 9u + initial) % 32u) / 31.0f;
      p.timbre = float((block * 11u + initial) % 128u) / 127.0f;
      p.morph = float((block * 7u + initial) % 128u) / 127.0f;
      m.trigger = block % 17u < 9u ? 1.0f : 0.0f; m.level = .7f;
      const size_t n = sizes[(block + initial) % (sizeof sizes / sizeof sizes[0])];
      plaits::Voice::Frame frames[12] = {};
      if (n) voice.Render(p, m, frames, n);
      const uint32_t random = plaits_stmlib::Random::state();
      emit(f, frames, n * sizeof frames[0]); emit(f, &voice, sizeof voice);
      emit(f, scratch, sizeof scratch); emit(f, &random, sizeof random);
    }
  }
  assert(!std::fflush(f)); _exit(0);
}
static void launch(FILE* f, uint32_t enabled) {
  int status; pid_t p = fork(); assert(p >= 0);
  if (!p) child(f, enabled);
  assert(waitpid(p, &status, 0) == p && WIFEXITED(status) && !WEXITSTATUS(status));
}
int main() {
  uint32_t crc; assert(fm1_plaits_waves_init(&crc) && crc == 0x8e3e64cbu);
  FILE* a = std::tmpfile(); FILE* b = std::tmpfile(); assert(a && b);
  launch(a, 0u); launch(b, 1u); std::rewind(a); std::rewind(b);
  uint8_t x[4096], y[4096];
  for (;;) { size_t n = std::fread(x, 1, sizeof x, a), m = std::fread(y, 1, sizeof y, b);
    assert(n == m && !std::memcmp(x, y, n)); if (!n) break; }
  assert(!std::ferror(a) && !std::ferror(b)); std::fclose(a); std::fclose(b); return 0;
}
