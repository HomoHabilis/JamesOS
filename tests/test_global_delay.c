/* Functional checks for the opt-in shared delay: mixed sends, once-per-block,
 * tails and reset, shared return routing, and reservation of the global ring. */
#define DINGHY_HOST 1
#define BR_FX_GLOBAL_DELAY 1
#define main host_unused_main
#include "../firmware/src/dinghy.c"
#undef main
#include <assert.h>
#include <stdio.h>
#include <string.h>

static void impulse_run(int32_t *capture, uint32_t varying, uint32_t enable_at, uint32_t disable_at)
{
    static const uint32_t sizes[] = {1u, 7u, 63u, 3u, 128u, 2u, 33u};
    uint32_t elapsed = 0u, b = 0u, first = 1u;
    br_fx_init();
    memset(&br_gd_controls, 0, sizeof br_gd_controls);
    br_gd_controls.delay_amount = 127u; br_gd_controls.delay_time = 64u;
    while (elapsed < 2048u) {
        uint32_t n = varying ? sizes[b++ % (sizeof sizes / sizeof sizes[0])] : 64u;
        if (n > 2048u - elapsed) n = 2048u - elapsed;
        if (elapsed < enable_at && elapsed + n > enable_at) n = enable_at - elapsed;
        if (elapsed < disable_at && elapsed + n > disable_at) n = disable_at - elapsed;
        for (uint32_t p = 0u; p < BR_PARTS; ++p) br_effective_sound[p].delay = 0u;
        br_effective_sound[0].delay = elapsed >= enable_at && elapsed < disable_at ? 127u : 0u;
        br_fx_job_n = n; ++br_fx_block_seq; br_gr_plan();
        for (uint32_t i = 0u; i < n; ++i) {
            uint32_t at = (br_gd_block_cursor + i) % (2u * BR_BLOCK);
            if (elapsed + i == enable_at + 63u) { br_gd_send[0][at] = 12000; br_gd_have[0] = 1u; }
        }
        if (br_gd_run) {
            if (first) {
                fprintf(stderr, "partition=%u first_active_frame=%u size=%u phase=%u history_pos=%u cursor=%u\n",
                        varying, elapsed, n, br_gd_state.delay_rate2_phase,
                        br_gd_state.delay_rate2_history_pos, br_gd_block_cursor);
                first = 0u;
            }
            br_gd_job(n);
        }
        for (uint32_t i = 0u; i < n; ++i)
            capture[elapsed + i] = br_gd_out_seq == br_fx_block_seq ?
                br_gr_send[br_gr_cur ^ 1u][BR_GR_WET_L_ROW][i] : 0;
        elapsed += n;
    }
}

