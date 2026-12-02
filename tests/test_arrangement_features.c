/* Arrangement features through the real app loop, owner, publication mailbox and audio
 * render (host only): recovery from a bar-clock error with no switch in flight, the control
 * protocol's start-at-block, and (later steps) the block fill
 * span, block mutes and the SONG sources. */
#define DINGHY_HOST 1
#define BR_PATTERN_TRANSITION_TEST 1
#define BR_PATTERN_TEST_IRQ_TRACK 1
#define DINGHY_DEVICE_SAVE_TEST 1
#define BR_PATTERN_SONG 1
#define BR_PATTERN_OWNER_HOST 1
#define BR_PATTERN_BANK 1
#define BR_PATTERN_SNAPSHOT_MONOLITHIC_TEST 1
#define FM1_PATTERN_TICK_CLAIM 1
#define BR_MIDI_CLOCK 1
#define FM1_PATTERN_AUDIO_IRQ 1
#define main host_unused_main
#include "../firmware/src/dinghy.c"
#undef main
#include <assert.h>
#include <stdio.h>

#undef br_ps_select
#undef br_ps_copy_pattern
#undef br_ps_paste_pattern
#define BR_SPLIT_AUDIO 1
#include "../firmware/src/pattern_snapshot.c"
#include "../firmware/src/pattern_storage_codec.c"
#include "../firmware/src/pattern_bank.c"
#include "../firmware/src/pattern_owner.c"
#include "../firmware/src/pattern_song.c"
#define put32 project_put32
#define get32 project_get32
#include "../firmware/src/pattern_project.c"
#undef put32
#undef get32

static br_pattern_snapshot slots[3];
static br_pattern_irq_publication pub;
#ifndef TEST_PATTERN_ARENA_BYTES
#define TEST_PATTERN_ARENA_BYTES 8432u
#endif
static uint8_t owner_arena[TEST_PATTERN_ARENA_BYTES], owner_codec[9000];
static br_pattern_snapshot owner_live, owner_work, owner_clip;
static int owner_quiet(void *ctx) { (void)ctx; return !br_playing && br_diagnostic_restore_in_progress; }
static void ui_tick(void) { ++fm1_ms; br_app_tick(); }
static void button(unsigned b)
{
    fm1_in.buttons |= 1u << b; host_pressed |= 1u << b; ui_tick();
    fm1_in.buttons &= ~(1u << b); host_released |= 1u << b; ui_tick();
}
static void note_tap(unsigned k)
{
    fm1_in.notes |= 1u << k; host_note_pressed |= 1u << k; ui_tick();
    fm1_in.notes &= ~(1u << k); ui_tick();
}

/* One audio block, then one pass of the app loop (as the device interleaves them). */
static uint64_t energy;
static unsigned blocks, allow_error;
static void step(void)
{
    int32_t out[BR_BLOCK * 2u] = {0};
    assert(app_audio(out, BR_BLOCK) == FM1_AUDIO_RENDER_OK);
    if (!allow_error) assert(!br_pattern_host_error);
    for (unsigned i = 0; i < BR_BLOCK * 2u; ++i) energy += (uint64_t)(out[i] < 0 ? -(int64_t)out[i] : out[i]);
    ++blocks;
    ui_tick();
}
/* Pattern k plays note 50 + k on track 1, step 1 of 16. */
static unsigned playing_note(void)
{
    return br_seq_note[0] >= 50u && br_seq_note[0] < 50u + FM1_PATTERN_COUNT ? br_seq_note[0] - 50u : 99u;
}
/* Run until `bars` more bar lines have passed (or the transport stops); for each bar
 * record the block, the active pattern and the pattern heard (track 1's note). */
