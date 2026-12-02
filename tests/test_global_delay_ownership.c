/* Shared delay ring ownership on real engine/FX helpers. Worker and reset are
 * simulated; target-only source-queue recovery is not modelled by this host. */
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define DINGHY_HOST 1
#define BR_SOURCE_QUEUE_TEST 1
#define BR_LATE_COMPLETION_TEST 1
#define BR_C1_LATE_COMPLETION_TEST 1
#define BR_FX_GLOBAL_DELAY 1
uint32_t fm1_cpu1_worker_submit_fx_batch(void *, uint32_t *);
#include "../firmware/src/instrument_audio_unit.c"

volatile uint32_t br_ready;
volatile uint32_t fm1_cpu1_worker_uncontained_fault;
__thread uint32_t test_core_id;
uint32_t br_audio_source_test_parallel;
static uint32_t mock_stream_available, mock_stream_active, mock_reset_held;
static fm1_cpu1_worker_mailbox_t mailbox;
uint32_t fm1_cpu1_worker_available(void) { return mock_stream_available; }
uint32_t fm1_cpu1_worker_submit_fx_batch(void *context, uint32_t *sequence)
{ assert(context); mock_stream_active = 1u; *sequence = 41u; return FM1_CPU1_WORKER_OK; }
uint32_t fm1_cpu1_worker_wait(uint32_t sequence, uint32_t ticks, uint32_t *result)
{ (void)ticks; assert(sequence == 41u); *result = 0u; return FM1_CPU1_WORKER_TIMEOUT; }
uint32_t fm1_cpu1_worker_abort_hold_reset(void)
{
    if (!mock_reset_held) {
        fm1_cpu1_worker_uncontained_fault = 1u;
        br_pipeline_uncontained_fault = 1u; /* host lacks the target fault getter */
        return FM1_CPU1_WORKER_TIMEOUT;
    }
    mock_stream_active = 0u;
    return FM1_CPU1_WORKER_OK;
}
uint32_t br_audio_source_test_ticks(void) { return 0u; }
void br_audio_source_test_begin(uint32_t job) { (void)job; }
void br_audio_source_test_end(uint32_t job) { (void)job; }
void br_audio_source_test_reset(uint32_t count) { (void)count; }
uint32_t br_audio_source_test_start(void *queue) { (void)queue; abort(); }
uint32_t br_audio_source_test_join_ticks(uint32_t ticks) { (void)ticks; abort(); }
uint32_t br_audio_source_test_join(void) { abort(); }
uint32_t br_audio_source_test_done(uint32_t count) { (void)count; abort(); }
const fm1_cpu1_worker_mailbox_t *br_audio_source_test_c1_mailbox(void) { return &mailbox; }
const fm1_cpu1_worker_mailbox_t *br_audio_source_test_late_mailbox(void) { return &mailbox; }
uint32_t br_audio_source_test_late_sequence(void) { return 0u; }
void br_audio_source_test_validation_boundary(void) {}
void br_audio_source_test_join_boundary(void) {}
void br_audio_source_test_tail_boundary(void) {}
void br_audio_source_test_fixed_snapshot_boundary(void) {}

static int32_t test_bus[BR_PARTS][BR_BLOCK], test_out[BR_BLOCK * 2u];
static void begin(void)
{
    br_audio_source_worker_fault = 0u;
    br_pipeline_uncontained_fault = fm1_cpu1_worker_uncontained_fault = 0u;
    mock_stream_available = mock_stream_active = mock_reset_held = 0u;
    br_engine_init(); br_fx_init(); br_ready = 1u;
    memset(test_bus, 0, sizeof test_bus); memset(test_out, 0, sizeof test_out);
    assert(br_fx_fusion_prepare(test_bus, BR_BLOCK));
    br_audio_source_fx_fusion_active = 1u;
    for (uint32_t i = 0; i < BR_BLOCK; ++i) {
        uint32_t at = (br_gd_block_cursor + i) % (2u * BR_BLOCK);
        br_gd_send[0][at] = 1111; br_gd_send[1][at] = -2222;
    }
    br_gd_have[0] = br_gd_have[1] = 1u;
}
static void assert_ring(int32_t a, int32_t b)
{
    for (uint32_t i = 0; i < BR_BLOCK; ++i) {
        uint32_t at = (br_gd_block_cursor + i) % (2u * BR_BLOCK);
        assert(br_gd_send[0][at] == a && br_gd_send[1][at] == b);
    }
}
int main(void)
{
    /* An unconfirmed reset latches the gate used by the actual app entry.
     * Its return-before-cancel branch remains target integration coverage. */
    begin();
    assert(!br_pipeline_note_worker_reset(0u));
    assert(br_engine_pipeline_uncontained_fault_get());
    assert(br_fx_fusion_pending); assert_ring(1111, -2222);

    /* Host injection: after a confirmed join, the actual partial-drop path
     * cancels and clears both current producer windows. */
    begin();
    mock_stream_active = 0u;
    br_audio_source_drop_partial(8u, 1000u, 17u, 1001u);
    assert(!br_fx_fusion_pending); assert_ring(0, 0);
    assert(!br_gd_have[0] && !br_gd_have[1]);

    /* A confirmed reset permits the same real source cancel helper. */
    begin();
    mock_reset_held = 1u;
    assert(br_pipeline_note_worker_reset(1u));
    br_audio_source_fusion_cancel();
    assert(!br_fx_fusion_pending); assert_ring(0, 0);

    /* Master stream never acknowledges its job or reset: real FX finish
     * returns through cancellation while mock C1 still owns the stream. The
     * committed send window must stay intact. */
    begin();
    for (uint32_t p = 0; p < BR_PARTS; ++p) br_fx_fusion_done[p] = 1u;
    mock_stream_available = 1u;
    br_gd_run = 1u; /* defeat the all-silent stream shortcut */
    br_fx_process(test_bus, test_out, BR_BLOCK);
    assert(mock_stream_active && fm1_cpu1_worker_uncontained_fault);
    assert(br_audio_source_worker_fault && !br_fx_fusion_pending);
    assert(br_gd_fusion_committed); assert_ring(1111, -2222);
    puts("PASS global delay fault latch, joined/reset cancellation and uncontained stream ownership");
    return 0;
}
