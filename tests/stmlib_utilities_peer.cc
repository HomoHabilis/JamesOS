#include "stmlib/utils/crc32.h"
#include "stmlib/utils/murmurhash3.h"

uint32_t crc_from_other_translation_unit(const void* bytes, size_t length) {
  return crc32(0, bytes, length);
}
