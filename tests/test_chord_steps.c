/* Chord steps: the step-word layout and helpers in instrument.h (BR_STEP_CHORD_MASK). Host only. */
#include <assert.h>
#include <stdio.h>
#include "instrument.h"

volatile uint16_t br_seq_synth_length[BR_SYNTH_PARTS][BR_STEPS];
volatile uint8_t br_seq_synth_condition[BR_SYNTH_PARTS][BR_STEPS];
volatile uint8_t br_seq_synth_note[BR_SYNTH_PARTS][BR_STEPS];
volatile uint8_t br_seq_synth_velocity[BR_SYNTH_PARTS][BR_STEPS];
volatile uint16_t br_seq_kit_length[BR_STEPS][BR_DRUM_LANES];
volatile uint8_t br_seq_kit_condition[BR_STEPS][BR_DRUM_LANES];
volatile uint8_t br_seq_kit_velocity[BR_STEPS][BR_DRUM_LANES];
volatile uint8_t br_seq_kit_note[BR_STEPS][BR_DRUM_LANES];
volatile uint8_t br_seq_kit_pitch[BR_STEPS][BR_DRUM_LANES];
volatile uint8_t br_seq_kit_retrig[BR_STEPS][BR_DRUM_LANES];
volatile int8_t br_seq_synth_micro[BR_SYNTH_PARTS][BR_STEPS];
volatile int8_t br_seq_kit_micro[BR_STEPS][BR_DRUM_LANES];

static uint32_t notes_of(uint32_t word, uint8_t out[BR_STEP_CHORD_NOTES])
{
    uint32_t n = br_chord_word_notes(word, out);
    assert(br_chord_word_valid(word));
    return n;
}

static void expect(uint32_t word, uint32_t n, const uint8_t *want)
{
    uint8_t got[BR_STEP_CHORD_NOTES];
    assert(notes_of(word, got) == n);
    for (uint32_t i = 0; i < n; ++i) assert(got[i] == want[i]);
}

int main(void)
{
    uint32_t w = BR_NOTE_STEP(60, 100) | BR_STEP_TIE;
    uint8_t n[BR_STEP_CHORD_NOTES];

    /* A plain step is a one-note chord; the layout leaves velocity and tie alone. */
    expect(w, 1, (const uint8_t[]){60});
    assert(br_chord_word_toggle(&w, 64) == BR_CHORD_ADDED);
    assert(br_chord_word_toggle(&w, 67) == BR_CHORD_ADDED);
    assert(br_chord_word_toggle(&w, 71) == BR_CHORD_ADDED);
    expect(w, 4, (const uint8_t[]){60, 64, 67, 71});
    assert(BR_STEP_VEL(w) == 100 && (w & BR_STEP_TIE) && (w & BR_STEP_ON));
    assert((w & 0x8000u) == 0u && (w & BR_STEP_CHORD_MASK) == (4u | 7u << 5 | 11u << 10));
    printf("four notes C E G B: offsets 4 7 11 ok\n");

    /* A fifth note is refused and changes nothing. */
    uint32_t before = w;
    assert(br_chord_word_toggle(&w, 74) == BR_CHORD_FULL && w == before);
    /* Removing a middle note repacks; removing the lowest moves the step note up. */
    assert(br_chord_word_toggle(&w, 64) == BR_CHORD_REMOVED);
    expect(w, 3, (const uint8_t[]){60, 67, 71});
    assert(br_chord_word_toggle(&w, 60) == BR_CHORD_REMOVED);
    expect(w, 2, (const uint8_t[]){67, 71});
    assert(BR_STEP_NOTE(w) == 67);
    /* A note below becomes the step note. */
    assert(br_chord_word_toggle(&w, 55) == BR_CHORD_ADDED);
    expect(w, 3, (const uint8_t[]){55, 67, 71});
    /* The last note is never removed. */
    uint32_t one = BR_NOTE_STEP(48, 90);
    assert(br_chord_word_toggle(&one, 48) == BR_CHORD_UNCHANGED && one == BR_NOTE_STEP(48, 90));
    printf("remove, repack, new lowest note, last note kept ok\n");

    /* Span: 31 semitones is the widest chord; 32 is refused. */
    uint32_t s = BR_NOTE_STEP(36, 100);
    assert(br_chord_word_toggle(&s, 67) == BR_CHORD_ADDED);
    assert(br_chord_word_toggle(&s, 68) == BR_CHORD_WIDE);
    expect(s, 2, (const uint8_t[]){36, 67});
    s = BR_NOTE_STEP(40, 100);
    assert(br_chord_word_toggle(&s, 8) == BR_CHORD_WIDE && s == BR_NOTE_STEP(40, 100));
    assert(br_chord_word_toggle(&s, 9) == BR_CHORD_ADDED && BR_STEP_NOTE(s) == 9u);
    /* Off steps take no chord; notes above 127 are left out of the list. */
    uint32_t off = 0u;
    assert(br_chord_word_toggle(&off, 60) == BR_CHORD_UNCHANGED && off == 0u);
    uint32_t top = BR_NOTE_STEP(120, 100);
    assert(br_chord_word_toggle(&top, 127) == BR_CHORD_ADDED);
    expect(top, 2, (const uint8_t[]){120, 127});
    top = (top & ~BR_STEP_CHORD_MASK) | 20u;  /* 140: out of range on the wire, dropped by the reader */
    assert(br_chord_word_notes(top, n) == 1u);
    printf("span 31, off step, notes above 127 ok\n");

    /* Validity: what loaders keep. */
    assert(br_chord_word_valid(BR_NOTE_STEP(60, 1) | 4u | 7u << 5));
    assert(!br_chord_word_valid(BR_NOTE_STEP(60, 1) | 7u | 4u << 5));   /* not ascending */
    assert(!br_chord_word_valid(BR_NOTE_STEP(60, 1) | 4u | 4u << 5));   /* repeated */
    assert(!br_chord_word_valid(BR_NOTE_STEP(60, 1) | 7u << 5));        /* gap */
    assert(!br_chord_word_valid(BR_NOTE_STEP(60, 1) | 0x8000u));        /* bit 15 */
    assert(!br_chord_word_valid(4u));                                   /* chord bits on an off step */
    assert(br_chord_word_valid(0u));
    printf("canonical check ok\n");

    /* Step helpers: the note and velocity setters move the chord with the step note; clear removes it;
     * the drum track is never touched. */
    br_part[1].step[5] = BR_NOTE_STEP(60, 100);
    assert(br_step_chord_toggle(1, 5, 63) == BR_CHORD_ADDED);
    assert(br_step_chord_toggle(1, 5, 67) == BR_CHORD_ADDED);
    br_step_note_set(1, 5, 0, 62);
    br_step_velocity_set(1, 5, 0, 77);
    assert(br_step_chord_notes(1, 5, n) == 3 && n[0] == 62 && n[1] == 65 && n[2] == 69);
    assert(BR_STEP_VEL(br_part[1].step[5]) == 77);
    br_step_trigger_clear(1, 5, 0);
    assert(br_part[1].step[5] == 0u && br_step_chord_notes(1, 5, n) == 0u);
    br_part[BR_DRUM_PART].step[5] = 1u;
    assert(br_step_chord_toggle(BR_DRUM_PART, 5, 60) == BR_CHORD_UNCHANGED && br_part[BR_DRUM_PART].step[5] == 1u);
    assert(br_step_chord_notes(BR_DRUM_PART, 5, n) == 0u);
    printf("note and velocity keep the chord shape, clear, drum track untouched ok\n");
    printf("chord steps: all passed\n");
    return 0;
}
