/* Exercise the real ready selector without a device or DSP rendering. */
#define main shared_fx_fixture_main
#include "test_preflight_retry_engine.c"
#undef main

static void job(uint32_t i, uint32_t kind, uint32_t cost, uint32_t affinity)
{
    br_audio_source_job_t *j = &br_audio_source_jobs[i];
    memset(j, 0, sizeof *j);
    j->kind = kind; j->cost_hint = cost; j->affinity_core = affinity;
    j->predecessor = j->predecessor2 = j->predecessor3 = j->predecessor4 = UINT32_MAX;
}
static uint32_t select_job(uint32_t core)
{
    uint32_t deadline_hit = 999u;
    uint32_t r = br_audio_source_queue_select_ready(3u, core, &deadline_hit);
    assert(!deadline_hit); return r;
}
int main(void)
{
    ticks = 100u;
    br_audio_source_queue.deadline_tick = 100000u;
    br_audio_source_fx_fusion_active = 1u;
    job(0u, BR_AUDIO_JOB_SHARED_REVERB, 1000u, 0u);
    job(1u, BR_AUDIO_JOB_TRACK_FX, 800u, 1u);
    job(2u, BR_AUDIO_JOB_SOURCE, 10u, UINT32_MAX);
#if BR_AUDIO_SHARED_FX_LONGEST_READY
    assert(select_job(1u) == 0u); /* shared job wins against shorter affinity */
#else
    assert(select_job(1u) == 1u); /* baseline retains affinity within 25% */
#endif
    assert(select_job(0u) == 0u);
    br_audio_source_jobs[1].cost_hint = 1000u;
    assert(select_job(1u) == 1u); /* ties still honor affinity */
    br_audio_source_jobs[1].cost_hint = 1100u;
    assert(select_job(1u) == 1u); /* longer track job remains LPT */
    br_audio_source_jobs[1].cost_hint = 800u;
    br_audio_source_jobs[0].predecessor = 2u;
    assert(select_job(1u) == 1u); /* cannot run shared job before dependency */
    br_audio_source_jobs[0].predecessor = UINT32_MAX;
    br_audio_source_jobs[0].state = 1u;
    assert(select_job(1u) == 1u); /* cannot re-claim running job */
    br_audio_source_jobs[0].state = 0u;
    job(2u, BR_AUDIO_JOB_KIT_FINALIZE, 1u, UINT32_MAX);
    assert(select_job(1u) == 2u); /* finalizer always wins when ready */
    br_audio_source_jobs[2].predecessor = 1u;
#if BR_AUDIO_SHARED_FX_LONGEST_READY
    assert(select_job(1u) == 0u);
#else
    assert(select_job(1u) == 1u);
#endif
    /* Captured 3320 peak: at C1's ready scan, reverb and two track FX
     * jobs are ready, while the kit finalizer still awaits C0's last lane. */
    job(0u, BR_AUDIO_JOB_SHARED_REVERB, 20618u, 0u);
    job(1u, BR_AUDIO_JOB_TRACK_FX, 16384u, 1u);
    job(2u, BR_AUDIO_JOB_TRACK_FX, 16384u, 1u);
#if BR_AUDIO_SHARED_FX_LONGEST_READY
    assert(select_job(1u) == 0u);
#else
    assert(select_job(1u) == 1u);
#endif
    br_audio_source_fx_fusion_active = 0u;
    assert(select_job(1u) == 0u); /* non-fused selector retains first-ready order */
    puts("PASS: shared FX longest-ready selector");
    return 0;
}
