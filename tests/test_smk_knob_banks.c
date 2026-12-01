/* SMK-37: K5..K8 are the page's knobs, K1..K4 the HOME main knobs of the selected track from every page;
 * SCALE steps through the LFOs and the patch pages; CHORD opens nothing; the RETRIG page's K7 / K8. */
#define DINGHY_HOST 1
#define DINGHY_SMK_PREVIEW 1
#define main host_unused_main
#include "../firmware/src/dinghy.c"
#undef main
#include <assert.h>
#include <string.h>

static void tick(void) { fm1_ms += 40u; br_app_tick(); }
static void tap(unsigned b) { host_pressed |= 1u << b; tick(); }
static void turn(unsigned enc, int d) { host_encoder[enc] += d; tick(); }
/* HOME screen 0's control k of the selected track, whatever page is shown. */
static br_control_t home_control(unsigned k)
{
    uint32_t page = br_ui.page, screen = br_ui.screen[BR_PAGE_HOME];
    br_control_t c;
    br_ui.page = BR_PAGE_HOME; br_ui.screen[BR_PAGE_HOME] = 0u;
    c = br_control(k);
    br_ui.page = page; br_ui.screen[BR_PAGE_HOME] = screen;
    return c;
}
static void show(unsigned page, unsigned screen) { br_ui.page = page; br_ui.screen[page] = screen; br_ui.message[0] = 0; tick(); }
static int starts(const char *text, const char *prefix) { return !strncmp(text, prefix, strlen(prefix)); }