typedef struct { unsigned block, active, heard, switched; uint64_t energy; } bar_log;
static unsigned run_bars(unsigned bars, bar_log *log)
{
    unsigned n = 0, start = br_pattern_irq_bar_count(), at = start, guard = 0;
    uint64_t e0 = energy;
    log[0].block = br_ps_state.song_position; log[0].active = br_ps_state.active; log[0].heard = playing_note();
    while (br_playing && at - start < bars) {
        step();
        assert(++guard < 200000u);
        /* The bar count moves in the block that plays the new bar's first step. */
        if (br_pattern_irq_bar_count() == at && log[n].heard == 99u) log[n].heard = playing_note();
        if (br_pattern_irq_bar_count() != at) {
            log[n].energy = energy - e0; e0 = energy;
            at = br_pattern_irq_bar_count();
            ++n;
            /* A switch is consumed by audio exactly at the bar line: the gate is
             * up in the block that crossed it. */
            log[n].switched = br_pattern_irq_edits_blocked();
            /* Let the switch finish (and the playhead follow), then sample. */
            for (unsigned i = 0; i < 8u && br_playing; ++i) step();
            if (at - start >= bars) break;
            if (!br_playing) return n;      /* stopped at this bar line (song end) */
            log[n].block = br_ps_state.song_position; log[n].active = br_ps_state.active; log[n].heard = playing_note();
        }
    }
    if (!br_playing && at - start < bars) { log[n].energy = energy - e0; ++n; }
    return n;
}
static void print_log(const char *name, const bar_log *log, unsigned n)
{
    printf("%s:", name);
    for (unsigned i = 0; i < n; ++i) printf(" [b%u p%u heard %u]", log[i].block, log[i].active, log[i].heard);
    printf("\n");
}
static void expect_patterns(const bar_log *log, unsigned n, const unsigned *want, unsigned count)
{
    if (n != count) { fprintf(stderr, "bars: got %u want %u\n", n, count); assert(0); }
    for (unsigned i = 0; i < n; ++i) {
        if (log[i].active != want[i] || log[i].heard != want[i]) {
            fprintf(stderr, "bar %u: active %u heard %u want %u\n", i, log[i].active, log[i].heard, want[i]); assert(0);
        }
        assert(log[i].energy > 0u);
        if (i && log[i].switched != (want[i] != want[i - 1])) {
            fprintf(stderr, "bar %u: switch at bar line %u, want %u\n", i, log[i].switched, want[i] != want[i - 1]); assert(0);
        }
    }
}
static void select_stopped(unsigned k)
{
    assert(!br_playing && br_quiescent_transaction_begin());
    assert(br_ps_select(k));
    br_quiescent_transaction_end();
}
static int session_valid(const uint8_t *p, size_t n, void *ctx) { (void)ctx; return n == FM1_PROJECT_SESSION && p[0] == 0x5a; }

static void fill_pattern(unsigned index)
{
    for (unsigned p = 0; p < BR_PARTS; ++p) {
        br_part[p].length = 16; br_part[p].division = 1;
        memset((void *)br_part[p].step, 0, sizeof br_part[p].step);
    }
    for (unsigned i = 0; i < 16; ++i) {
        br_part[BR_DRUM_PART].step[i] = (i % 4u == 0u ? 1u : 0u) | (index && i % 4u == 2u ? 2u : 0u) | (index && i % 2u ? 4u : 0u);
        for (unsigned l = 0; l < BR_DRUM_LANES; ++l) {
            br_seq_kit_velocity[i][l] = 100u; br_seq_kit_length[i][l] = 16u;
            br_seq_kit_note[i][l] = 255u; br_seq_kit_pitch[i][l] = 60u;
            br_seq_kit_condition[i][l] = 0u; br_seq_kit_micro[i][l] = 0;
        }
        for (unsigned p = 0; p < BR_SYNTH_PARTS; ++p) {
            if (index && i % 4u == p) br_part[p].step[i] = BR_NOTE_STEP(50u + p * 7u, 100u);
            br_seq_synth_velocity[p][i] = 255u; br_seq_synth_length[p][i] = 16u;
            br_seq_synth_condition[p][i] = 0u; br_seq_synth_micro[p][i] = 0;
        }
    }
}
static void next_boundary(void)
{
    unsigned guard = 0;
    unsigned bars = br_pattern_irq_bar_count();
    /* Up to, not including, the block that holds the next bar line. */
    while (!fm1_pattern_bar_internal(br_global_beat, br_metro_frames, br_tempo_quarter_frames(), BR_BLOCK)) { step(); assert(++guard < 100000u); }
    (void)bars;
}
static void begin(void)
{
    button(BTN_PLAY);
    for (unsigned i = 0; i < 4u; ++i) step();   /* the first step's note still sounds */
    assert(br_playing && br_ps_state.song_enabled);
}
static void stop(void)
{
    button(BTN_PLAY);
    for (unsigned i = 0; i < 20u; ++i) step();
    assert(!br_playing && !br_ps_state.song_enabled && br_ps_state.queued == FM1_PATTERN_NONE);
}

