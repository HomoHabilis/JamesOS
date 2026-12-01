/* No undo: real input paths must never capture a session. Instrumentation observes br_capture calls. */
#define DINGHY_HOST 1
#define BR_PATTERN_TEST_IRQ_TRACK 1
#define main host_unused_main
#include "../firmware/src/dinghy.c"
#undef main
#include <assert.h>

static uint32_t enabled, captures, masked, walks;
void __cyg_profile_func_enter(void *, void *) __attribute__((no_instrument_function));
void __cyg_profile_func_exit(void *, void *) __attribute__((no_instrument_function));
void __cyg_profile_func_enter(void *fn, void *caller)
{
    (void)caller;
    if (!enabled) return;
    if (fn == (void *)br_capture) { ++captures; masked += br_test_irq_depth != 0u; }
    if (fn == (void *)br_v17_wire_at) ++walks;
}
void __cyg_profile_func_exit(void *fn, void *caller) { (void)fn; (void)caller; }

static void probe(const char *name, uint32_t wait)
{
    captures = masked = walks = 0;
    fm1_ms += wait; host_encoder[ENC_KNOB1 + 1]++;
    enabled = 1; br_app_tick(); enabled = 0;
    assert(!br_test_irq_depth);
    assert(captures == 0u && masked == 0u && walks == 0u);
    printf("%s: captures=%u, with IRQs masked=%u, wire-offset scans=%u\n", name, captures, masked, walks);
}
int main(void)
{
    br_app_init();
    static br_session_t check;
    enabled = 1; assert(br_capture(&check)); enabled = 0;
    assert(captures == 1u); /* Prove the instrumentation sees a capture. */
    br_ui.page = BR_PAGE_MIX; br_ui.screen[BR_PAGE_MIX] = 0;
    br_ui.part = 0; br_ui.edit_key = UINT32_MAX;
    br_part[1].sound.level = 80; fm1_ms = 2000;
    probe("switch to track 2", 10);
    probe("second detent", 10);
    probe("third detent", 10);
    probe("after 601 ms pause", 601);
    br_ui.page = BR_PAGE_HOME; br_ui.screen[BR_PAGE_HOME] = 0;
    br_ui.part = 0; br_ui.edit_key = UINT32_MAX;
    probe("HOME first turn", 10);
    probe("HOME continuous turn", 10);
    probe("HOME after 601 ms pause", 601);
    static const uint32_t pages[] = {BR_PAGE_ENV, BR_PAGE_FX, BR_PAGE_LFO, BR_PAGE_ROUTE};
    for (uint32_t i = 0; i < sizeof pages / sizeof pages[0]; ++i) {
        br_ui.page = pages[i]; br_ui.screen[pages[i]] = 0;
        probe("other page after pause", 601);
    }
    br_ui.page = BR_PAGE_ROUTE; br_ui.screen[BR_PAGE_ROUTE] = 3; br_ui.part = BR_DRUM_PART;
    probe("kit level after pause", 601);
    enabled = 1;
    br_mixer_octave_action(BTN_OCT_DOWN);
    br_preset_encoder_turn(1);
    enabled = 0;
    assert(captures == 0u);
    puts("PASS: knob edits on all tested pages, drum mute, and preset selection take no undo snapshots");
    return 0;
}
