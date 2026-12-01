/* Compile twice with BR_AUDIO_KIT_BYPASS_KEY_ELISION=0 and 1. The final
 * audio/state digest must match. No device access. */
#define DINGHY_HOST 1
#define main host_unused_main
#include "../firmware/src/dinghy.c"
#undef main
#include <assert.h>
#include <stdio.h>

static uint64_t digest = 1469598103934665603ull;
static void fold(const void *ptr, size_t size)
{
    const uint8_t *bytes = ptr;
    for (size_t i = 0; i < size; ++i) { digest ^= bytes[i]; digest *= 1099511628211ull; }
}

static void test_key_selection(void)
{
#if !BR_AUDIO_FUSION_ONLY_BUILD
    br_pipeline_enabled = 0u;
#endif
    br_mode[BR_DRUM_PART] = 4u;
    br_master.global_lfo.wave = BR_WAVE_SQUARE;
    br_master.global_lfo.depth = 127u;
    br_master.global_lfo.target = BR_GLOBAL_TARGET_COMP_MIX;
    br_master.comp = (br_compressor_config_t)BR_COMP_DEFAULTS;
    br_master.comp.mix = 64u;
    br_master.revision = 2u;
    for (uint32_t source = BR_COMP_OFF; source < BR_COMP_SOURCE_COUNT; ++source) {
        br_master.comp.source = source;
        for (uint32_t phase = 0; phase < 2u; ++phase) {
            br_global_lfo_state.phase[0] = phase ? 0x80000000u : 0u;
            br_snapshot_source_compressor();
            assert(br_source_compressor.mix == (phase ? 0u : 127u));
            for (uint32_t slot = 0; slot < BR_AUDIO_KIT_JOB_LANES; ++slot) {
                uint32_t mask = br_audio_kit_key_lane_mask(slot);
                int expected = source >= BR_COMP_DRUM_1 && source <= BR_COMP_DRUM_4 &&
                    (mask & (1u << (source - BR_COMP_DRUM_1)));
#if BR_AUDIO_KIT_BYPASS_KEY_ELISION
                if (phase) expected = 0;
#endif
                assert(!!br_audio_kit_key_output(BR_DRUM_PART, slot, mask) == !!expected);
            }
        }
    }
    /* Pipeline always retains its key scratch, including bypass. */
#if !BR_AUDIO_FUSION_ONLY_BUILD
    br_pipeline_enabled = 1u;
    assert(br_audio_kit_key_output(BR_DRUM_PART, 0u, br_audio_kit_key_lane_mask(0u)));
    br_pipeline_enabled = 0u;
#endif
    br_master.global_lfo.depth = 0u;
    br_master.comp.source = BR_COMP_DRUM_1;
    br_master.comp.mix = 127u;
    br_master.comp.ratio = br_master.comp.makeup = 0u;
    br_snapshot_source_compressor();
#if BR_AUDIO_KIT_BYPASS_KEY_ELISION
    assert(!br_audio_kit_key_output(BR_DRUM_PART, 0u, br_audio_kit_key_lane_mask(0u)));
#else
    assert(br_audio_kit_key_output(BR_DRUM_PART, 0u, br_audio_kit_key_lane_mask(0u)));
#endif
    br_master.comp.makeup = 1u;
    br_snapshot_source_compressor();
    assert(br_audio_kit_key_output(BR_DRUM_PART, 0u, br_audio_kit_key_lane_mask(0u)));
}

int main(void)
{
    static int32_t out[BR_BLOCK * 2u];
    const uint32_t kits[] = {BR_KIT_808, BR_KIT_PLAITS};
    br_app_init();
    test_key_selection();
    /* Reinitialize after directly manipulating internal fixtures. */
    br_app_init(); fm1_ms = 1000u;
#if !BR_AUDIO_FUSION_ONLY_BUILD
    br_pipeline_enabled = 0u;
#endif
    for (uint32_t kit = 0; kit < sizeof kits / sizeof kits[0]; ++kit) {
        br_load_preset(BR_DRUM_PART, kits[kit]);
        for (uint32_t source = BR_COMP_OFF; source < BR_COMP_SOURCE_COUNT; ++source) {
            for (uint32_t step = 0; step < 6u; ++step) {
                br_master.revision++;
                br_master.comp.source = source;
                br_master.comp.ratio = step == 2u ? 0u : 4u;
                br_master.comp.makeup = step == 2u ? 0u : 6u;
                br_master.comp.mix = step == 0u ? 0u : step >= 3u ? 64u : 127u;
                br_master.global_lfo.wave = BR_WAVE_SQUARE;
                br_master.global_lfo.target = BR_GLOBAL_TARGET_COMP_MIX;
                br_master.global_lfo.depth = step >= 3u ? 127u : 0u;
                RING_PUBLISH(); br_master.revision++;
                if (step >= 3u) br_global_lfo_state.phase[0] = step == 4u ? 0x80000000u : 0u;
                br_engine_note_on(BR_DRUM_PART, 36u + 2u * (step & 3u), 120u);
                br_engine_note_on(0u, 55u, 110u);
                for (uint32_t block = 0; block < 4u; ++block) {
                    memset(out, 0, sizeof out);
                    assert(app_audio(out, BR_BLOCK) == FM1_AUDIO_RENDER_OK);
                    fold(out, sizeof out);
                    fold(&br_comp_envelope, sizeof br_comp_envelope);
                    fold(&br_comp_gain_q15, sizeof br_comp_gain_q15);
                    fold(&br_comp_hold_left, sizeof br_comp_hold_left);
                }
                br_engine_note_off(0u, 55u);
            }
        }
    }
    printf("bypass key audio/state %016llx\n", (unsigned long long)digest);
    return 0;
}
