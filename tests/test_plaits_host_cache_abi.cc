/* Link-probe both ends of the actual Plaits state/voice ABI guard. */
#include "../firmware/plaits/plaits_c_api.h"
static_assert(PLAITS_STATE_BYTES >= 23560u + 16u * FM1_PLAITS_VOICE_LEVEL_CACHE +
              16u * FM1_PLAITS_VOICE_DECAY_CACHE, "host state capacity");
extern "C" void host_cache_abi_probe(void) { PLAITS_STATE_ABI_GUARD(); }
int main(void) { host_cache_abi_probe(); return 0; }
