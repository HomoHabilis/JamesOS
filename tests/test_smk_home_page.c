/* SMK-37: HOME screen 4 (MASTER, WHEEL, ENGINE, PADS), the mod wheel's eight targets and the pad routing. */
#define DINGHY_HOST 1
#define DINGHY_SMK_PREVIEW 1
#define main host_unused_main
#include "../firmware/src/dinghy.c"
#undef main
#include "host_intro.h"
#include <assert.h>
#include <string.h>

#ifndef HOMESCR
#define HOMESCR 4u
#endif
static void tick(void) { fm1_ms += 40u; br_app_tick(); }
static void tap(unsigned b)
{
    fm1_in.buttons |= 1u << b; host_pressed |= 1u << b; tick();
    fm1_in.buttons &= ~(1u << b); host_released |= 1u << b; tick();
}
static void turn(unsigned enc, int d) { host_encoder[enc] += d; tick(); }
static void show(unsigned page, unsigned screen) { br_ui.page = page; br_ui.screen[page] = screen; br_ui.message[0] = 0; tick(); }
static void text_of(unsigned k, char *out) { br_control_t c = br_control(k); br_control_text(k, &c, out); }
static void rebuild(unsigned p) { br_cached_revision[p] = 0xffffffffu; br_snapshot(p); br_effective_valid[p] = 0u; br_build_effective(p); }
static void master_fx(void) { br_master_snapshot_ram(); br_master_apply_lfo(); }

