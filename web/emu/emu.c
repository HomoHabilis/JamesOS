/* SPDX-License-Identifier: GPL-3.0-only */
/* JamesOS in a browser: the real application (firmware/src/dinghy.c) on the host platform (tests/host.c),
 * built as WebAssembly with no C library (web/emu/libc). The page presses the buttons, turns the knobs, reads
 * the 240 x 240 screen and the sound, and talks JCP to it as it would to an instrument. No hardware code is
 * part of this build.
 *
 * The configuration is the one of tests/test_pattern_arranger_ui.c: patterns, the arranger and the pattern
 * owner on the host. Build: sh web/emu/build.sh (fm1 and smk37). */
#define DINGHY_HOST 1
#define DINGHY_DEVICE_SAVE_TEST 1
#define BR_PATTERN_SONG 1
#define BR_PATTERN_OWNER_HOST 1
#define BR_PATTERN_BANK 1
#define BR_PATTERN_SNAPSHOT_MONOLITHIC_TEST 1
#define FM1_PATTERN_TICK_CLAIM 1
#define BR_MIDI_CLOCK 1
#define FM1_PATTERN_AUDIO_IRQ 1
#define main host_unused_main
#include "../../firmware/src/dinghy.c"
#undef main

#undef br_ps_select
#undef br_ps_copy_pattern
#undef br_ps_paste_pattern
#define BR_SPLIT_AUDIO 1
#include "../../firmware/src/pattern_snapshot.c"
#include "../../firmware/src/pattern_storage_codec.c"
#include "../../firmware/src/pattern_bank.c"
#include "../../firmware/src/pattern_owner.c"
#include "../../firmware/src/pattern_song.c"
#define put32 project_put32
#define get32 project_get32
#include "../../firmware/src/pattern_project.c"
#undef put32
#undef get32

#define EXPORT(name) __attribute__((export_name(#name))) name

static br_pattern_snapshot emu_slots[3];
static br_pattern_irq_publication emu_pub;
static uint8_t emu_owner_arena[20000], emu_owner_codec[9000];
static br_pattern_snapshot emu_owner_live, emu_owner_work, emu_owner_clip;
static int emu_owner_quiet(void *ctx) { (void)ctx; return !br_playing && br_diagnostic_restore_in_progress; }

static int32_t emu_block_out[2u * HALF_FRAMES];
static uint32_t emu_tick_owed;
static br_session_t emu_session_buf;
static uint8_t emu_jcp_wire[700];
static struct {
    uint32_t ms, part, page, screen, screens, playing, recording, buttons, notes, cursor, bpm, message, pattern, song_mode;
    uint32_t step[4];
    uint8_t led[FM1_LED_COUNT];
    char title[32];
    char label[4][16], text[4][24];
} emu_state_buf;

static void emu_ticks(uint32_t n) { while (n--) { ++fm1_ms; host_ticks = fm1_ms * 24000u; br_app_tick(); br_jcp_watch(); } }

/* 1 = ready. */
int EXPORT(emu_init)(void)
{
    static int ready;
    if (ready) return 1;
    if (!host_init_resources()) return 0;
    memset(host_project_flash, 0xff, sizeof host_project_flash);
    br_app_init();
    fm1_ms = 2000;
    if (!br_quiescent_transaction_begin()) return 0;
    if (!br_ps_host_init(emu_owner_arena, sizeof emu_owner_arena, &emu_owner_live, &emu_owner_work, &emu_owner_clip,
                         emu_owner_codec, sizeof emu_owner_codec, emu_owner_quiet, 0)) return 0;
    if (!br_ps_runtime_bind(&emu_pub, &emu_slots[0], &emu_slots[1], &emu_slots[2])) return 0;
    br_quiescent_transaction_end();
    br_ui.message_until = 0; br_ui.redraw = 1;
    emu_ticks(4);
    ready = 1;
    return 1;
}

/* One audio block (HALF_FRAMES stereo frames at FS), then the application's passes for that much time.
 * Returns the address of the block: 2 * HALF_FRAMES values, left and right in turn, in 16-bit range. */
