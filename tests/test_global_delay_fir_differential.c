/* Compare the exact adaptive 32/64-bit input FIR against always-wide over
 * full global jobs, output, line memory and the complete persistent state. */
#define DINGHY_HOST 1
#define BR_FX_GLOBAL_DELAY 1
#define main host_unused_main
#include "../firmware/src/dinghy.c"
#undef main
#include <stdint.h>
#include <stdio.h>

static uint64_t digest = UINT64_C(1469598103934665603);
static uint32_t rng = 0x12345678u;
static uint32_t random32(void) { rng = rng * 1664525u + 1013904223u; return rng; }
static void byte(uint8_t x) { digest ^= x; digest *= UINT64_C(1099511628211); }
static void bytes(const void *p, size_t n) { const uint8_t *b = p; while (n--) byte(*b++); }
int main(void) {
    static const uint32_t lengths[] = {1u, 7u, 16u, 63u, 128u, 255u, BR_BLOCK};
    br_app_init(); br_fx_init();
    br_gd_controls.delay_amount = 127u; br_gd_controls.delay_time = 64u;
    for (uint32_t b = 0u; b < 90u; ++b) {
        uint32_t n = lengths[b % (sizeof lengths / sizeof lengths[0])];
        ++br_fx_block_seq; br_gr_cur = b & 1u; br_gd_run = 1u;
        br_gd_block_cursor = (b * 79u) % (2u * BR_BLOCK);
        for (uint32_t i = 0u; i < n; ++i) {
            uint32_t at = (br_gd_block_cursor + BR_BLOCK + i) % (2u * BR_BLOCK);
            int32_t a = (int32_t)(random32() % 120001u) - 60000;
            int32_t c = (int32_t)(random32() % 120001u) - 60000;
            if (b % 9u == 2u) { a *= 200; c *= 200; }
            if (b % 9u == 3u) { a = 0; c = 0; }
            br_gd_send[0][at] = a; br_gd_send[1][at] = c;
        }
        br_gd_controls.delay_engine = b / 30u;
        br_gd_controls.delay_width_q15 = (b / 15u) & 1u ? 16384u : 0u;
        br_gd_job(n);
        bytes(br_gr_send[br_gr_cur ^ 1u][BR_GR_WET_L_ROW], n * sizeof(int32_t));
        bytes(br_gr_send[br_gr_cur ^ 1u][BR_GR_WET_R_ROW], n * sizeof(int32_t));
        bytes(&br_gd_state, sizeof br_gd_state);
        bytes(br_delay_line[0], sizeof br_delay_line[0]);
    }
    printf("%016llx\n", (unsigned long long)digest);
    return 0;
}
