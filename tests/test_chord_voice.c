/* Chord voices (prototype, instrument_audio.c BR_CHORD_VOICE): while the sequencer runs, up to three extra
 * voices play the other notes of chord steps, shared by priority, with memory lent by the synth tracks.
 * Through the real app: PLAY, the sequencer, the audio callback. Host only; never touches hardware. */
#define POLY_UI_HOST_TEST 1
#include "poly_ui_host.h"
#include <assert.h>
#include <stdio.h>

static int32_t blk[2u * HALF_FRAMES];
static double energy;
static void tick(void)
{
    ++fm1_ms; br_app_tick();
    memset(blk, 0, sizeof blk); app_audio(blk, HALF_FRAMES);
    for (uint32_t i = 0; i < 2u * HALF_FRAMES; ++i) energy += (double)blk[i] * (double)blk[i];
}
static void ticks(uint32_t n) { while (n--) tick(); }
static void tap(uint32_t button)
{
    fm1_in.buttons |= 1u << button; host_pressed |= 1u << button; tick();
    fm1_in.buttons &= ~(1u << button); host_released |= 1u << button; ticks(3);
}
static void sound(uint32_t part, uint32_t model)
{
    br_sound_t s;
    br_preset_sound(BR_FIRST_PLAITS + model, &s);
    s.voice_mode = 1u;                                 /* mono: no whole-unit polyphony when stopped */
    br_part[part].sound = s; br_part[part].revision += 2u;
}
static void delay_send(uint32_t part, uint32_t send) { br_part[part].sound.delay = (uint8_t)send; br_part[part].revision += 2u; }
static void clear(void)
{
    for (uint32_t p = 0; p < BR_PARTS; ++p) {
        for (uint32_t i = 0; i < BR_STEPS; ++i) br_part[p].step[i] = 0u;
        br_part[p].length = 16u; br_part[p].revision += 2u;
    }
}
static void step(uint32_t p, uint32_t i, uint32_t root, uint32_t a, uint32_t b, uint32_t c)
{
    br_part[p].step[i] = BR_NOTE_STEP(root, 100);
    if (a) assert(br_step_chord_toggle(p, i, root + a) == BR_CHORD_ADDED);
    if (b) assert(br_step_chord_toggle(p, i, root + b) == BR_CHORD_ADDED);
    if (c) assert(br_step_chord_toggle(p, i, root + c) == BR_CHORD_ADDED);
    br_part[p].revision += 2u;
}
static uint32_t sounding(void)
{
    uint32_t n = 0;
    for (uint32_t v = 0; v < BR_CHORD_VOICES; ++v) n += br_chord_voice[v].part != 255u;
    return n;
}
static uint32_t voice_with(uint32_t part, uint32_t note)
{
    for (uint32_t v = 0; v < BR_CHORD_VOICES; ++v)
        if (br_chord_voice[v].part == part && br_chord_voice[v].note == note) return 1u;
    return 0u;
}
static void start(void) { br_chord_voice_room = 7u; energy = 0.0; tap(BTN_PLAY); assert(br_playing); }   /* the room the device foreground would give */
static void stop(void) { tap(BTN_PLAY); assert(!br_playing); ticks(400); }