static uint32_t emu_peak[8];                       /* tracks 1 to 3, the kit, drums 1 to 4: the loudest block since the last look */
int32_t *EXPORT(emu_block)(void)
{
    uint32_t p, left, right;
    memset(emu_block_out, 0, sizeof emu_block_out);
    br_audio_kit_meter_enable(1u); br_fx_meter_enable(1u);      /* the page shows a meter on every track and drum, whatever page the screen is on */
    app_audio(emu_block_out, HALF_FRAMES);
    for (p = 0u; p < BR_PARTS && p < 4u; ++p) { br_meter_peak(p, &left, &right); if (left > emu_peak[p]) emu_peak[p] = left; }
    for (p = 0u; p < BR_DRUM_LANES && p < 4u; ++p) { left = br_audio_kit_meter_read(p); if (left > emu_peak[4u + p]) emu_peak[4u + p] = left; }
    emu_tick_owed += HALF_FRAMES * 1000u;
    while (emu_tick_owed >= FS) { emu_tick_owed -= FS; emu_ticks(1); }
    return emu_block_out;
}
/* The level of every track and drum since the last call, each as lit steps of 28 (-60 dBFS to full scale): 8 bytes. */
uint8_t *EXPORT(emu_meters)(void)
{
    static uint8_t out[8];
    uint32_t k;
    for (k = 0u; k < 8u; ++k) { out[k] = (uint8_t)br_meter_segments(emu_peak[k], BR_METER_STEPS); emu_peak[k] = 0u; }
    return out;
}
uint32_t EXPORT(emu_rate)(void) { return FS; }
uint32_t EXPORT(emu_block_frames)(void) { return HALF_FRAMES; }
uint16_t *EXPORT(emu_screen)(void) { return fb; }
uint32_t EXPORT(emu_product)(void) { return BR_PRODUCT_SMK37 ? 2u : 1u; }

/* Panel. Buttons 0..13 as BTN_*, encoders as ENC_* (SMK-37: 8..11 are the home knobs), keys from the lowest. */
void EXPORT(emu_button)(uint32_t id, uint32_t down)
{
    uint32_t bit = 1u << (id & 31u);
    if (down && !(fm1_in.buttons & bit)) { fm1_in.buttons |= bit; host_pressed |= bit; }
    else if (!down && (fm1_in.buttons & bit)) { fm1_in.buttons &= ~bit; host_released |= bit; }
}
void EXPORT(emu_encoder)(uint32_t id, int32_t delta) { if (id < 12u) host_encoder[id] += delta; }
void EXPORT(emu_key)(uint32_t key, uint32_t down)
{
    uint32_t bit;
    if (key >= 27u) return;
    bit = 1u << key;
    host_note_tick[key] = host_ticks;
    if (down) { host_note_pressed |= bit & ~fm1_in.notes; fm1_in.notes |= bit; }
    else fm1_in.notes &= ~bit;
    host_note_stamped = fm1_in.notes;
}
void EXPORT(emu_midi)(uint32_t status, uint32_t d1, uint32_t d2)
{
    mq[mq_w % 64u][0] = (uint8_t)status; mq[mq_w % 64u][1] = (uint8_t)d1; mq[mq_w % 64u][2] = (uint8_t)d2;
    mq_time[mq_w % 64u] = host_ticks; mq_stamped[mq_w % 64u] = 1u;
    mq_w++;
}
/* Show a page of a track, as the mirror of an instrument does: nothing but the view changes. */
void EXPORT(emu_view)(uint32_t part, uint32_t page, uint32_t screen)
{
    if (part >= BR_PARTS || page >= BR_PAGE_COUNT) return;
    if (br_ui.part == part && br_ui.page == page && br_ui.screen[page] == screen) return;
    br_ui.part = part; br_ui.page = page;
    {
        uint32_t count = br_screen_count();
        br_ui.screen[page] = screen < count ? screen : count ? count - 1u : 0u;
    }
    br_ui.redraw = 1;
}

/* JCP: put the bytes between F0 and F7 at emu_jcp_buffer(), call emu_jcp(length); the answer (a whole SysEx
 * message, F0 .. F7) is at emu_jcp_reply() and the call returns its length (0: no answer). */
uint8_t *EXPORT(emu_jcp_buffer)(void) { return emu_jcp_wire; }
uint8_t *EXPORT(emu_jcp_reply)(void) { return jcp_host_out; }
/* A notice the instrument sent by itself (a whole SysEx message): its length, and its bytes at emu_jcp_notice_at(). 0: none waiting. */
static const uint8_t *emu_notice;
uint32_t EXPORT(emu_jcp_notice)(void) { return jcp_host_notice_take(&emu_notice); }
const uint8_t *EXPORT(emu_jcp_notice_at)(void) { return emu_notice; }
uint32_t EXPORT(emu_jcp)(uint32_t n)
{
    jcp_host_len = 0u;
    if (n > sizeof emu_jcp_wire || br_jcp_frame(emu_jcp_wire, n) != 1) return 0u;
    return jcp_host_len;
}

/* The session record (what SAVE keeps): emu_session() is the buffer, emu_session_size() bytes long. */
uint8_t *EXPORT(emu_session)(void) { return (uint8_t *)&emu_session_buf; }
uint32_t EXPORT(emu_session_size)(void) { return sizeof emu_session_buf; }
int EXPORT(emu_capture)(void) { return br_capture(&emu_session_buf); }
int EXPORT(emu_restore)(void)
{
    uint32_t part = br_ui.part, page = br_ui.page, screen = br_ui.screen[br_ui.page];
    int ok;
    if (br_playing) return 0;
    if (!br_quiescent_transaction_begin()) return 0;
    ok = br_restore(&emu_session_buf);
    br_quiescent_transaction_end();
    br_ui.part = part < BR_PARTS ? part : 0u; br_ui.page = page; br_ui.screen[page] = screen;
    br_ui.message_until = fm1_ms; br_ui.redraw = 1;
    return ok;
}