int main(void)
{
    br_app_init();
    for (int i = 0; i < 5; ++i) tick();
    br_ui.part = 0u;

    /* A home knob changes HOME screen 0's control k from the FX page; the page stays where it was. */
    assert(br_is_plaits(br_part[0].sound.preset));
    show(BR_PAGE_FX, BR_FX_SENDS);
    for (unsigned k = 0; k < 4u; ++k) {
        br_control_t before = home_control(k), after;
        uint32_t drive = br_part[0].sound.drive;
        assert(before.label[0]);
        turn(ENC_HOME1 + k, 1);
        after = home_control(k);
        assert(after.value == before.value + 1 || after.value > before.value);
        assert(br_ui.page == BR_PAGE_FX && br_ui.screen[BR_PAGE_FX] == BR_FX_SENDS && br_ui.part == 0u);
        assert(br_part[0].sound.drive == drive);
        assert(starts(br_ui.message, before.label));            /* "TIMBRE 64": the label and the value */
        assert(br_ui.message[strlen(before.label)] == ' ');
    }
    assert(!strcmp(home_control(0).label, "TIMBRE") && !strcmp(home_control(3).label, "OSC MIX"));
    show(BR_PAGE_FX, BR_FX_SENDS);
    turn(ENC_HOME1, -1);
    {
        char expect[40]; br_control_t c = home_control(0); char value[24];
        br_control_text(0, &c, value);
        strcpy(expect, "TIMBRE "); strcat(expect, value);
        assert(!strcmp(br_ui.message, expect));
    }

    /* From a GLO page: the global filter is untouched. */
    show(BR_PAGE_MIX, 1u);
    {
        uint32_t filter = br_master.fx.filter; int32_t before = home_control(1).value;
        turn(ENC_HOME2, 2);
        assert(home_control(1).value > before && br_master.fx.filter == filter);
        assert(br_ui.page == BR_PAGE_MIX && br_ui.screen[BR_PAGE_MIX] == 1u);
        assert(starts(br_ui.message, "HARMONICS "));
    }

    /* From the drum track (kit controls). */
    br_ui.part = BR_DRUM_PART;
    show(BR_PAGE_FX, BR_FX_SENDS);
    {
        br_control_t before = home_control(0);
        assert(before.label[0]);
        turn(ENC_HOME1, 1);
        assert(home_control(0).value != before.value);
        assert(br_ui.page == BR_PAGE_FX && br_ui.part == BR_DRUM_PART && starts(br_ui.message, before.label));
    }
    br_ui.part = 0u;

    /* On HOME screen 0 itself: no message, just the edit. */
    show(BR_PAGE_HOME, 0u);
    {
        int32_t before = home_control(2).value;
        turn(ENC_HOME3, 1);
        assert(home_control(2).value > before && !br_ui.message[0]);
        assert(br_ui.page == BR_PAGE_HOME && br_ui.screen[BR_PAGE_HOME] == 0u);
    }

    /* A page knob (K5) on FX acts on the FX control, not on HOME's. */
    show(BR_PAGE_FX, BR_FX_SENDS);
    {
        int32_t home = home_control(0).value, drive = br_control(0).value;
        turn(ENC_KNOB1, 1);
        assert(br_control(0).value > drive && home_control(0).value == home);
        assert(br_ui.page == BR_PAGE_FX);
    }

    /* Home knobs are plain sound edits while SEQ is held: no length gesture, no step edit. */
    show(BR_PAGE_HOME, 0u);
    {
        uint32_t length = br_part[0].length; int32_t before = home_control(0).value;
        fm1_in.buttons |= 1u << BTN_SEQ;
        turn(ENC_HOME1, 1);
        fm1_in.buttons &= ~(1u << BTN_SEQ);
        assert(br_part[0].length == length && home_control(0).value > before && !br_ui.step_edit_active);
        tick();
    }

    /* SELECT, ALGORITHM and PRESETS do nothing here. */
    show(BR_PAGE_HOME, 0u);
    {
        uint32_t filter = br_master.fx.filter, preset = br_part[0].sound.preset;
        turn(ENC_SELECT, 3); turn(ENC_ALGORITHM, 1); turn(ENC_PRESETS, 2);
        assert(br_master.fx.filter == filter && br_ui.part == 0u && br_part[0].sound.preset == preset);
        assert(br_ui.page == BR_PAGE_HOME);
    }

    /* The sound list scrolls with K5. */
    show(BR_PAGE_SCALE, 0u);
    assert(br_sel_browse());
    {
        uint8_t at = br_sel.cursor[0];
        turn(ENC_KNOB1, 1);
        assert(br_sel.cursor[0] != at);
        at = br_sel.cursor[0];
        turn(ENC_SELECT, 1); turn(ENC_PRESETS, 1);
        assert(br_sel.cursor[0] == at);
    }

    /* SCALE: LFO 1, LFO 2, GLOBAL LFO, PATCH 1, PATCH 2, LFO 1. */
    show(BR_PAGE_HOME, 0u);
    tap(BTN_LFO); assert(br_ui.page == BR_PAGE_LFO && br_ui.screen[BR_PAGE_LFO] == 0u);
    tap(BTN_LFO); assert(br_ui.page == BR_PAGE_LFO && br_ui.screen[BR_PAGE_LFO] == 1u);
    tap(BTN_LFO); assert(br_ui.page == BR_PAGE_LFO && br_ui.screen[BR_PAGE_LFO] == BR_LFOS);
    tap(BTN_LFO); assert(br_ui.page == BR_PAGE_ROUTE && br_ui.screen[BR_PAGE_ROUTE] == 0u);
    assert(host_led_state[BTN_LFO] && !host_led_state[BTN_EDIT]);
    tap(BTN_LFO); assert(br_ui.page == BR_PAGE_ROUTE && br_ui.screen[BR_PAGE_ROUTE] == 1u);
    assert(host_led_state[BTN_LFO]);
    tap(BTN_LFO); assert(br_ui.page == BR_PAGE_LFO && br_ui.screen[BR_PAGE_LFO] == 0u);
    show(BR_PAGE_ENV, 0u);
    tap(BTN_LFO); assert(br_ui.page == BR_PAGE_LFO && br_ui.screen[BR_PAGE_LFO] == 0u);

    /* CHORD opens nothing (and is unlit). */
    show(BR_PAGE_HOME, 0u);
    tap(BTN_EDIT);
    assert(br_ui.page == BR_PAGE_HOME && br_ui.screen[BR_PAGE_HOME] == 0u && !host_led_state[BTN_EDIT]);
    show(BR_PAGE_ROUTE, 0u);
    tap(BTN_EDIT);
    assert(br_ui.page == BR_PAGE_ROUTE && br_ui.screen[BR_PAGE_ROUTE] == 0u);
    show(BR_PAGE_ROUTE, 3u);
    tap(BTN_EDIT);
    assert(br_gate_page() && !host_led_state[BTN_EDIT] && !host_led_state[BTN_LFO]);

    /* RETRIG page: K8 selects the lane, K7 the lane's sound. */
    br_ui.part = BR_DRUM_PART; br_smk_retrig.opened = 1u;
    show(BR_PAGE_PATTERN, 0u);
    assert(br_retrig_page());
    br_ui.lane = 0u;
    assert(!strcmp(br_control(3).label, "LANE") && !strcmp(br_control(2).label, "SOUND"));
    turn(ENC_KNOB4, 1); assert(br_ui.lane == 1u);
    turn(ENC_KNOB4, 5); assert(br_ui.lane == BR_DRUM_LANES - 1u);
    turn(ENC_KNOB4, -9); assert(br_ui.lane == 0u);
    {
        uint32_t choice = br_drum_lane_choice(br_part[BR_DRUM_PART].sound.drum_voice_mask, 0u);
        turn(ENC_KNOB3, 1);
        assert(br_drum_lane_choice(br_part[BR_DRUM_PART].sound.drum_voice_mask, 0u) == (choice + 1u) % 3u);
        assert(br_ui.lane == 0u);
        turn(ENC_KNOB3, -1);
        assert(br_drum_lane_choice(br_part[BR_DRUM_PART].sound.drum_voice_mask, 0u) == choice);
    }
    /* The home knobs work on the RETRIG page too. */
    {
        br_control_t before = home_control(0);
        turn(ENC_HOME1, 1);
        assert(home_control(0).value != before.value && br_retrig_page());
    }
    return 0;
}
