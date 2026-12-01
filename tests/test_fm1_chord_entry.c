/* FM-1 Chord Entry (owner, 23 Nov 2026): on the tonal step grid the top-right black key (F#, key 25) is the
 * Chord Entry key. Held with an active step's key (either order) it latches Chord Entry on that step; then
 * every key is a note, the keys held together are the step's chord (sounding as played), OCT-/+ move the
 * octave, and the Chord Entry key again stores it and leaves. Also: live recording takes chords (notes held
 * together on one step). Through the real app loop (br_app_tick). Host only; never touches hardware. */
#define DINGHY_HOST 1
#define main host_unused_main
#include "../firmware/src/dinghy.c"
#undef main
#include <assert.h>
#include <stdio.h>
#include <string.h>

#if BR_PRODUCT_SMK37
int main(void) { printf("FM-1 only\n"); return 0; }
#else
#define CE (1u << BR_CHORD_ENTRY_KEY)
static uint32_t W[16];
static uint32_t K(uint32_t note) { return 1u << (note - 53u - 12u * (uint32_t)br_ui.octave); }
static void tick(void) { ++fm1_ms; br_app_tick(); }
static void press(uint32_t mask) { fm1_in.notes |= mask; host_note_pressed |= mask; tick(); }
static void release(uint32_t mask) { fm1_in.notes &= ~mask; tick(); }
static void tap_btn(uint32_t b)
{
    fm1_in.buttons |= 1u << b; host_pressed |= 1u << b; tick();
    fm1_in.buttons &= ~(1u << b); host_released |= 1u << b; tick(); tick();
}
static uint32_t on(uint32_t step) { return (br_part[0].step[step] & BR_STEP_ON) != 0u; }
static int is(uint32_t step, const uint8_t *want, uint32_t wn)
{
    uint8_t n[BR_STEP_CHORD_NOTES];
    uint32_t c = br_step_chord_notes(0u, step, n);
    if (c != wn || memcmp(n, want, wn)) {
        printf("step %u has %u notes:", step, c);
        for (uint32_t i = 0; i < c; ++i) printf(" %u", n[i]);
        printf("\n");
        return 0;
    }
    return 1;
}
static uint32_t count_on(void) { uint32_t c = 0; for (uint32_t i = 0; i < 16u; ++i) c += on(i); return c; }
static uint32_t sounding(void) { uint32_t c = 0; for (uint32_t k = 0; k < 27u; ++k) c += br_chord_entry_note[k] != 0u; return c; }

