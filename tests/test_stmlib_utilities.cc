#include "stmlib/utils/buffer_allocator.h"
#include "stmlib/utils/stream_buffer.h"
#include "stmlib/utils/crc32.h"
#include "stmlib/utils/crc32.h"
#include "stmlib/utils/murmurhash3.h"
#include "stmlib/utils/murmurhash3.h"
#if TEST_PLAITS_MAP
#include "stmlib/algorithms/tiny_map.h"
#include "stmlib/algorithms/voice_allocator.h"
#include "stmlib/algorithms/note_stack.h"
#endif

#include <cassert>
#include <cstdint>
#include <cstring>
#include <limits>

static void allocator_overflow() {
  alignas(16) uint8_t bytes[64] = {};
  stmlib::BufferAllocator allocator(bytes, sizeof bytes);
  const size_t overflowing_count = std::numeric_limits<size_t>::max() / sizeof(uint64_t) + 1;
  assert(allocator.Allocate<uint64_t>(overflowing_count) == NULL);
  assert(allocator.free() == sizeof bytes);
}

static void allocator_alignment() {
  alignas(16) uint8_t bytes[64] = {};
  stmlib::BufferAllocator allocator(bytes + 1, 15);
  uint32_t* first = allocator.Allocate<uint32_t>();
  assert(reinterpret_cast<uint8_t*>(first) == bytes + 4);
  assert(allocator.free() == 8);
  uint64_t* second = allocator.Allocate<uint64_t>();
  assert(reinterpret_cast<uint8_t*>(second) == bytes + 8);
  assert(allocator.free() == 0);
  assert(allocator.Allocate<uint8_t>() == NULL);
  allocator.Free();
  assert(allocator.free() == 15);
  assert(allocator.Allocate<uint32_t>() == first);

  stmlib::BufferAllocator too_small(bytes + 1, 3);
  assert(too_small.Allocate<uint32_t>() == NULL);
  assert(too_small.free() == 3);
}

static void allocator_valid() {
  stmlib::BufferAllocator empty;
  assert(empty.free() == 0);
  assert(empty.Allocate<uint32_t>() == NULL);
  empty.Free();
  assert(empty.Allocate<uint8_t>() == NULL);

  alignas(16) uint8_t bytes[64] = {};
  stmlib::BufferAllocator allocator(bytes, sizeof bytes);
  assert(allocator.Allocate<float>(4) == reinterpret_cast<float*>(bytes));
  assert(allocator.Allocate<uint32_t>(4) == reinterpret_cast<uint32_t*>(bytes + 16));
  assert(allocator.free() == 32);
  assert(allocator.Allocate<uint8_t>(33) == NULL);
  assert(allocator.free() == 32);
  assert(allocator.Allocate<uint8_t>(32) == bytes + 32);
}

static void stream_bounds() {
  stmlib::StreamBuffer<8> stream;
  uint32_t value = 0x12345678u;
  stream.Write(value);
  uint8_t original[8];
  std::memcpy(original, stream.bytes(), sizeof original);
  stream.Write(&value, std::numeric_limits<size_t>::max());
  assert(stream.position() == sizeof value);
  assert(std::memcmp(original, stream.bytes(), sizeof original) == 0);

  stream.Seek(std::numeric_limits<size_t>::max());
  stream.Write(value);
  uint32_t unchanged = 42;
  stream.Read(&unchanged);
  assert(unchanged == 42);
  assert(stream.position() == std::numeric_limits<size_t>::max());
  assert(std::memcmp(original, stream.bytes(), sizeof original) == 0);
}

static void stream_valid() {
  stmlib::StreamBuffer<8> stream;
  uint32_t first = 0x12345678u, second = 0xabcdef01u, result = 0;
  stream.Write(first);
  stream.Write(second);
  assert(stream.position() == 8);
  stream.Write(first);
  assert(stream.position() == 8);
  stream.Rewind();
  stream.Read(&result);
  assert(result == first);
  stream.Read(&result);
  assert(result == second);
  result = 42;
  stream.Read(&result);
  assert(result == 42);
  stream.Clear();
  assert(stream.position() == 0);
  for (unsigned i = 0; i < 8; ++i) assert(stream.bytes()[i] == 0);
}

#if TEST_PLAITS_MAP
static void voice_capacity() {
  stmlib::VoiceAllocator<2> small;
  small.Init();
  small.set_size(255);
  assert(small.size() == 2);
  assert(small.NoteOn(60) < 2);
  assert(small.NoteOn(61) < 2);
  assert(small.NoteOn(62) < 2);

  stmlib::VoiceAllocator<200> wide;
  wide.Init();
  wide.set_size(200);
  uint8_t first = wide.NoteOn(60);
  uint8_t second = wide.NoteOn(61);
  assert(first != second);
  assert(wide.Find(60) == first && wide.Find(61) == second);
  assert(wide.NoteOff(60) == first);
  uint8_t third = wide.NoteOn(62);
  assert(third != first && third != second);

  stmlib::NoteStack<4> notes;
  notes.Init();
  notes.NoteOn(60, 100);
  notes.NoteOn(64, 100);
  assert(notes.size() == 2 && notes.most_recent_note().note == 64);
  notes.NoteOff(64);
  assert(notes.size() == 1 && notes.most_recent_note().note == 60);
}

static void map_key() {
  stmlib::TinyMap<uint16_t, uint8_t, 4> map;
  map.Init();
  map.Put(0x0123u, 7);
  map.Put(0x0023u, 9);
  assert(map.Find(0x0123u) && map.Find(0x0123u)->value == 7);
  assert(map.Find(0x0023u) && map.Find(0x0023u)->value == 9);
  map.Put(0x0123u, 11);
  assert(map.Find(0x0123u)->value == 11);
}
#endif

extern uint32_t crc_from_other_translation_unit(const void*, size_t);
static void hash_headers() {
  const char* digits = "123456789";
  assert(crc32(0, digits, 9) == 0xcbf43926u);
  assert(crc_from_other_translation_unit(digits, 9) == 0xcbf43926u);
  assert(crc32(crc32(0, digits, 4), digits + 4, 5) == 0xcbf43926u);
  alignas(8) uint8_t input[8] = {};
  alignas(8) uint8_t output[8] = {};
  std::memcpy(input + 1, "hello", 5);
  MurmurHash3_x86_32(input + 1, 5, 0, output + 1);
  uint32_t hash;
  std::memcpy(&hash, output + 1, sizeof hash);
  assert(hash == 0x248bfa47u);
}

int main(int argc, char** argv) {
  const char* which = argc > 1 ? argv[1] : "all";
#define RUN(name) if (!std::strcmp(which, "all") || !std::strcmp(which, #name)) name()
  RUN(allocator_overflow);
  RUN(allocator_alignment);
  RUN(allocator_valid);
  RUN(stream_bounds);
  RUN(stream_valid);
  RUN(hash_headers);
#if TEST_PLAITS_MAP
  RUN(map_key);
  RUN(voice_capacity);
#endif
#undef RUN
}
