/* Compare with BR_FX_GR_FIXED_ROWS=0 and 1 using run_gr_fixed_rows.py.
 * Exercise all present-row masks, in-place first-row alias, varied lengths,
 * abrupt send changes and a decaying shared-reverb tail. */
#define DINGHY_HOST 1
#define main host_unused_main
#include "../firmware/src/dinghy.c"
#undef main
#include <stdio.h>
#include <stdint.h>

static uint64_t hash = UINT64_C(1469598103934665603);
static void hash_word(uint32_t value) {
    for (unsigned j = 0; j < 4; ++j) {
        hash ^= (value >> (8u * j)) & 255u;
        hash *= UINT64_C(1099511628211);
    }
}
int main(void) {
    static const unsigned lengths[] = {0, 1, 2, 3, 16, 63, 64, 127, 255, BR_BLOCK};
    const rv2_overrides_t derived = {RV2_DERIVE, RV2_DERIVE, RV2_DERIVE, RV2_DERIVE, RV2_DERIVE};
    rv2_coeffs_t coeff;
    uint32_t rng = 1u;
    br_app_init();
    rv2_init(&br_gr_rv, br_gr_pool16, br_gr_pool32);
    rv2_design(RV2_ROOM, 88u, 88u, &derived, &coeff);
    rv2_apply(&br_gr_rv, &coeff);
    br_gr_cur = 0u;
    br_gr_duck = 0u;
    /* Carry the same reverb state between cases, including zero-input tails. */
    for (unsigned pass = 0; pass < 4; ++pass) {
        for (unsigned mask = 0; mask < 16; ++mask) {
            for (unsigned z = 0; z < sizeof lengths / sizeof lengths[0]; ++z) {
                unsigned n = lengths[z];
                for (unsigned p = 0; p < BR_PARTS; ++p) {
                    br_gr_have[1][p] = (mask >> p) & 1u;
                    for (unsigned i = 0; i < BR_BLOCK; ++i) {
                        rng = rng * 1664525u + 1013904223u;
                        /* Contract-valid full-range sends on pass 0; other
                         * passes provide loud, moderate, and silent inputs. */
                        int32_t sample = (int32_t)(rng % 32000001u) - 16000000;
                        br_gr_send[1][p][i] = pass == 3 ? 0 : sample / (int32_t)(pass + 1u);
                    }
                }
                br_gr_block(n);
                for (unsigned p = 0; p < BR_PARTS; ++p)
                    for (unsigned i = 0; i < BR_BLOCK; ++i)
                        hash_word((uint32_t)br_gr_send[1][p][i]);
                /* Pool contents catch differences in hidden reverb state. */
                for (unsigned i = 0; i < RV2_POOL16_LEN; ++i) hash_word((uint16_t)br_gr_pool16[i]);
                for (unsigned i = 0; i < RV2_POOL32_LEN; ++i) hash_word((uint32_t)br_gr_pool32[i]);
            }
        }
    }
    printf("%016llx\n", (unsigned long long)hash);
    return 0;
}