int main(void)
{
    static const uint8_t am[3] = {57, 60, 64}, d_f[2] = {62, 65}, f4[1] = {65}, cmaj[3] = {60, 64, 67}, two[2] = {60, 64};
    uint32_t k, n = 0u;
    br_app_init(); fm1_ms = 2000u;
    for (k = 0u; k < 20u; ++k) tick();
    br_ui.part = 0u; br_ui.page = BR_PAGE_SEQ; br_ui.screen[BR_PAGE_SEQ] = 0u; br_ui.step_bank = 0u; br_ui.octave = 0;
    br_ui.previous_keys = 0u; br_ui.step_press_key = BR_STEP_NO_PRESS;
    for (k = 0u; k < 27u && n < 16u; ++k) if (!br_black_key(k)) W[n++] = k;
    for (k = 0u; k < 16u; ++k) assert(br_key_place(W[k]) == k);
    assert(br_black_key(BR_CHORD_ENTRY_KEY) && BR_CHORD_ENTRY_KEY == 25u);
    for (k = 0u; k < BR_STEPS; ++k) br_part[0].step[k] = 0u;
    br_part[0].length = 16u;
    br_part[0].step[2] = BR_NOTE_STEP(60, 90);

    /* 1. Step key held, then the Chord Entry key: latched on that step; letting go keeps the step as it was. */
    press(1u << W[2]); press(CE);
    assert(br_ui.chord_entry && br_ui.chord_entry_step == 2u && !strcmp(br_ui.message, "CHORD ENTRY"));
    release(CE); release(1u << W[2]);
    assert(br_ui.chord_entry && on(2) && BR_STEP_NOTE(br_part[0].step[2]) == 60u && count_on() == 1u);
    assert(!strcmp(br_oct_hint(), "SAVE AND EXIT CHORD ENTRY"));
    printf("step key + Chord Entry key latches Chord Entry; the step is unchanged until keys are played ok\n");

    /* 2. Keys held together are the chord; they sound as played; white keys are notes, not steps. */
    press(K(57)); assert(is(2u, (const uint8_t[]){57}, 1) && br_chord_entry_note[57 - 53] == 58u);
    press(K(60)); press(K(64));
    assert(is(2u, am, 3) && sounding() == 3u && count_on() == 1u);
    release(K(57) | K(60) | K(64));
    assert(is(2u, am, 3) && !sounding() && BR_STEP_VEL(br_part[0].step[2]) == 90u);
    press(K(62)); assert(is(2u, (const uint8_t[]){62}, 1));                 /* a new group replaces it */
    press(K(65)); assert(is(2u, d_f, 2));
    release(K(62) | K(65));
    printf("keys held together set the step's chord and sound; a new group replaces it ok\n");

    /* 3. OCT-/OCT+ move the keyboard octave, not the step bank. */
    tap_btn(BTN_OCT_UP);
    assert(br_ui.octave == 1 && br_ui.step_bank == 0u && br_ui.chord_entry);
    press(1u << 0); assert(is(2u, f4, 1)); release(1u << 0);               /* key 0 is F4 now */
    tap_btn(BTN_OCT_DOWN); assert(br_ui.octave == 0);
    printf("OCT-/+ in Chord Entry change the octave ok\n");

    /* 4. The Chord Entry key again stores and leaves; white keys are steps again. */
    press(CE);
    assert(!br_ui.chord_entry && is(2u, f4, 1) && strstr(br_ui.message, "STORED"));
    release(CE);
    press(1u << W[5]); release(1u << W[5]);
    assert(on(5) && count_on() == 2u);
    printf("Chord Entry key again stores the chord and leaves; the grid works as before ok\n");

    /* 5. Chord Entry key held first, then the step key. */
    press(CE); press(1u << W[2]);
    assert(br_ui.chord_entry && br_ui.chord_entry_step == 2u);
    release(1u << W[2]); release(CE);
    press(K(60)); press(K(64)); press(K(67)); release(K(60) | K(64) | K(67));
    press(CE); release(CE);
    assert(!br_ui.chord_entry && is(2u, cmaj, 3) && on(5) && count_on() == 2u);
    printf("Chord Entry key first, then the step key, works too ok\n");

    /* 6. An empty step: refused, nothing created. */
    press(CE); press(1u << W[7]);
    assert(!br_ui.chord_entry && !on(7) && !strcmp(br_ui.message, "NO NOTE ON STEP"));
    release(1u << W[7]); release(CE);
    printf("empty step refused ok\n");

    /* 7. Leaving the grid ends Chord Entry. */
    press(1u << W[2]); press(CE); release(CE); release(1u << W[2]);
    assert(br_ui.chord_entry);
    press(K(60)); tap_btn(BTN_HOME); release(K(60));
    assert(!br_ui.chord_entry && !sounding() && is(2u, (const uint8_t[]){60}, 1));
    printf("leaving the grid ends Chord Entry, nothing left sounding ok\n");

    /* 8. Live recording takes chords: stopped step entry on HOME, two keys held together, one step. */
    br_ui.page = BR_PAGE_HOME; br_ui.screen[BR_PAGE_HOME] = 0u; tick();
    br_recording = 1u; br_playing = 0u; br_ui.cursor = 8u;
    press(K(60)); press(K(64));
    assert(is(8u, two, 2) && br_ui.cursor == 9u);
    release(K(60) | K(64));
    press(K(67)); release(K(67));
    assert(is(9u, (const uint8_t[]){67}, 1) && br_ui.cursor == 10u);
    br_recording = 0u;
    printf("recording: keys held together go on one step as a chord ok\n");
    printf("fm1 chord entry: all passed\n");
    return 0;
}
#endif
