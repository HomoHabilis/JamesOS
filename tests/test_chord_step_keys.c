/* Chord steps built from the keys: pitch keys pressed while a tonal step is held (SMK-37 keybed keys,
 * FM-1 white and black keys once the hold is an edit). First key of a hold makes one note, further keys toggle
 * notes in the chord, each shows its notes, and the NOTE label carries "+N". On the FM-1, EDIT during the
 * edit (CHORD on the SMK-37, the same button) turns the knobs into CHORD, EXTEND, VOICING and SPREAD
 * (smk37_chord.h). Host only. */
#define DINGHY_HOST 1
#define main host_unused_main
#include "../firmware/src/dinghy.c"
#undef main
#include <assert.h>
#include <stdio.h>
#include <string.h>

static uint32_t W[8];       /* white key indices, ascending, none equal to the hold key */
static uint32_t held_key;

static uint32_t key_note(uint32_t key) { return (uint32_t)(53 + (int32_t)key + 12 * br_ui.octave); }
#if !BR_PRODUCT_SMK37
static void pitch(uint32_t key) { br_step_other_key(key); }
#endif
static void hold(uint32_t step_key)
{
    br_step_press_begin(step_key, 1, 0);
    assert(br_step_press_pending());
#if !BR_PRODUCT_SMK37
    br_ui.step_edit_active = 1u;        /* the hold has become an edit (A8/A10) */
#endif
}
static uint32_t notes_now(uint8_t n[BR_STEP_CHORD_NOTES]) { return br_step_chord_notes(0u, br_ui.step_press_step, n); }
static void expect_msg(const char *want)
{
    if (strcmp(br_ui.message, want)) { printf("message \"%s\" want \"%s\"\n", br_ui.message, want); assert(0); }
}
static void label(char *text)
{
    br_control_t c = br_control(0u);
    br_control_text(0u, &c, text);
}