static void mark_pattern(unsigned k)
{
    select_stopped(k); fill_pattern(1);
    br_part[0].step[0] = BR_NOTE_STEP(50u + k, 100u);
}
static void run_until_stopped(unsigned limit)
{
    for (unsigned i = 0; i < limit && br_playing; ++i) step();
}
/* The control protocol's TRANSPORT command, as a client sends it. */
static unsigned jcp_transport(const uint8_t *body, unsigned n)
{
    uint8_t frame[16] = {0xF0u, 0x7Du, 0x4Au, 0x43u}; unsigned at = 4u;
    (void)frame; (void)at; (void)body; (void)n;
    return 0u;
}
int main(void)
{
    fm1_pattern_song *s = &br_ps_state;
    br_app_init(); fm1_ms = 2000; br_bpm = 240;
    for (unsigned p = 0; p < BR_SYNTH_PARTS; ++p) br_load_preset(p, BR_FIRST_PLAITS);
    br_load_preset(BR_DRUM_PART, BR_KIT_PLAITS);
    assert(br_quiescent_transaction_begin());
    assert(br_ps_host_init(owner_arena, sizeof owner_arena, &owner_live, &owner_work, &owner_clip, owner_codec, sizeof owner_codec, owner_quiet, 0));
    assert(br_ps_runtime_bind(&pub, &slots[0], &slots[1], &slots[2]));
    br_quiescent_transaction_end();
    fill_pattern(0); br_part[0].step[0] = BR_NOTE_STEP(50u, 100u);
    mark_pattern(1); mark_pattern(2); mark_pattern(3); select_stopped(0);
    (void)jcp_transport;

    /* 1. A bar-clock error with no switch in flight stops the transport, is reported and cleared;
     *    the next start works and patterns switch again. */
    assert(fm1_arr_clear(s) == FM1_ARR_OK);
    assert(fm1_arr_set_mode(s, FM1_SONG_MODE_SONG) == FM1_ARR_OK);
    assert(fm1_arr_set_end(s, FM1_SONG_END_STOP) == FM1_ARR_OK);
    for (unsigned i = 0; i < 4u; ++i) assert(fm1_arr_insert(s, i, i, 1) == FM1_ARR_OK);
    /* PATTERN mode: nothing is queued, so only the idle check can see the error. */
    assert(fm1_arr_set_mode(s, FM1_SONG_MODE_PATTERN) == FM1_ARR_OK);
    button(BTN_PLAY); for (unsigned i = 0; i < 12u; ++i) step();
    assert(br_playing && !s->song_enabled && s->queued == FM1_PATTERN_NONE);
    br_pattern_host_error = 1u; allow_error = 1u;
    for (unsigned i = 0; i < 40u; ++i) step();
    assert(!br_playing);
    assert(!br_pattern_irq_error());
    allow_error = 0u;
    assert(fm1_arr_set_mode(s, FM1_SONG_MODE_SONG) == FM1_ARR_OK);
    {
        static const unsigned want[] = {0, 1, 2, 3};
        bar_log log[8]; unsigned n;
        select_stopped(0);
        begin(); n = run_bars(4, log); print_log("after an idle fault", log, n);
        expect_patterns(log, n, want, 4);
        run_until_stopped(4000u); assert(!br_playing);
    }
    puts("idle bar-clock error: stopped, cleared, song plays again");

    /* 2. Start at a block: the engine entry (what the control protocol calls)... */
    assert(br_arranger_play(4) == FM1_ARR_RANGE);
    assert(br_arranger_play(2) == FM1_ARR_OK);
    for (unsigned i = 0; i < 40u && !br_playing; ++i) step();
    assert(br_playing && s->song_enabled && s->song_position == 2u && s->active == 2u);
    {
        static const unsigned want[] = {2, 3};
        bar_log log[8]; unsigned n = run_bars(2, log); print_log("from block 3", log, n);
        expect_patterns(log, n, want, 2);
        run_until_stopped(4000u); assert(!br_playing);
    }
    /* PLAY itself still starts the song at its first block, wherever the cursor is (the arranger
     * screen's own test holds that rule). */
    br_ui.page = BR_PAGE_PS; br_arr.cursor = 2u * 2u + 1u; button(BTN_PLAY);
    for (unsigned i = 0; i < 40u && !br_playing; ++i) step();
    assert(br_playing && s->song_position == 0u); stop();
    br_ui.page = BR_PAGE_HOME;
    puts("start at a block: the engine entry the control protocol uses");

    /* 3. The arrangement record: block settings survive pack and unpack; an envelope v6 record
     *    (the first 80 bytes) reads with the settings zero; out-of-range settings are refused. */
    {
        uint8_t rec[FM1_SONG_RECORD_BYTES], again[FM1_SONG_RECORD_BYTES];
        fm1_pattern_song t;
        assert(fm1_arr_set_block(s, 1, FM1_ARR_MUTE, 0x55) == FM1_ARR_OK);
        assert(fm1_arr_set_block(s, 1, FM1_ARR_FILL, 3) == FM1_ARR_OK);
        assert(fm1_arr_set_block(s, 1, FM1_ARR_SONG_A, 127) == FM1_ARR_OK);
        assert(fm1_arr_set_block(s, 2, FM1_ARR_SONG_B, 9) == FM1_ARR_OK);
        assert(fm1_arr_set_block(s, 1, FM1_ARR_MUTE, 0x80) == FM1_ARR_RANGE);
        assert(fm1_arr_set_block(s, 1, FM1_ARR_FILL, 4) == FM1_ARR_RANGE);
        assert(fm1_arr_set_block(s, 1, FM1_ARR_SONG_B, 128) == FM1_ARR_RANGE);
        assert(fm1_arr_set_block(s, 4, FM1_ARR_FILL, 1) == FM1_ARR_RANGE);
        fm1_arr_pack(s, rec);
        t = *s; assert(fm1_arr_clear(&t) == FM1_ARR_OK && fm1_arr_unpack(&t, rec));
        fm1_arr_pack(&t, again); assert(!memcmp(rec, again, sizeof rec));
        assert(fm1_arr_get_block(&t, 1, FM1_ARR_MUTE) == 0x55u && fm1_arr_get_block(&t, 1, FM1_ARR_FILL) == 3u &&
               fm1_arr_get_block(&t, 1, FM1_ARR_SONG_A) == 127u && fm1_arr_get_block(&t, 2, FM1_ARR_SONG_B) == 9u);
        /* Inserting and removing blocks carries the settings with their block. */
        assert(fm1_arr_insert(&t, 0, 3, 2) == FM1_ARR_OK && fm1_arr_get_block(&t, 2, FM1_ARR_FILL) == 3u &&
               fm1_arr_get_block(&t, 0, FM1_ARR_FILL) == 0u);
        assert(fm1_arr_remove(&t, 0) == FM1_ARR_OK && fm1_arr_get_block(&t, 1, FM1_ARR_FILL) == 3u);
        /* v6: the first 80 bytes alone. */
        t = *s; assert(fm1_arr_unpack_v6(&t, rec));
        assert(t.song_length == 4u && t.entry[1].pattern == 1u && !fm1_arr_get_block(&t, 1, FM1_ARR_MUTE) &&
               !fm1_arr_get_block(&t, 1, FM1_ARR_FILL) && !fm1_arr_get_block(&t, 1, FM1_ARR_SONG_A));
        /* Not canonical: a setting on an unused block, or the spare mute bit. */
        memcpy(again, rec, sizeof rec); again[FM1_SONG_RECORD_V6_BYTES + 3u * 10u] = 1u;
        t = *s; assert(!fm1_arr_unpack(&t, again));
        memcpy(again, rec, sizeof rec); again[FM1_SONG_RECORD_V6_BYTES] = 0x80u;
        t = *s; assert(!fm1_arr_unpack(&t, again));
    }
    puts("arrangement record: block settings round trip, v6 reads, bad records refused");

    /* 4. Fill span, mutes and SONG values follow the playhead on the bar line.
     *    Pattern 1: drum lane 4 hits step 1 only in a fill (FILL); lane 2's four hits rest in a fill
     *    (NOT FILL). Block 1 = pattern 1 for 3 bars, fill on the last bar, SONG A 127.
     *    Block 2 = pattern 2 for 1 bar, track 1 and drum lane 1 muted, SONG B 64. */
    select_stopped(1);
    br_part[BR_DRUM_PART].step[0] |= 8u; br_seq_kit_condition[0][3] = BR_STEP_COND_FILL;
    for (unsigned i = 2u; i < 16u; i += 4u) br_seq_kit_condition[i][1] = BR_STEP_COND_NOT_FILL;
    select_stopped(0);
    assert(fm1_arr_clear(s) == FM1_ARR_OK);
    assert(fm1_arr_insert(s, 0, 1, 3) == FM1_ARR_OK && fm1_arr_insert(s, 1, 2, 1) == FM1_ARR_OK);
    assert(fm1_arr_set_block(s, 0, FM1_ARR_FILL, 1) == FM1_ARR_OK && fm1_arr_set_block(s, 0, FM1_ARR_SONG_A, 127) == FM1_ARR_OK);
    assert(fm1_arr_set_block(s, 1, FM1_ARR_MUTE, 1u | 1u << 3) == FM1_ARR_OK && fm1_arr_set_block(s, 1, FM1_ARR_SONG_B, 64) == FM1_ARR_OK);
    /* Track 1 patches SONG A to LEVEL. */
    br_part[0].mod.route[BR_ROUTES].source = BR_SOURCE_SONG_A; br_part[0].mod.route[BR_ROUTES].target = BR_TARGET_LEVEL;
    br_part[0].mod.route[BR_ROUTES].amount = 60; br_part[0].mod.route[BR_ROUTES].enabled = 1u;
    br_part[0].sound.level = 40u; br_part[0].revision += 2u;
    select_stopped(1);
    {
        unsigned kick_hits[5] = {0}, kick_end, fill_hits[5] = {0}, rest_hits[5] = {0}, muted[5] = {0}, lane_off[5] = {0}, seen[5] = {0};
        int32_t song_a[5] = {0}, song_b[5] = {0}; uint32_t level[5] = {0};
        unsigned start, bar = 0, guard = 0, base_level;
        memset(br_pattern_test_hits, 0, sizeof br_pattern_test_hits);
        button(BTN_PLAY);
        start = br_pattern_irq_bar_count();
        while (br_playing && bar < 4u) {
            unsigned f0 = br_pattern_test_hits[BR_DRUM_PART][3], r0 = br_pattern_test_hits[BR_DRUM_PART][1];
            unsigned k0 = br_pattern_test_hits[BR_DRUM_PART][0];
            step(); assert(++guard < 200000u);
            bar = br_pattern_irq_bar_count() - start; if (bar > 4u) bar = 4u;
            fill_hits[bar] += br_pattern_test_hits[BR_DRUM_PART][3] - f0;
            kick_hits[bar] += br_pattern_test_hits[BR_DRUM_PART][0] - k0;
            rest_hits[bar] += br_pattern_test_hits[BR_DRUM_PART][1] - r0;
            if (++seen[bar] == 120u) {             /* well inside the bar */
                muted[bar] = br_cached_sound[0].mute; lane_off[bar] = !br_cached_lane[BR_DRUM_PART][0];
                song_a[bar] = br_song_value[0]; song_b[bar] = br_song_value[1];
                level[bar] = br_effective_sound[0].level;
            }
        }
        for (unsigned i = 0; i < 4u; ++i)
            printf("bar %u: fill hits %u, not-fill hits %u, track 1 muted %u, lane 1 off %u, SONG A %d B %d, level %u\n",
                   i + 1u, fill_hits[i], rest_hits[i], muted[i], lane_off[i], (int)song_a[i], (int)song_b[i], (unsigned)level[i]);
        assert(fill_hits[0] == 0u && fill_hits[1] == 0u && fill_hits[2] == 1u);     /* step 1 of the fill bar is not missed */
        assert(rest_hits[0] == 4u && rest_hits[1] == 4u && rest_hits[2] == 0u);
        assert(rest_hits[3] == 4u);                                                 /* pattern 2 has no conditions */
        assert(!muted[0] && !muted[2] && muted[3] && !lane_off[2] && lane_off[3]);
        assert(song_a[0] == 32767 && song_a[2] == 32767 && song_a[3] == 0 && song_b[0] == 0);
        assert(song_b[3] == (int32_t)(64u * 32767u / 127u));
        assert(level[0] > level[3]);                                                /* the patch lifts LEVEL while SONG A is up */
        kick_end = br_pattern_test_hits[BR_DRUM_PART][0];
        for (unsigned i = 0; i < 4000u && br_playing; ++i) step();
        assert(!br_playing);
        for (unsigned i = 0; i < 120u; ++i) step();
        /* The song stops on its last bar line: the last pattern's first step does not sound again. */
        printf("kick hits per bar %u %u %u %u, at or after the end %u\n", kick_hits[0], kick_hits[1], kick_hits[2], kick_hits[3],
               kick_hits[4] + br_pattern_test_hits[BR_DRUM_PART][0] - kick_end);
        assert(kick_hits[3] == 4u && !kick_hits[4] && br_pattern_test_hits[BR_DRUM_PART][0] == kick_end);
        assert(!s->song_enabled && s->song_position == 1u);
        /* Out of the song everything is released. */
        printf("after the song: live %x take %u next %x mute %u A %d B %d\n", (unsigned)br_song_live, (unsigned)br_song_take, (unsigned)br_song_next, (unsigned)br_cached_sound[0].mute, (int)br_song_value[0], (int)br_song_value[1]);
        assert(!br_song_live && !br_cached_sound[0].mute && br_song_value[0] == 0 && br_song_value[1] == 0);
        base_level = br_effective_sound[0].level; (void)base_level;
    }
    puts("fill span, block mutes and SONG A/B follow the playhead on the bar line");

    /* 4b. The same with the foreground holding the claim across the bar lines, as the instrument's
     *     main loop does for its whole pass: the swap waits, but no step of the outgoing pattern
     *     sounds in between, the block state is on time, and the song still ends on its bar line. */
    select_stopped(1);
    {
        unsigned kicks[6] = {0}, start, bar = 0, guard = 0, held = 0, late0 = br_pattern_irq_late_count();
        button(BTN_PLAY);
        start = br_pattern_irq_bar_count();
        while (br_playing && guard < 200000u) {
            unsigned k0 = br_pattern_test_hits[BR_DRUM_PART][0];
            int32_t out[BR_BLOCK * 2u] = {0};
            int near = fm1_pattern_bar_internal(br_global_beat, br_metro_frames, br_tempo_quarter_frames(), BR_BLOCK);
            ++guard;
            if (near || held) {
                /* Three audio blocks with the claim held, starting with the one that holds the bar line. */
                if (!held) { assert(br_pattern_irq_foreground_claim()); held = 3u; }
                assert(app_audio(out, BR_BLOCK) == FM1_AUDIO_RENDER_OK); assert(!br_pattern_host_error);
                if (!--held) { br_pattern_irq_foreground_release(); ui_tick(); }
            } else step();
            bar = br_pattern_irq_bar_count() - start; if (bar > 5u) bar = 5u;
            kicks[bar] += br_pattern_test_hits[BR_DRUM_PART][0] - k0;
        }
        if (held) br_pattern_irq_foreground_release();
        for (unsigned i = 0; i < 60u; ++i) step();
        printf("claim held over every bar line: kicks per bar %u %u %u %u, after the end %u, late blocks %u\n",
               kicks[0], kicks[1], kicks[2], kicks[3], kicks[4] + kicks[5], (unsigned)(br_pattern_irq_late_count() - late0));
        assert(!br_playing && br_pattern_irq_late_count() != late0);
        assert(kicks[0] + kicks[1] + kicks[2] + kicks[3] == 16u && !(kicks[4] + kicks[5]));
        assert(!s->song_enabled && !strcmp(br_ui.message, "SONG END"));
    }
    puts("claim held across bar lines: no double trigger, song ends on the bar line");

    /* 4c. A song that starts on a muted block: the mute is in force for the very first audio block,
     *     before the block's first step. */
    select_stopped(2);
    assert(fm1_arr_clear(s) == FM1_ARR_OK && fm1_arr_insert(s, 0, 2, 2) == FM1_ARR_OK);
    assert(fm1_arr_set_block(s, 0, FM1_ARR_MUTE, 1u | 1u << 3) == FM1_ARR_OK && fm1_arr_set_block(s, 0, FM1_ARR_SONG_A, 127) == FM1_ARR_OK);
    assert(!br_cached_sound[0].mute && br_cached_lane[BR_DRUM_PART][0]);
    button(BTN_PLAY);
    {
        int32_t out[BR_BLOCK * 2u] = {0};
        unsigned k0 = br_pattern_test_hits[BR_DRUM_PART][0];
        assert(app_audio(out, BR_BLOCK) == FM1_AUDIO_RENDER_OK);       /* the first playing block, no foreground pass after it */
        assert(br_playing && br_pattern_test_hits[BR_DRUM_PART][0] == k0 + 1u);   /* its first step has fired */
        assert((br_song_live & 0x7Fu) == (1u | 1u << 3) && br_cached_sound[0].mute && !br_cached_lane[BR_DRUM_PART][0]);
    }
    for (unsigned i = 0; i < 4000u && br_playing; ++i) step();
    for (unsigned i = 0; i < 120u; ++i) step();
    assert(!br_playing && !br_cached_sound[0].mute);
    puts("a song starting on a muted block: muted from its first step");

    /* 5. Tempo-synced LFOs: LFO 1 of track 1 on 1 BAR, the global LFO on 2 BARS. At every bar line
     *    the 1-bar LFO is at the start of its cycle; the 2-bar one is at the start or the middle;
     *    a free LFO is not moved. Stopped, a synced LFO keeps running. */
    {
        unsigned start, bar, guard = 0, lines = 0;
        uint32_t free_before, stopped_a, stopped_b;
        br_part_pending[0].lfo_sync[0] = 1u; br_part_pending[0].lfo_division[0] = 7u;
        br_global_lfo_sync_div = 9u + 1u;
        assert(br_lfo_sync_sixteenths(7u) == 16u && br_lfo_sync_sixteenths(9u) == 32u && br_lfo_sync_sixteenths(15u) == 256u);
        assert(fm1_arr_set_mode(s, FM1_SONG_MODE_PATTERN) == FM1_ARR_OK);
        button(BTN_PLAY); for (unsigned i = 0; i < 4u; ++i) step();
        assert(br_playing);
        start = bar = br_pattern_irq_bar_count();
        while (lines < 4u) {
            uint32_t one, two;
            step(); assert(++guard < 200000u);
            if (br_pattern_irq_bar_count() == bar) continue;
            bar = br_pattern_irq_bar_count(); ++lines;
            one = br_mod_state[0].phase[0] >> 20; two = br_global_lfo_state.phase[0] >> 20;   /* 12 bits of phase */
            printf("bar line %u: 1 BAR phase %u/4096, 2 BARS phase %u/4096\n", bar - start, (unsigned)one, (unsigned)two);
            assert(one < 64u || one > 4032u);                    /* within about 1.5 % of the cycle start */
            assert(two < 64u || two > 4032u || (two > 1984u && two < 2112u));
        }
        free_before = br_mod_state[0].phase[1];
        step(); assert(br_mod_state[0].phase[1] != free_before);            /* LFO 2 runs free */
        button(BTN_PLAY); for (unsigned i = 0; i < 20u; ++i) step(); assert(!br_playing);
        stopped_a = br_mod_state[0].phase[0]; for (unsigned i = 0; i < 20u; ++i) step(); stopped_b = br_mod_state[0].phase[0];
        assert(stopped_a != stopped_b);
        br_part_pending[0].lfo_sync[0] = 0u; br_global_lfo_sync_div = 0u;
    }
    puts("tempo-synced LFOs: locked to the bar while playing, running on when stopped");
    return 0;
}