int main(void)
{
    uint32_t starts, refusals;
    br_app_init();
    ticks(50);
    sound(0, 8); sound(1, 13); sound(2, 0);            /* DUAL WAVE, WAVETABLE, ANALOG VCF: all three lend */
    ticks(20);

    /* No chord steps: nothing starts. */
    clear(); step(0, 0, 60, 0, 0, 0); step(0, 8, 64, 0, 0, 0);
    starts = br_chord_starts; refusals = br_chord_refusals;
    start(); ticks(60); stop();
    assert(br_chord_starts == starts && br_chord_refusals == refusals && !sounding());
    double plain = energy;
    printf("no chord steps: no voice starts ok\n");

    /* A four-note chord: three voices, the n-th extra note n blocks after the step. */
    clear(); step(0, 0, 60, 4, 7, 11);                 /* C4 E4 G4 B4 */
    starts = br_chord_starts;
    start();
    for (uint32_t t = 0; t < 12u && br_chord_starts < starts + 3u; ++t) {
        uint32_t before = br_chord_starts;
        tick();
        assert(br_chord_starts - before <= 1u);       /* cold starts take a block each */
    }
    assert(br_chord_starts == starts + 3u && voice_with(0, 64) && voice_with(0, 67) && voice_with(0, 71));
    {   /* the diagnostic 0xBE snapshot reports them */
        uint32_t w[BR_CHORD_DIAG_WORDS], n = 0;
        br_chord_voice_snapshot(w);
        assert(w[0] == 1u && w[1] == BR_CHORD_VOICES && w[3] == br_chord_starts && w[12] == 7u);
        for (uint32_t v = 0; v < BR_CHORD_VOICES; ++v) {
            uint32_t part = (w[8u + v / 4u] >> (8u * (v & 3u))) & 255u, note = (w[10u + v / 4u] >> (8u * (v & 3u))) & 255u;
            if (part == 0u) { ++n; assert(note == 64u || note == 67u || note == 71u); }
        }
        assert(n == 3u);
    }
    ticks(56); stop();
    assert(!sounding() && energy > plain);
    printf("C maj7 on T1: E4 G4 B4 on the three voices, idle after stop ok (energy %.3g vs %.3g)\n", energy, plain);

    /* Two chords at once: priority T1 2nd, T2 2nd, T1 3rd, (T2 3rd), T1 4th. */
    clear(); step(0, 0, 60, 4, 7, 11); step(1, 0, 48, 3, 7, 0);   /* T1 C maj7, T2 C3 minor */
    start();
    ticks(8);
    ticks(4);                                          /* delay voices wait 3 blocks for their line */
    assert(voice_with(0, 64) && voice_with(1, 51) && voice_with(0, 67) && voice_with(0, 71) && voice_with(1, 55));
    printf("T1 C maj7 + T2 C minor together: all five extra notes sound (two in unused delay lines) ok\n");
    ticks(50); stop();

    /* An idle voice keeps its built state in the memory a track lent it. When that track switches to STRING
     * (16 KB working space) between chords, the state is void: the voice is rebuilt before its next note. */
    clear(); step(0, 0, 60, 4, 7, 11);
    start(); ticks(12);
    assert(sounding() == 3u && br_chord_voice[1].lend_arena == 0u &&
           br_chord_voice[2].lend_header == 1u && br_chord_voice[2].lend_arena == 2u);
    ticks(50); stop();
    assert(!sounding() && br_chord_voice[1].model != 255u && br_chord_voice[2].model != 255u);
    sound(1, 19); ticks(3);                            /* T2 lent voice 2 its fixed state's memory */
    assert(br_chord_voice[2].model == 255u && br_chord_voice[2].lend_header == 255u && br_chord_voice[2].lend_arena == 255u);
    assert(br_chord_voice[1].model != 255u && br_chord_voice[1].lend_arena == 0u);   /* T1 still lends: untouched */
    sound(1, 13); ticks(3);
    starts = br_chord_starts;
    start(); ticks(12);
    assert(br_chord_starts == starts + 3u && voice_with(0, 64) && voice_with(0, 67) && voice_with(0, 71));
    ticks(50); stop();
    assert(!sounding() && br_chord_voice[2].model != 255u && br_chord_voice[2].lend_header == 1u);
    printf("lender T2 to STRING and back between chords: its idle borrower rebuilt ok\n");

    /* One idle voice's lender is taken by another voice: T1 goes to SPEECH, so voice 1 moves to T2's
     * memory, where idle voice 2 still had its fixed state. Voice 2 is rebuilt before its next note. */
    sound(0, 15); ticks(3);
    assert(br_chord_voice[1].model == 255u && br_chord_voice[1].lend_arena == 255u);   /* its lender T1 is gone */
    assert(br_chord_voice[2].model != 255u && br_chord_voice[2].lend_header == 1u);
    clear(); step(1, 0, 48, 3, 7, 0);                  /* T2 C3 minor: voices 0 and 1 */
    start(); ticks(12);
    assert(voice_with(1, 51) && voice_with(1, 55) && br_chord_voice[1].part == 1u && br_chord_voice[1].lend_arena == 1u);
    assert(br_chord_voice[2].model == 255u && br_chord_voice[2].lend_header == 255u && br_chord_voice[2].lend_arena == 255u);
    ticks(50); stop();
    sound(0, 8); ticks(20);
    printf("voice 1 takes the memory idle voice 2 was built in: voice 2 rebuilt ok\n");

    /* A stolen voice plays its release on until its new note starts. No load room here, so the second
     * chord takes the first chord's releasing voices; its 4th note waits three blocks for its start. */
    br_part[0].sound.release = 100u; br_part[0].revision += 2u; ticks(20);
    clear(); step(0, 0, 60, 4, 7, 11); step(0, 1, 62, 3, 7, 10);
    start(); ticks(12);
    assert(sounding() == 3u);
    br_chord_voice_room = 0u;
    {
        uint32_t steals = br_chord_steals, t, amp;
        br_chord_voice_t *c = 0;
        for (t = 0; t < 40u && br_chord_steals == steals; ++t) tick();
        assert(br_chord_steals == steals + 3u);
        for (uint32_t v = 0; v < BR_CHORD_VOICES; ++v)
            if (br_chord_voice[v].part == 0u && br_chord_voice[v].note == 72u) c = &br_chord_voice[v];
        assert(c && c->pending && c->env.stage == BR_ENV_RELEASE && c->env.amp > 0);
        amp = (uint32_t)c->env.amp;
        tick();
        assert(c->pending && c->env.stage == BR_ENV_RELEASE && (uint32_t)c->env.amp < amp);   /* still fading */
        ticks(4);
        assert(!c->pending && c->part == 0u && c->note == 72u && c->env.stage != BR_ENV_OFF);
    }
    ticks(40); stop();
    sound(0, 8); ticks(20);
    printf("stolen voice: its release plays on until the new note starts ok\n");

    /* Starts queue for a block of their own only when cold by the tracks' own rule (plaits_quiet_long):
     * voices that played a second ago all start within two blocks; after a six-second rest they queue. */
    clear();
    for (uint32_t p = 0; p < BR_PARTS; ++p) { br_part[p].length = 64u; br_part[p].revision += 2u; }
    step(0, 0, 60, 4, 7, 0); step(1, 0, 48, 3, 7, 0);
    step(0, 8, 62, 3, 9, 0); step(1, 8, 50, 4, 7, 0);
    step(0, 56, 70, 3, 7, 0); step(1, 56, 46, 4, 7, 0);
    start();
    {
        uint32_t t;
        for (t = 0; t < 400u && !voice_with(0, 65); ++t) { br_chord_voice_room = 7u; tick(); }
        assert(voice_with(0, 65));                     /* step 8 fired in this block */
        starts = br_chord_starts; ticks(2);
        assert(br_chord_starts == starts + 4u);
        for (t = 0; t < 1400u && !voice_with(0, 73); ++t) { br_chord_voice_room = 7u; tick(); }
        assert(voice_with(0, 73));                     /* step 56, six seconds later */
        starts = br_chord_starts; ticks(2);
        assert(br_chord_starts <= starts + 2u);
        ticks(6);
        assert(br_chord_starts == starts + 4u);
    }
    ticks(40); stop();
    printf("warm voices start within two blocks, cold ones take a block each ok\n");

    /* A step that ends before its chord voices have started: they still play, for the step's length. */
    clear(); step(0, 0, 60, 4, 7, 11);
    br_seq_synth_length[0][0] = 1u;                    /* 1/16 of a step, about 1.3 blocks */
    starts = br_chord_starts;
    start(); ticks(12);
    assert(br_chord_starts == starts + 3u);
    for (uint32_t v = 0; v < BR_CHORD_VOICES; ++v)
        assert(br_chord_voice[v].part == 255u || br_chord_voice[v].env.stage == BR_ENV_RELEASE ||
               br_chord_voice[v].env.stage == BR_ENV_OFF);
    ticks(50); stop();
    br_seq_synth_length[0][0] = 0u;
    printf("a step shorter than the wait: its chord notes play and end ok\n");

    /* Fewer lenders, fewer voices: only T1 lends (T2, T3 on SPEECH), so voices 0 and 1 only. */
    sound(1, 15); sound(2, 15); ticks(20);
    clear(); step(0, 0, 60, 4, 7, 11);
    starts = br_chord_starts; refusals = br_chord_refusals;
    start(); ticks(12);
    assert(br_chord_starts == starts + 3u && voice_with(0, 64) && voice_with(0, 67) && voice_with(0, 71));
    assert(br_chord_refusals == refusals && br_chord_voice[2].part == 255u);
    ticks(50); stop();
    printf("one lending track: voices 0 and 1, and the 4th note in an unused delay line ok\n");

    /* A lender switches to SPEECH under its borrowing voices: they stop before it renders. */
    sound(1, 13); sound(2, 0); ticks(20);
    clear(); step(0, 0, 60, 4, 7, 11);
    start(); ticks(8);
    assert(sounding() == 3u && br_chord_voice[2].part == 0u);
    uint32_t kills = br_chord_kills;
    sound(2, 15);                                      /* T3 (lends to voices 1 or 2) becomes SPEECH */
    ticks(2);
    assert(br_chord_kills > kills && sounding() < 3u);
    for (uint32_t v = 0; v < BR_CHORD_VOICES; ++v)
        assert(br_chord_voice[v].part == 255u || (br_chord_voice[v].lend_header != 2u && br_chord_voice[v].lend_arena != 2u));
    ticks(50); stop();
    printf("lender T3 to SPEECH mid-note: its borrowers stopped first ok\n");

    /* Playing delays give way before notes, T3's first; the drums' never. Only voices 0 and 1 have memory
     * that changes no sound here (T2, T3 on SPEECH lend nothing), and every delay plays. */
    sound(1, 15); sound(2, 15);
    delay_send(0, 40); delay_send(1, 40); delay_send(2, 40); delay_send(3, 40);
    ticks(20);
    clear(); step(0, 0, 60, 4, 7, 11);
    start(); ticks(12);
    assert(voice_with(0, 64) && voice_with(0, 67) && voice_with(0, 71));
    assert(br_chord_voice[BR_CHORD_DELAY_VOICE + 2u].part == 0u && (br_fx_delay_lent & (1u << 2)));
    assert(!(br_fx_delay_lent & ~(1u << 2)));
    printf("every delay playing: the 4th note takes T3's delay line, no other ok\n");
    stop();                                            /* the voice ends: T3's line comes back, zeroed */
    assert(!br_fx_delay_lent);
    for (uint32_t i = 0; i < BR_FX_DELAY_SAMPLES; ++i) assert(br_delay_line[2][i] == 0);
    printf("after the chord: T3's line returned and zeroed ok\n");

    /* An unused delay line stays lent between chords while the sequencer runs; stop returns it. */
    delay_send(0, 0); delay_send(1, 0); delay_send(2, 0); delay_send(3, 0);
    ticks(20);
    clear(); step(0, 0, 60, 4, 7, 11); step(0, 4, 62, 3, 7, 10);
    start(); ticks(60);
    assert(br_fx_delay_lent);
    tap(BTN_PLAY); ticks(400);
    assert(!br_fx_delay_lent);
    printf("unused delay lines held between chords, all returned at stop ok\n");

    /* A punch effect takes back every lent delay line. */
    start(); ticks(12);
    assert(br_fx_delay_lent);
    br_punch_effect = 2u; ticks(3);
    assert(!br_fx_delay_lent);
    br_punch_effect = 0u;
    ticks(40); stop();
    printf("punch effect: lent delay lines returned ok\n");
    sound(1, 13); sound(2, 0); ticks(20);

    /* No load room: no new voices. */
    sound(2, 0); ticks(20);
    starts = br_chord_starts; refusals = br_chord_refusals;
    br_chord_voice_room = 0u; energy = 0.0; tap(BTN_PLAY); assert(br_playing); ticks(60); stop();
    assert(br_chord_starts == starts && br_chord_refusals > refusals);
    br_chord_voice_room = 3u;
    printf("no load room: refused ok\n");

    /* SPEECH on the chord's own track: refused. */
    sound(0, 15); ticks(20);
    starts = br_chord_starts;
    start(); ticks(60); stop();
    assert(br_chord_starts == starts);
    printf("SPEECH on T1: refused ok\n");

    /* Live notes on a POLY track while the transport plays (owner, 28 Nov 2026: polyphony follows the track's
     * POLY setting while playing): the first held note takes the track's voice, each further pitch a chord voice of
     * its own, each ends with its own note-off. A MONO track keeps the newest note only. */
    clear(); sound(0, 0); sound(1, 0); sound(2, 0); ticks(20);
    br_part[1].sound.voice_mode = 2u; br_part[1].revision += 2u; ticks(5);      /* T2 POLY */
    start(); ticks(20);
    br_engine_note_on(1u, 60u, 100u); ticks(4);
    br_engine_note_on(1u, 64u, 100u); ticks(4);
    br_engine_note_on(1u, 67u, 100u); ticks(12);
    assert(br_live_count[1] == 3u && voice_with(1u, 64u) && voice_with(1u, 67u));
    assert(br_seq_note[1] == 255u);                                              /* (no step: the sequence is empty) */
    br_engine_note_off(1u, 64u); ticks(4);
    { uint32_t v, releasing = 0u;
      for (v = 0u; v < BR_CHORD_VOICES; ++v) if (br_chord_voice[v].part == 1u && br_chord_voice[v].note == 64u) releasing += br_chord_voice[v].env.stage == BR_ENV_RELEASE;
      assert(releasing == 1u); }
    assert(br_live_count[1] == 2u && voice_with(1u, 67u));
    br_engine_note_off(1u, 60u); ticks(4);                                       /* the track's own note ends: 67 sounds on */
    assert(br_live_count[1] == 1u && voice_with(1u, 67u));
    br_engine_note_off(1u, 67u); ticks(60);
    assert(br_live_count[1] == 0u);
    /* MONO: no chord voice */
    br_part[1].sound.voice_mode = 1u; br_part[1].revision += 2u; ticks(5);
    starts = br_chord_starts;
    br_engine_note_on(1u, 60u, 100u); ticks(4); br_engine_note_on(1u, 64u, 100u); ticks(12);
    assert(br_chord_starts == starts && !voice_with(1u, 64u));
    br_engine_note_off(1u, 64u); br_engine_note_off(1u, 60u); ticks(20);
    stop();
    printf("live notes on a POLY track while playing: one chord voice each ok\n");
    printf("chord voices: all passed\n");
    return 0;
}