int main(void)
{
    uint8_t n[BR_STEP_CHORD_NOTES];
    char text[40], want[40], name[16];
    uint32_t i, count = 0u, step;
    br_app_init();
    br_ui.octave = 0; br_ui.part = 0u; br_ui.page = BR_PAGE_SEQ; br_ui.screen[BR_PAGE_SEQ] = 0u;
    held_key = 0u;
    for (i = 1u; i < 27u && count < 8u; ++i) if (!br_black_key(i)) W[count++] = i;
    assert(count == 8u);
    br_step_trigger_toggle(0u, br_key_place(held_key), 0u, 0u, 0u);
    hold(held_key); step = br_ui.step_press_step;
    assert(br_step_active(0u, step, 0u, 0u));

#if !BR_PRODUCT_SMK37   /* FM-1 key toggles; the SMK-37 keybed's chord groups: tests/test_smk_step_entry.c */
    /* An old chord is replaced by the first key of the hold. */
    br_part[0].step[step] = br_chord_word_single(br_part[0].step[step], 40u);
    assert(br_step_chord_toggle(0u, step, 44u) == BR_CHORD_ADDED && br_step_chord_toggle(0u, step, 47u) == BR_CHORD_ADDED);
    assert(notes_now(n) == 3u);
    pitch(W[2]);
    assert(notes_now(n) == 1u && n[0] == key_note(W[2]) && br_ui.step_edit_active);
    br_note_text(name, (int32_t)n[0]); expect_msg(name);
    label(text); assert(!strchr(text, '+'));

    /* Further keys add, lowest first; a lower key becomes the step note. */
    pitch(W[4]);
    assert(notes_now(n) == 2u && n[0] == key_note(W[2]) && n[1] == key_note(W[4]));
    pitch(W[1]);
    assert(notes_now(n) == 3u && n[0] == key_note(W[1]) && BR_STEP_NOTE(br_part[0].step[step]) == key_note(W[1]));
    pitch(W[3]);
    assert(notes_now(n) == 4u);
    want[0] = 0;
    for (i = 0u; i < 4u; ++i) { br_note_text(name, (int32_t)n[i]); if (i) strcat(want, " "); strcat(want, name); }
    expect_msg(want);
    label(text); br_note_text(name, (int32_t)n[0]); strcat(name, "+3");
    if (strcmp(text, name)) { printf("label \"%s\" want \"%s\"\n", text, name); assert(0); }

    /* A fifth note is refused. */
    uint32_t before = br_part[0].step[step];
    pitch(W[5]);
    assert(br_part[0].step[step] == before);
    expect_msg("4 NOTES MAX");

    /* A chord note pressed again is removed; the last note never is. */
    pitch(W[1]);
    assert(notes_now(n) == 3u && n[0] == key_note(W[2]));
    pitch(W[2]); pitch(W[3]);
    assert(notes_now(n) == 1u && n[0] == key_note(W[4]));
    before = br_part[0].step[step];
    pitch(W[4]);
    assert(br_part[0].step[step] == before && notes_now(n) == 1u);

    /* Too wide. */
    br_ui.octave = 3;                               /* 36 semitones above the step note */
    before = br_part[0].step[step];
    pitch(W[7]);
    assert(br_part[0].step[step] == before);
    expect_msg("CHORD TOO WIDE");
    br_ui.octave = 0;

    /* A new hold: its first key replaces the chord again. */
    br_step_edit_end();
    assert(!br_step_press_pending());
    hold(held_key);
    assert(br_ui.step_press_step == step);
    pitch(W[6]);
    assert(notes_now(n) == 1u && n[0] == key_note(W[6]));
    pitch(W[0]);
    assert(notes_now(n) == 2u && n[0] == key_note(W[0]));

    /* Empty and kit steps behave as before. */
    br_step_edit_end();
    br_part[0].step[step] = 0u;
    hold(held_key);
    pitch(W[3]);
    assert(!(br_part[0].step[step] & BR_STEP_ON));
    br_step_edit_end();
    br_step_trigger_toggle(0u, step, 0u, 0u, 0u);
    hold(held_key);
    br_ui.step_press_kit = 1u;
    before = br_part[0].step[step];
    pitch(W[3]);
    assert(br_part[0].step[step] == before);
    br_step_edit_end();

    {   /* FM-1 black keys: inert before the hold is an edit, sharps in the chord once it is. */
        uint32_t b[2], nb = 0u;
        for (i = 1u; i < 27u && nb < 2u; ++i) if (br_black_key(i)) b[nb++] = i;
        assert(nb == 2u);
        br_step_press_begin(held_key, 1, 0);
        before = br_part[0].step[step];
        pitch(b[0]);
        assert(br_part[0].step[step] == before && !br_ui.step_edit_active);
        br_step_edit_end();
        hold(held_key);
        pitch(b[0]);
        assert(notes_now(n) == 1u && n[0] == key_note(b[0]));
        pitch(W[0]); pitch(b[1]);
        assert(notes_now(n) == 3u && n[0] == key_note(b[0]) && n[1] == key_note(W[0]) && n[2] == key_note(b[1]));
        pitch(b[0]);
        assert(notes_now(n) == 2u && n[1] == key_note(b[1]));
        br_step_edit_end();
        printf("FM-1 black keys: sharps added and removed during an edit, inert before ok\n");
    }
#else
    br_step_edit_end();
    (void)want; (void)name; (void)label; (void)key_note; (void)W;
#endif
    {   /* Chord knobs: EDIT (FM-1) / CHORD (SMK-37) while holding a step. */
        static const uint8_t maj[3] = {60, 64, 67}, dom7[4] = {60, 64, 67, 70}, maj7[4] = {60, 64, 67, 71};
        static const uint8_t open7[4] = {60, 67, 71, 76}, low7[4] = {59, 60, 64, 67};
        br_part[0].step[step] = BR_NOTE_STEP(60, 100);
        hold(held_key);
        br_step_chord_page_toggle();
        expect_msg("CHORD KNOBS");
        assert(!strcmp(br_control(0u).label, "CHORD") && !strcmp(br_control(3u).label, "SPREAD"));
        br_control_turn(0u, 3);                    /* OFF -> MAJ */
        assert(notes_now(n) == 3u && !memcmp(n, maj, 3));
        assert(!strcmp(br_control(0u).text, "MAJ"));
        expect_msg("C4 E4 G4");
        br_control_turn(1u, 2);                    /* 7 */
        assert(notes_now(n) == 4u && !memcmp(n, dom7, 4));
        br_control_turn(1u, 1);                    /* MAJ7 */
        assert(notes_now(n) == 4u && !memcmp(n, maj7, 4));
        br_control_turn(3u, 1);                    /* OPEN: the second note up an octave */
        assert(notes_now(n) == 4u && !memcmp(n, open7, 4));
        br_control_turn(3u, -1);
        {   /* the values the screen and the screen reader show: the chord's own, not the step knobs' formats */
            static const char *const shown[4] = {"MAJ", "MAJ7", "0", "CLOSE"};
            for (uint32_t k = 0u; k < 4u; ++k) {
                char text[24] = "";
                br_control_t c = br_control(k);
                br_control_text(k, &c, text);
                if (strcmp(text, shown[k])) { fprintf(stderr, "chord knob %u reads '%s', not '%s'\n", (unsigned)k, text, shown[k]); abort(); }
            }
        }
        br_control_turn(3u, 1);
        {
            char text[24] = "";
            br_control_t c = br_control(3u);
            br_control_text(3u, &c, text);
            assert(!strcmp(text, "OPEN"));
        }
        br_control_turn(3u, -1);
        br_control_turn(2u, 2);
        {
            char text[24] = "";
            br_control_t c = br_control(2u);
            br_control_text(2u, &c, text);
            assert(!strcmp(text, "+2"));
        }
        br_control_turn(2u, -2);
        br_control_turn(2u, -1);                   /* VOICING -1: the top note down an octave */
        assert(notes_now(n) == 4u && !memcmp(n, low7, 4) && BR_STEP_NOTE(br_part[0].step[step]) == 59u);
        assert(br_chord_word_valid(br_part[0].step[step]));
        br_control_turn(2u, 1);
        br_control_turn(1u, 4);                    /* 9 on MAJ: the fifth goes, C E D'... C4 E4 D5 -> 60 64 74 */
        assert(notes_now(n) <= 4u && n[0] == 60u && br_chord_word_valid(br_part[0].step[step]));
        br_control_turn(0u, -7);                   /* OFF: the root alone, velocity kept */
        assert(notes_now(n) == 1u && n[0] == 60u && BR_STEP_VEL(br_part[0].step[step]) == 100u);
        br_step_chord_page_toggle();
        expect_msg("STEP KNOBS");
        assert(!strcmp(br_control(0u).label, "NOTE"));
        br_step_chord_page_toggle();               /* opens again from the step note */
        assert(br_ui.step_chord_page && br_ui.step_chord_root == 60u && br_ui.step_chord_type == 0u);
        br_step_edit_end();
        assert(!br_ui.step_chord_page);
        hold(held_key);
        assert(!strcmp(br_control(0u).label, "NOTE"));
        br_step_edit_end();
#if !BR_PRODUCT_SMK37
        /* not on an empty step (on the SMK-37 a held empty pad is placed on press, so it opens) */
        br_part[0].step[step] = 0u;
        hold(held_key);
        br_step_chord_page_toggle();
        assert(!br_ui.step_chord_page);
        br_step_edit_end();
#endif
        printf("chord knobs: MAJ, 7, MAJ7, OPEN, VOICING, OFF and the page toggle ok\n");
        /* Through the real button path: hold step 1, tap EDIT / CHORD at once, turn knob 1, release. */
        br_ui.step_bank = 0u; br_ui.previous_keys = 0u; br_ui.step_press_key = BR_STEP_NO_PRESS;
        br_part[0].step[0] = BR_NOTE_STEP(62, 90);
        fm1_in.notes = 1u; host_note_pressed = 1u; br_app_tick();
        assert(br_step_press_pending() && !br_ui.step_edit_active);
        fm1_in.buttons = 1u << BTN_EDIT; host_pressed = 1u << BTN_EDIT; br_app_tick();
        assert(br_ui.step_edit_active && br_ui.step_chord_page && br_ui.page == BR_PAGE_SEQ);
        fm1_in.buttons = 0u; host_released = 1u << BTN_EDIT; br_app_tick();
        br_control_turn(0u, 2);                    /* MIN */
        assert(br_step_chord_notes(0u, 0u, n) == 3u && n[0] == 62u && n[1] == 65u && n[2] == 69u);
        fm1_in.notes = 0u; br_app_tick();
        assert(!br_step_press_pending() && !br_ui.step_chord_page && br_ui.page == BR_PAGE_SEQ);
        assert(br_step_chord_notes(0u, 0u, n) == 3u);
        printf("EDIT/CHORD while holding a step: chord knobs at once, no page change ok\n");
    }
    printf("chord step keys ok\n");
    return 0;
}