void *EXPORT(emu_state)(void)
{
    uint32_t k;
    emu_state_buf.ms = fm1_ms;
    emu_state_buf.part = br_ui.part; emu_state_buf.page = br_ui.page; emu_state_buf.screen = br_ui.screen[br_ui.page];
    emu_state_buf.screens = br_screen_count();
    emu_state_buf.playing = br_playing; emu_state_buf.recording = br_recording;
    emu_state_buf.buttons = fm1_in.buttons; emu_state_buf.notes = fm1_in.notes;
    emu_state_buf.cursor = br_ui.cursor;
    for (k = 0; k < 4u && k < BR_PARTS; ++k) emu_state_buf.step[k] = br_step_pos[k];
    emu_state_buf.bpm = br_bpm;
    emu_state_buf.message = br_ui.message[0] && (int32_t)(br_ui.message_until - fm1_ms) > 0;
    emu_state_buf.pattern = br_ps_state.active; emu_state_buf.song_mode = br_ps_state.mode;
    memcpy(emu_state_buf.led, host_led_level_state, sizeof emu_state_buf.led);
    for (k = 0; k < 4u; ++k) {
        br_control_t c = br_control(k);
        char value[24] = "";
        br_control_text(k, &c, value);
        strncpy(emu_state_buf.label[k], c.label ? c.label : "", sizeof emu_state_buf.label[k] - 1u);
        strncpy(emu_state_buf.text[k], value, sizeof emu_state_buf.text[k] - 1u);
    }
    return &emu_state_buf;
}

/* Draw now (the application draws at 24 frames a second on its own). */
void EXPORT(emu_draw)(void) { br_ui.redraw = 1; br_draw(); br_leds(); }

/* Another page of the instrument, drawn without leaving the page that is shown: for a wall of live screens.
 * Returns the address of a 240 x 240 picture (as emu_screen), or 0 if there is no such screen. */
static uint16_t emu_gallery_fb[240 * 240];
uint16_t *EXPORT(emu_gallery)(uint32_t part, uint32_t lane, uint32_t page, uint32_t screen)
{
    jcp_saved_t saved;
    uint32_t count, old, message_until = br_ui.message_until;
    if (part >= BR_PARTS || lane >= BR_DRUM_LANES || page >= BR_PAGE_COUNT) return 0;
    old = br_ui.page; br_ui.page = page; count = br_screen_count(); br_ui.page = old;
    if (screen >= count) return 0;
    jcp_enter(&saved, part, lane, page, screen);
    br_ui.message_until = fm1_ms;                /* no message over the picture */
    br_ui.redraw = 1; br_draw();
    memcpy(emu_gallery_fb, fb, sizeof emu_gallery_fb);
    jcp_leave(&saved, page, 1u);
    br_ui.message_until = message_until;
    br_ui.redraw = 1; br_draw();
    return emu_gallery_fb;
}
/* How many screens a page has for a track (0: none). */
uint32_t EXPORT(emu_screens)(uint32_t part, uint32_t page)
{
    uint32_t count, old_page = br_ui.page, old_part = br_ui.part;
    if (part >= BR_PARTS || page >= BR_PAGE_COUNT) return 0u;
    br_ui.page = page; br_ui.part = part; count = br_screen_count(); br_ui.page = old_page; br_ui.part = old_part;
    return count;
}

/* Names and colours the page shows, from the firmware's own tables. Texts are zero-ended. */
static char emu_text_buf[32];
const char *EXPORT(emu_condition_text)(uint32_t value) { emu_text_buf[0] = 0; br_step_condition_text(emu_text_buf, value); return emu_text_buf; }
uint32_t EXPORT(emu_condition_count)(void) { return BR_STEP_COND_COUNT; }
const char *EXPORT(emu_preset_name)(uint32_t preset) { return br_preset_name(preset); }
uint32_t EXPORT(emu_preset_count)(void) { return BR_PRESET_COUNT; }
uint32_t EXPORT(emu_preset_allowed)(uint32_t part, uint32_t preset) { return br_preset_allowed_on_part(part, preset) ? 1u : 0u; }
uint32_t EXPORT(emu_preset_of)(uint32_t part) { return part < BR_PARTS ? br_part[part].sound.preset : 0u; }
/* RGB565 as the screen has it: parts 0..3, then the global colour. */
uint32_t EXPORT(emu_color)(uint32_t part) { return part < BR_PARTS ? br_track_color(part) : BR_GLOBAL_ACC; }