int main(void)
{
    int32_t out[BR_BLOCK * 2u] = {0};
    uint32_t peak = 0u, advanced, prev;
    br_app_init(); br_fx_init();
    /* Seed two distinct track sends in the previous buffer, both routed into
     * one delay. The first row is also the summation destination. */
    br_gr_cur = 0u; prev = 1u; ++br_fx_block_seq;
    br_gd_run = 1u; br_gd_out_seq = br_fx_block_seq - 1u;
    br_gd_have[0] = br_gd_have[1] = 1u;
    br_gd_block_cursor = 0u;
    br_gd_send[0][BR_BLOCK] = 5000; br_gd_send[1][BR_BLOCK] = 7000;
    memset(&br_gd_controls, 0, sizeof br_gd_controls);
    br_gd_controls.delay_amount = 127u; br_gd_controls.delay_time = 64u;
    br_gd_controls.delay_tail_hold = BR_FX_TAIL_SAMPLES;
    br_gd_job(BR_BLOCK);
    assert(br_gr_send[prev][BR_GR_IN_ROW][0] == 12000);
    assert(br_gd_out_seq == br_fx_block_seq);
    advanced = br_gd_state.delay_pos;
    br_gd_job(BR_BLOCK); /* even an accidental duplicate invocation is inert */
    assert(br_gd_state.delay_pos == advanced);
    for (uint32_t i = 0u; i < BR_BLOCK; ++i) {
        int32_t x = br_gr_send[prev][BR_GR_WET_L_ROW][i];
        if (x < 0) x = -x;
        if ((uint32_t)x > peak) peak = (uint32_t)x;
    }
    assert(peak > 0u);
    /* The return is added to the bus after compressor, independent of whether
     * shared reverb runs. Reverb is suppressed for this check. */
    br_gr_run = 0u;
    br_gr_add_range(out, 0u, BR_BLOCK);
    for (uint32_t i = 0u; i < BR_BLOCK; ++i) {
        assert(out[2u * i] == br_gr_send[prev][BR_GR_WET_L_ROW][i]);
        assert(out[2u * i + 1u] == br_gr_send[prev][BR_GR_WET_R_ROW][i]);
    }
    assert(br_gd_state.delay_ring != 0u);
    /* With zero track output, a changing selected kick detector must not
     * compress the shared return: compare the complete finish path both ways. */
    {
        static int32_t bus[BR_PARTS][BR_BLOCK], bypassed[BR_BLOCK * 2u], compressed[BR_BLOCK * 2u];
        br_compressor_config_t c = BR_COMP_DEFAULTS;
        c.source = BR_COMP_DRUM_1; c.threshold = 0u; c.ratio = 7u; c.makeup = 0u; c.mix = 127u;
        br_comp_snapshot(&c, 2u); br_comp_reset_detector();
        br_fx_comp_key_part = BR_DRUM_PART; br_fx_job_kit[BR_DRUM_PART] = 1u;
        for (uint32_t p = 0u; p < BR_PARTS; ++p) {
            br_fx_track_silent_seq[p] = br_fx_block_seq - 1u;
            for (uint32_t i = 0u; i < BR_BLOCK; ++i)
                br_fx_track_stereo[p][i][0] = br_fx_track_stereo[p][i][1] = 0;
        }
        for (uint32_t i = 0u; i < BR_BLOCK; ++i) br_comp_key[BR_DRUM_PART][i] = 120000;
        br_fx_meter_enable(0u); br_master_fx_init();
        br_fx_finish_block(bus, bypassed, BR_BLOCK, 0u
#if BR_FX_MASTER_FRAME_INLINE_FINISH
                           , 0u
#endif
                           );
        br_master_fx_init(); br_comp_reset_detector();
        br_fx_finish_block(bus, compressed, BR_BLOCK, 1u
#if BR_FX_MASTER_FRAME_INLINE_FINISH
                           , 0u
#endif
                           );
        assert(br_comp_reduction_q15 > 0u);
        assert(!memcmp(bypassed, compressed, sizeof bypassed));
    }
    /* Send stops: a live line continues ticking rather than being cleared. */
    br_gd_have[0] = br_gd_have[1] = 0u;
    br_fx_job_n = BR_BLOCK; br_gr_plan(); ++br_fx_block_seq;
    assert(br_gd_run);
    advanced = br_gd_state.delay_pos; br_gd_job(BR_BLOCK);
    assert(br_gd_state.delay_pos != advanced || br_gd_state.delay_ring);
#if BR_CHORD_VOICE
    assert(!br_fx_delay_free(0u)); /* active global tail */
    assert(!br_fx_delay_lend(0u, 0u));
    for (uint32_t p = 1u; p < BR_PARTS; ++p) {
        assert(br_fx_delay_free(p));
        assert(br_fx_delay_lend(p, 0u) == (uint8_t *)br_delay_line[p]);
        br_fx_delay_unlend(p);
    }
    /* Under the established notes-before-delay policy, voice 0 can borrow
     * the active global line; global processing is suspended until return. */
    assert(br_fx_delay_lend(0u, 1u) == (uint8_t *)br_delay_line[0]);
    /* A control change during the loan must never resample the borrowed line. */
    br_delay_line[0][0] = 12345;
    br_effective_fx[0].delay_time = 127u;
    br_fx_prepare_track_controls(0u, &br_effective_sound[0], &br_effective_fx[0], &br_fx_controls[0], 60u);
    assert(br_delay_line[0][0] == 12345);
    br_fx_job_n = BR_BLOCK; br_gr_plan(); ++br_fx_block_seq;
    assert(!br_gd_run);
    br_fx_delay_unlend(0u);
    assert(!br_gd_state.delay_ring && !br_gd_pending);
    for (uint32_t i = 0u; i < BR_FX_DELAY_SAMPLES; ++i) assert(br_delay_line[0][i] == 0);
#endif
    br_fx_init();
    assert(!br_gd_state.delay_ring && !br_gd_run);
    for (uint32_t i = 0u; i < BR_FX_DELAY_SAMPLES; ++i) assert(br_delay_line[0][i] == 0);
    /* Vary block lengths across the BR_BLOCK latency and ring wrap. The
     * captured shared-delay input must be the send exactly BR_BLOCK frames
     * earlier, even when a larger block follows a smaller one. */
    {
        static const uint32_t sizes[] = {64u, 1u, 256u, 7u, 128u, 3u, 255u, 32u};
        uint32_t elapsed = 0u;
        br_fx_init();
        memset(&br_gd_controls, 0, sizeof br_gd_controls);
        br_gd_controls.delay_amount = 127u; br_gd_controls.delay_time = 64u;
        for (uint32_t b = 0u; b < 32u; ++b) {
            uint32_t n = sizes[b % (sizeof sizes / sizeof sizes[0])];
            br_fx_job_n = n; ++br_fx_block_seq; br_gr_plan();
            for (uint32_t i = 0u; i < n; ++i) {
                uint32_t at = (br_gd_block_cursor + i) % (2u * BR_BLOCK);
                br_gd_send[0][at] = (int32_t)((elapsed + i) % 1000u) + 1;
                br_gd_send[1][at] = 2;
            }
            br_gd_have[0] = br_gd_have[1] = 1u;
            if (br_gd_run) {
                br_gd_job(n);
                uint32_t old = br_gr_cur ^ 1u;
                for (uint32_t i = 0u; i < n; ++i) {
                    uint32_t t = elapsed + i;
                    int32_t expected = t < BR_BLOCK ? 0 : (int32_t)((t - BR_BLOCK) % 1000u) + 3;
                    assert(br_gr_send[old][BR_GR_IN_ROW][i] == expected);
                }
            } else assert(elapsed + n <= BR_BLOCK);
            elapsed += n;
        }
    }
    /* Exhaust range boundaries and compare the exact narrow arithmetic with
     * the independently widened helper at every FIR ring position. */
    {
        int32_t h[16]; uint32_t seed = 0x12345678u;
        assert(br_gd_input_narrow(-524284) && br_gd_input_narrow(524284));
        assert(!br_gd_input_narrow(-524285) && !br_gd_input_narrow(524285));
        assert(br_gd_history_narrow(-131071) && br_gd_history_narrow(131071));
        assert(!br_gd_history_narrow(-131072) && !br_gd_history_narrow(131072));
        for (uint32_t trial = 0u; trial < 2000u; ++trial) {
            for (uint32_t k = 0u; k < 16u; ++k) {
                seed = seed * 1664525u + 1013904223u;
                h[k] = (int32_t)(seed % 262143u) - 131071;
            }
            for (uint32_t pos = 0u; pos < 16u; ++pos) {
                int32_t fast = br_fx_clip_ram((BR_FX_DELAY_HB(h, pos, 15u) + 4096) >> 13, -65535, 65535);
                assert(fast == br_gd_wide_send(h, pos));
            }
        }
    }
    /* Four full-range track sends may sum to 64M: the global input FIR must
     * widen before its final clamp. Also suitable for UBSan builds. */
    {
        uint32_t positive = 0u;
        br_fx_init(); ++br_fx_block_seq;
        br_gr_cur = 0u; br_gd_block_cursor = 0u; br_gd_run = 1u;
        memset(&br_gd_controls, 0, sizeof br_gd_controls);
        br_gd_controls.delay_amount = 127u; br_gd_controls.delay_time = 64u;
        for (uint32_t i = 0u; i < BR_BLOCK; ++i)
            br_gd_send[0][BR_BLOCK + i] = br_gd_send[1][BR_BLOCK + i] = 32000000;
        br_gd_job(BR_BLOCK);
        assert(br_gd_wide_fir);
        for (uint32_t i = 0u; i < BR_BLOCK; ++i)
            assert(br_gr_send[1][BR_GR_IN_ROW][i] == 64000000);
        for (uint32_t i = 0u; i < BR_FX_DELAY_SAMPLES; ++i) positive |= br_delay_line[0][i] > 0;
        assert(positive);
        /* Small input immediately after an extreme block must keep the wide
         * path while old history remains; the next fully narrow block may
         * safely return to the 32-bit path. */
        br_gd_block_cursor = BR_BLOCK; ++br_fx_block_seq;
        for (uint32_t i = 0u; i < BR_BLOCK; ++i) br_gd_send[0][i] = br_gd_send[1][i] = 1000;
        br_gd_job(BR_BLOCK); assert(br_gd_wide_fir);
        br_gd_block_cursor = 0u; ++br_fx_block_seq;
        for (uint32_t i = 0u; i < BR_BLOCK; ++i)
            br_gd_send[0][BR_BLOCK + i] = br_gd_send[1][BR_BLOCK + i] = 1000;
        br_gd_job(BR_BLOCK); assert(!br_gd_wide_fir);
    }
    {
        static int32_t regular[2048], varying[2048];
        impulse_run(regular, 0u, 0u, 2048u); impulse_run(varying, 1u, 0u, 2048u);
        if (memcmp(regular, varying, sizeof regular)) {
            uint32_t printed = 0u;
            for (uint32_t i = 0u; i < 2048u && printed < 16u; ++i)
                if (regular[i] != varying[i]) {
                    fprintf(stderr, "first-diff[%u]: regular=%ld varying=%ld\n", i,
                            (long)regular[i], (long)varying[i]);
                    ++printed;
                }
        }
        assert(!memcmp(regular, varying, sizeof regular));
        uint32_t heard = 0u;
        for (uint32_t i = 0u; i < 2048u; ++i) heard |= regular[i] != 0;
        assert(heard);
        /* The same control transitions, including an odd-frame enable and
         * send-off during the tail, must be partition-independent. */
        impulse_run(regular, 0u, 63u, 700u); impulse_run(varying, 1u, 63u, 700u);
        assert(!memcmp(regular, varying, sizeof regular));
    }
    {
        /* An enabled send with no input need not make the device report that
         * sound is ringing merely because its delay clock runs. */
        br_fx_init();
        for (uint32_t p = 0u; p < BR_PARTS; ++p) br_effective_sound[p].delay = 0u;
        br_effective_sound[0].delay = 127u;
        memset(&br_gd_controls, 0, sizeof br_gd_controls);
        br_gd_controls.delay_amount = 127u;
        br_fx_job_n = BR_BLOCK; ++br_fx_block_seq; br_gr_plan();
        assert(br_gd_run); br_gd_job(BR_BLOCK);
        assert(br_fx_quiet());
    }
    puts("PASS global delay sum, single job, tail, return, reset and variable blocks");
    return 0;
}
