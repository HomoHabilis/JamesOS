/* SPDX-License-Identifier: GPL-3.0-only */
/* With Polyphony on, only the polyphonic track's effects run: the other tracks' effect jobs are skipped and
 * their output is silence. A delay tail that was still running on one of those tracks when Polyphony came on
 * was never counted down, so br_fx_quiet() stayed false for as long as Polyphony stayed on. The project store
 * (list, load) and a pending SAVE wait for br_fx_quiet(), so an idle, silent instrument answered "busy" and
 * did not write its save. Seen on an FM-1 (build 3254), 23 Nov 2026.
 *
 * The test: a note with delay on track 3, then Polyphony on track 1 while that tail runs, then silence.
 * The instrument must report quiet; and after Polyphony goes off again it must still be quiet. Host only. */
#define main reconstruction_fixture_main
#include "test_partial_frame_reconstruction.c"
#undef main

static int32_t out[2u * BR_BLOCK];
static void blocks(uint32_t count)
{
    for (uint32_t b = 0; b < count; ++b) {
        memset(out, 0, sizeof out);                  /* a quiet block may leave the output untouched */
        br_engine_render(bus, BR_BLOCK);
        assert(br_fx_fusion_complete(bus, BR_BLOCK));
        br_fx_process(bus, out, BR_BLOCK);
    }
}
#define SECONDS(s) ((uint32_t)((s) * 44100u / BR_BLOCK))
static uint32_t output_peak(uint32_t count)
{
    uint32_t peak = 0u;
    for (uint32_t b = 0; b < count; ++b) {
        blocks(1u);
        for (uint32_t i = 0; i < 2u * BR_BLOCK; ++i) { uint32_t a = out[i] < 0 ? 0u - (uint32_t)out[i] : (uint32_t)out[i]; if (a > peak) peak = a; }
    }
    return peak;
}

int main(void)
{
    uint32_t tail_before, quiet_after = 0u, waited = 0u, idle_peak;
    configure(BR_KIT_808, 0u);                       /* every track: delay send 43, reverb send 33 */
    {
        br_sound_t sound;
        br_preset_sound(BR_FIRST_PLAITS + 8u, &sound);
        sound.attack = 0u; sound.decay = 0u; sound.sustain = 127u; sound.release = 10u; sound.level = 127u;
        sound.filter = 64u; sound.filter_resonance = 0u; sound.filter_keytrack = 0u;
        sound.delay = 100u; sound.reverb = 0u; sound.drive = 0u;
        br_part[2].sound = sound; br_part[2].fx.mod_mix = 0u; br_part[2].fx.delay_feedback = 60u;
        br_master.comp.mix = 0u; br_master.revision += 2u;
        br_part[2].revision += 2u;
        br_snapshot(2u); br_build_effective(2u);
    }

    /* 1. without Polyphony the same tail ends by itself: the instrument goes quiet */
    br_engine_note_on(2u, 60u, 127u); blocks(SECONDS(1));
    br_engine_note_off(2u, 60u); blocks(SECONDS(1));
    assert(br_fx_track[2].tail_samples != 0u && !br_fx_quiet());        /* the tail is running */
    blocks(SECONDS(40));
    assert(br_engine_quiet() && br_fx_quiet());
    idle_peak = output_peak(SECONDS(2));

    /* 2. the same note, and Polyphony comes on (track 1) while track 3's delay tail is still running */
    br_engine_note_on(2u, 60u, 127u); blocks(SECONDS(1));
    br_engine_note_off(2u, 60u); blocks(SECONDS(1));
    tail_before = br_fx_track[2].tail_samples;
    assert(tail_before != 0u);                       /* the tail is running */
    assert(br_poly_scheduler_enter(0u, 1));
    for (waited = 0u; waited < 60u && !quiet_after; ++waited) { blocks(SECONDS(1)); quiet_after = br_engine_quiet() && br_fx_quiet(); }
    printf("poly fx quiet: track 3 tail %u when Polyphony came on; quiet after %u s: %s (tail now %u)\n",
           (unsigned)tail_before, (unsigned)waited, quiet_after ? "yes" : "NO", (unsigned)br_fx_track[2].tail_samples);
    assert(quiet_after);

    /* 3. Polyphony off again: still quiet, and nothing of the old echo comes back: the output is what an idle
     * instrument gave before any of this (step 1) */
    assert(br_poly_scheduler_leave(1));
    blocks(SECONDS(2));
    assert(br_engine_quiet() && br_fx_quiet());
    printf("poly fx quiet: idle output peak %u before, %u after Polyphony went off\n", (unsigned)idle_peak, (unsigned)output_peak(SECONDS(2)));
    assert(output_peak(SECONDS(2)) <= idle_peak);
    puts("poly fx quiet: an idle instrument reports quiet with Polyphony on, and after it goes off");
    return 0;
}
