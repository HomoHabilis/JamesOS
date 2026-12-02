/* Differential exercise of the actual streamed master worker with a fully
 * published producer and bounded simulated frontiers. */
#define DINGHY_HOST 1
#define BR_FX_STREAM_COALESCE_TEST 1
#define BR_FX_MASTER_CENTER_WOW_XIP_TEST 1
#define main host_unused_main
#include "../firmware/src/dinghy.c"
#undef main
#include <assert.h>
#include <stdio.h>
#if BR_FX_MASTER_CENTER_WOW_XIP && !BR_MASTER_CENTER_WOW_XIP_ACTIVE
#error "stream candidate must activate the centered WOW specialization"
#endif

static uint32_t rng = 0x924d7521u;
static uint32_t rnd(void) { rng ^= rng << 13; rng ^= rng >> 17; rng ^= rng << 5; return rng; }
static uint64_t hash_bytes(uint64_t h, const void *data, size_t n) {
    const unsigned char *p = data;
    for (size_t i = 0; i < n; ++i) { h ^= p[i]; h *= 1099511628211ull; }
    return h;
}
int main(void) {
    static const uint32_t sizes[] = {1u, 16u, 31u, 64u, 127u, 256u};
    int32_t audio[BR_BLOCK * 2u];
    br_app_init(); fm1_ms = 1000u;
    for (uint32_t b = 0u; b < 300u; ++b) {
        uint32_t n = sizes[b % (sizeof sizes / sizeof sizes[0])];
        uint32_t mode = (b / 6u) % 5u;
        ++br_master.revision;
        br_master.fx.filter = mode == 2u ? 40u : mode == 3u ? 90u : 64u;
        br_master.fx.resonance = mode == 3u ? 70u : 0u;
        br_master.fx.heat_type = mode == 4u ? BR_HEAT_BIT : BR_HEAT_WOW;
        br_master.fx.heat_amount = mode == 4u ? 22u : 22u + (b % 60u);
        br_master.fx.env_depth = 0;
        ++br_master.revision;
        memset(&br_gf, 0, sizeof br_gf);
        br_master_fx_init();
        /* mode 1 is an insufficient WOW tail, so it must retain 16 slices. */
        br_master_state.wow_tail = mode == 1u ? 1u : BR_BLOCK;
        br_master_state.wow_valid_samples = 256u;
        for (uint32_t ch = 0u; ch < 2u; ++ch)
            for (uint32_t i = 0u; i < 256u; ++i)
                br_master_wow_line[ch][i] = (int32_t)(rnd() % 60001u) - 30000;
        for (uint32_t i = 0u; i < n * 2u; ++i)
            audio[i] = (mode == 1u || b % 9u == 0u) ? 0 : (int32_t)(rnd() % 60001u) - 30000;
        br_gr_run = 0u;
        memset(&br_fx_finish_stream_job, 0, sizeof br_fx_finish_stream_job);
        br_fx_finish_stream_job.out = audio; br_fx_finish_stream_job.n = n;
        BR_FX_STREAM_PUBLISH_PRODUCED(&br_fx_finish_stream_job, n);
#if BR_FX_STREAM_COALESCE_READY
        /* Test full availability and progressively capped frontiers. */
        br_fx_coalesce_test_cap = b % 3u == 0u ? 16u : b % 3u == 1u ? 32u : 0u;
        uint32_t before = br_fx_coalesce_test_hits;
#endif
        assert(br_fx_worker_track_batch(&br_fx_finish_stream_job));
#if BR_FX_STREAM_COALESCE_READY
        if (mode != 0u || n <= 16u || br_fx_coalesce_test_cap == 16u)
            assert(br_fx_coalesce_test_hits == before);
#endif
        uint64_t h = UINT64_C(1469598103934665603);
        h = hash_bytes(h, audio, n * 2u * sizeof *audio);
        h = hash_bytes(h, &br_master_state, sizeof br_master_state);
        h = hash_bytes(h, br_master_wow_line, sizeof br_master_wow_line);
        h = hash_bytes(h, &br_master_cached, sizeof br_master_cached);
        assert(fwrite(&h, sizeof h, 1u, stdout) == 1u);
    }
#if BR_FX_STREAM_COALESCE_READY
    assert(br_fx_coalesce_test_hits > 0u);
#endif
#if BR_FX_MASTER_CENTER_WOW_XIP
    assert(br_master_center_wow_xip_hits > 0u);
#endif
    return 0;
}