int main(void)
{
    char text[40];
    host_init_resources();
    br_app_init(); host_after_intro(); br_intro_until = 0; fm1_ms = 5000u;
    for (int i = 0; i < 5; ++i) tick();
    br_ui.part = 0u;

    /* The pure wheel math. */
    assert(smk_wheel_toward_max(0u, 0u) == 0u && smk_wheel_toward_max(40u, 0u) == 40u && smk_wheel_toward_max(40u, 127u) == 127u);
    assert(smk_wheel_toward_max(64u, 64u) == 64u + (63u * 64u + 63u) / 127u);
    assert(smk_wheel_filter(100u, 0u) == 100u && smk_wheel_filter(100u, 127u) == 0u && smk_wheel_filter(64u, 127u) == 0u);
    assert(smk_wheel_filter(100u, 64u) == 50u && smk_wheel_filter(0u, 100u) == 0u);
    assert(smk_wheel_lfo_rate_q8(127u, 127u) == 0 && smk_wheel_lfo_rate_q8(0u, 0u) == 0);
    assert(smk_wheel_lfo_rate_q8(0u, 127u) == 127 * 256 && smk_wheel_lfo_rate_q8(100u, 64u) == (int32_t)((27u * 64u * 256u + 63u) / 127u));
    assert(SMK_WHEEL_TARGETS == 8 && !strcmp(smk_wheel_name[0], "FILTER") && !strcmp(smk_wheel_name[7], "LFO 2 RATE"));
    /* The pads' job. */
    assert(smk_pad_route(1u, 0u, 1u, SMK_PADS_DRUMS, 0u) == SMK_PADROUTE_NONE && smk_pad_route(0u, 1u, 1u, SMK_PADS_PUNCH, 0u) == SMK_PADROUTE_NONE);
    assert(smk_pad_route(0u, 0u, 1u, SMK_PADS_PUNCH, 0u) == SMK_PADROUTE_PUNCH && smk_pad_route(0u, 0u, 0u, SMK_PADS_PUNCH, 0u) == SMK_PADROUTE_NONE);
    assert(smk_pad_route(0u, 0u, 0u, SMK_PADS_DRUMS, 0u) == SMK_PADROUTE_DRUMS && smk_pad_route(0u, 0u, 1u, SMK_PADS_DRUMS, 0u) == SMK_PADROUTE_DRUMS);
    assert(smk_drum_pad_dim(1u) == 1u && smk_drum_pad_dim(0u) == 4u);

    /* The ring: HOME 0 -> 4 -> 1 -> 0; the deep menu is as it was. */
    show(BR_PAGE_HOME, 0u);
    assert(br_screen_count() == 7u);
    tap(BTN_HOME); assert(br_ui.page == BR_PAGE_HOME && br_ui.screen[BR_PAGE_HOME] == 4u && !strcmp(br_header_title(), "HOME"));
    { const uint8_t *ring = 0; assert(br_nav_ring(&ring) == 3u); }
    tap(BTN_HOME); assert(br_ui.screen[BR_PAGE_HOME] == 1u);
    tap(BTN_HOME); assert(br_ui.screen[BR_PAGE_HOME] == 0u);
    br_open_home_settings(); assert(br_ui.screen[BR_PAGE_HOME] == 2u);
    tap(BTN_HOME); assert(br_ui.screen[BR_PAGE_HOME] == 3u);
    tap(BTN_HOME); assert(br_ui.screen[BR_PAGE_HOME] == 0u);
    show(BR_PAGE_HOME, 4u);
    br_open_home_settings(); assert(br_ui.screen[BR_PAGE_HOME] == 2u);        /* from the settings page: the deep menu */

    /* MASTER: percent and level. */
    show(BR_PAGE_HOME, 4u);
    assert(!strcmp(br_control(0).label, "MASTER") && br_control(0).value == 100 && smk_master_level_get() == 1023);
    text_of(0, text); assert(!strcmp(text, "100%"));
    turn(ENC_KNOB1, -1);
    { int32_t v = br_control(0).value; assert(v < 100 && smk_master_level_get() == (v * 1023 + 50) / 100); text_of(0, text); assert(text[strlen(text) - 1] == '%'); }
    turn(ENC_KNOB1, -127); assert(br_control(0).value == 0 && smk_master_level_get() == 0);
    turn(ENC_KNOB1, 127); assert(br_control(0).value == 100 && smk_master_level_get() == 1023);
    assert(br_ui.page == BR_PAGE_HOME && br_ui.screen[BR_PAGE_HOME] == 4u);

    /* WHEEL: names and wrap. */
    assert(!strcmp(br_control(1).label, "WHEEL") && br_smk_wheel_target == 0u);
    text_of(1, text); assert(!strcmp(text, "FILTER"));
    for (unsigned i = 1; i < SMK_WHEEL_TARGETS; ++i) {
        turn(ENC_KNOB2, 1); assert(br_smk_wheel_target == i);
        text_of(1, text); assert(!strcmp(text, smk_wheel_name[i]));
    }
    turn(ENC_KNOB2, 1); assert(br_smk_wheel_target == 0u);
    turn(ENC_KNOB2, -1); assert(br_smk_wheel_target == 7u);
    turn(ENC_KNOB2, 1); assert(br_smk_wheel_target == 0u);

    /* ENGINE: one engine a detent on a synth track, one kit on the drum track. */
    assert(!strcmp(br_control(2).label, "ENGINE") && br_is_plaits(br_part[0].sound.preset));
    for (int i = 0; i < 4; ++i) {
        uint32_t before = br_part[0].sound.preset, want = br_next_melodic_preset(before, 1);
        turn(ENC_KNOB3, 1);                                   /* (fast: no acceleration) */
        assert(br_part[0].sound.preset == want && want != before);
        text_of(2, text); assert(!strcmp(text, br_sound_name(want)));
    }
    { uint32_t before = br_part[0].sound.preset; turn(ENC_KNOB3, -1); assert(br_part[0].sound.preset == br_next_melodic_preset(before, -1)); }
    br_ui.part = BR_DRUM_PART;
    show(BR_PAGE_HOME, 4u);
    {
        /* The drum track has one engine: ENGINE names it, and a turn changes neither it nor its knobs. */
        uint32_t before = br_part[BR_DRUM_PART].sound.preset, timbre = br_part[BR_DRUM_PART].sound.timbre;
        turn(ENC_KNOB3, 1);
        assert(br_part[BR_DRUM_PART].sound.preset == before && before == BR_KIT_PLAITS && br_part[BR_DRUM_PART].sound.timbre == timbre);
        text_of(2, text); assert(!strcmp(text, br_sound_name(before)));
    }
    br_ui.part = 0u;

    /* PADS. */
    show(BR_PAGE_HOME, 4u);
    assert(!strcmp(br_control(3).label, "PADS") && br_smk_pad_mode == SMK_PADS_PUNCH);
    text_of(3, text); assert(!strcmp(text, "PUNCH"));
    turn(ENC_KNOB4, -1); assert(br_smk_pad_mode == SMK_PADS_DRUMS); text_of(3, text); assert(!strcmp(text, "DRUMS"));
    turn(ENC_KNOB4, 1); assert(br_smk_pad_mode == SMK_PADS_PUNCH);

    /* K1..K4 stay the home main knobs on the new page. */
    {
        int32_t before = br_part[0].sound.timbre;
        turn(ENC_HOME1, 1);
        assert((int32_t)br_part[0].sound.timbre > before && br_ui.screen[BR_PAGE_HOME] == 4u);
    }
    /* ... but not while the sound list is open. */
    show(BR_PAGE_SCALE, 0u);
    assert(br_sel_browse());
    {
        uint32_t timbre = br_part[0].sound.timbre, color = br_part[0].sound.color;
        turn(ENC_HOME1, 3); turn(ENC_HOME3, 3);
        assert(br_part[0].sound.timbre == timbre && br_part[0].sound.color == color);
    }
    show(BR_PAGE_HOME, 0u);

    /* The wheel: FILTER. The stored filter never moves. */
    br_smk_wheel_target = SMK_WHEEL_FILTER;
    br_master.fx.filter = 100u;
    br_smk_wheel_amount = 0u; master_fx(); assert(br_master_cached.filter == 100u);
    br_smk_wheel_amount = 64u; master_fx(); assert(br_master_cached.filter == 50u && br_master.fx.filter == 100u);
    br_smk_wheel_amount = 127u; master_fx(); assert(br_master_cached.filter == 0u && br_master.fx.filter == 100u);
    br_smk_wheel_target = SMK_WHEEL_HEAT; master_fx(); assert(br_master_cached.filter == 100u);   /* another target: untouched */

    /* HEAT: the amount towards max (with a heat type on). */
    br_master.fx.heat_type = BR_HEAT_SAT; br_master.fx.heat_amount = 40u;
    br_smk_wheel_amount = 0u; master_fx(); assert(br_master_cached.heat_amount == 40u);
    br_smk_wheel_amount = 127u; master_fx(); assert(br_master_cached.heat_amount == 127u && br_master.fx.heat_amount == 40u);
    br_smk_wheel_target = SMK_WHEEL_FILTER; master_fx(); assert(br_master_cached.heat_amount == 40u);
    br_smk_wheel_amount = 0u;

    /* TIMBRE, HARMONICS, MORPH, OSC MIX, LFO RATES: the selected track's effective sound. */
    br_ui.part = 0u;
    br_part[0].sound.timbre = 40u; br_part[0].sound.plaits_harmonics = 50u; br_part[0].sound.color = 60u; br_part[0].sound.plaits_aux = 30u;
    br_part[0].mod.lfo[0].rate = 20u; br_part[0].mod.lfo[1].rate = 90u;
    {
        static const uint32_t targets[4] = {SMK_WHEEL_TIMBRE, SMK_WHEEL_HARMONICS, SMK_WHEEL_MORPH, SMK_WHEEL_OSC_MIX};
        uint32_t base[4] = {40u, 50u, 60u, 30u};
        br_smk_wheel_target = SMK_WHEEL_FILTER; br_smk_mod_wheel[0] = 0u; rebuild(0);
        assert(br_effective_sound[0].timbre == 40u && br_effective_sound[0].plaits_harmonics == 50u &&
               br_effective_sound[0].color == 60u && br_effective_sound[0].plaits_aux == 30u);
        for (unsigned t = 0; t < 4u; ++t) {
            br_smk_wheel_target = (uint8_t)targets[t]; br_smk_mod_wheel[0] = 100u;
            br_build_effective(0);                      /* (the target change alone invalidates the cache) */
            uint32_t got[4] = {br_effective_sound[0].timbre, br_effective_sound[0].plaits_harmonics,
                               br_effective_sound[0].color, br_effective_sound[0].plaits_aux};
            for (unsigned i = 0; i < 4u; ++i)
                assert(got[i] == (i == t ? smk_wheel_toward_max(base[i], 100u) : base[i]));
            assert(br_part[0].sound.timbre == 40u);     /* the stored sound never moves */
            br_smk_mod_wheel[0] = 0u; br_build_effective(0);
            assert(br_effective_sound[0].timbre == 40u && br_effective_sound[0].color == 60u);
        }
        /* the wheel alone also invalidates it */
        br_smk_wheel_target = SMK_WHEEL_TIMBRE; br_smk_mod_wheel[0] = 0u; br_build_effective(0);
        br_smk_mod_wheel[0] = 127u; br_build_effective(0); assert(br_effective_sound[0].timbre == 127u);
        br_smk_mod_wheel[0] = 0u; br_build_effective(0); assert(br_effective_sound[0].timbre == 40u);
        /* LFO RATE targets go in through the modulation state. */
        br_smk_wheel_target = SMK_WHEEL_LFO1_RATE; br_smk_mod_wheel[0] = 64u; br_build_effective(0);
        assert(br_mod_state[0].lfo_rate_wheel[0] == smk_wheel_lfo_rate_q8(20u, 64u) && br_mod_state[0].lfo_rate_wheel[1] == 0);
        br_smk_wheel_target = SMK_WHEEL_LFO2_RATE; br_build_effective(0);
        assert(br_mod_state[0].lfo_rate_wheel[1] == smk_wheel_lfo_rate_q8(90u, 64u) && br_mod_state[0].lfo_rate_wheel[0] == 0);
        br_smk_wheel_target = SMK_WHEEL_FILTER; br_build_effective(0);
        assert(!br_mod_state[0].lfo_rate_wheel[0] && !br_mod_state[0].lfo_rate_wheel[1]);
        br_smk_mod_wheel[0] = 0u;
    }

    /* The filter cue: the wheel on FILTER shows the applied value, once, 0.8 s after the last move. */
    show(BR_PAGE_HOME, 0u);
    br_master.fx.filter = 100u; br_smk_wheel_target = SMK_WHEEL_FILTER; br_smk_wheel_amount = 0u; br_ui.filter_cue = 0u;
    br_smk_wheel_move(0u, 64u);
    assert(br_ui.filter_cue && br_smk_mod_wheel[0] == 64u && br_smk_wheel_amount == 64u && br_master.fx.filter == 100u);
    for (int i = 0; i < 30; ++i) tick();
    { char want[40], value[24]; br_filter_text(value, 50); strcpy(want, "MASTER FILTER "); strcat(want, value);
      assert(!strcmp(br_ui.message, want)); }
    br_ui.message[0] = 0; br_ui.message_until = 0;
    br_smk_wheel_target = SMK_WHEEL_HEAT; br_ui.filter_cue = 0u;
    br_smk_wheel_move(0u, 10u); assert(!br_ui.filter_cue);                 /* another target: no filter cue */
    br_smk_wheel_move(BR_DRUM_PART, 90u); assert(br_smk_wheel_amount == 90u);  /* the drum track: only the global one */
    br_smk_wheel_move(0u, 0u);

    /* The page draws on a synth track (the engine's icon follows it) and on the drum track. */
    {
        static uint16_t first[240u * 240u];
        for (unsigned part = 0; part < BR_PARTS; part += BR_DRUM_PART) {
            br_ui.part = part; show(BR_PAGE_HOME, 4u);
            for (unsigned n = 0; (br_draw_more || br_ui.redraw) && n < 400u; ++n) br_app_tick();
        }
        br_ui.part = 0u; show(BR_PAGE_HOME, 4u);
        for (unsigned n = 0; (br_draw_more || br_ui.redraw) && n < 400u; ++n) br_app_tick();
        memcpy(first, fb, sizeof first);
        turn(ENC_KNOB3, 1);
        for (unsigned n = 0; (br_draw_more || br_ui.redraw) && n < 400u; ++n) br_app_tick();
        assert(memcmp(first, fb, sizeof first));            /* a new engine: a new picture and name */
    }
    br_ui.part = 0u;
    return 0;
}
