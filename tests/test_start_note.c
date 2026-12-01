/* The start record (start_note.h): fill, pack, and the three rescue screen lines, measured with the
 * unit's own text cells so they fit the 240-pixel screen at scale 1 with no missing-glyph boxes. */
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "../firmware/src/start_note.h"
#include "../firmware/src/james_font.h"
#include "../firmware/src/james_font_hd.h"

volatile fm1_start_note_t fm1_start_note;

static uint32_t pixels(const char *s)
{
    uint32_t w = 0u;
    for (; *s; ++s) w += james_font_width((uint8_t)*s) + 1u;
    return w;
}
static int drawable(const char *s)            /* every character has a scale 1 glyph */
{
    for (; *s; ++s) {
        uint8_t c = (uint8_t)*s;
        if (c < 32u || c > 126u || !james_hd_index_s1[c - 32u]) return 0;
    }
    return 1;
}
static void check_lines(const char *a, const char *b, const char *c)
{
    assert(strlen(a) < 40u && strlen(b) < 40u && strlen(c) < 40u);
    assert(pixels(a) <= 240u && pixels(b) <= 240u && pixels(c) <= 240u);
    assert(drawable(a) && drawable(b) && drawable(c));
}

int main(void)
{
    static const uint32_t physical[11] = {0x77,0x60,0x18,0x44,0x0c,0,0,0x1e,0x05,0,0x20};
    uint32_t odd[11];
    uint8_t packed[FM1_START_NOTE_BYTES];
    char a[40], b[40], c[40];
    unsigned i, r, s;

    /* a normal start: step ran, registers kept, storage set later, no rescue */
    fm1_start_note_fill(&fm1_start_note, FM1_START_STEP_RAN, 1u, 1u, physical, 1u, 0u, 20u, 20u);
    fm1_start_note.storage = FM1_START_STORAGE_OK;
    assert(fm1_start_note.version == FM1_START_NOTE_VERSION && fm1_start_note.rescue == FM1_START_RESCUE_NONE);
    assert(fm1_start_note.step == FM1_START_STEP_RAN && fm1_start_note.status == 0u);
    assert(fm1_start_note.p3 == 1u && fm1_start_note.rst == 1u && fm1_start_note.clock_ok == 1u);
    fm1_start_note_pack(&fm1_start_note, packed);
    assert(packed[0] == 3u && packed[2] == 1u && packed[6] == 1u && packed[8] == 0x77u && packed[18] == 0x20u &&
           packed[19] == 1u && packed[20] == FM1_START_STORAGE_OK && packed[21] == 0u);
    fm1_start_note_saved(&fm1_start_note);
    fm1_start_note_pack(&fm1_start_note, packed);
    assert(packed[21] == 1u);
    fm1_start_note_fill(&fm1_start_note, FM1_START_STEP_RAN, 1u, 1u, physical, 1u, 0u, 20u, 20u);
    assert(fm1_start_note.storage == FM1_START_STORAGE_UNKNOWN);   /* filled before storage is known */
    fm1_start_note_saved(&fm1_start_note);
    assert(fm1_start_note.save_verified == 0u); /* cannot attest without storage */
    fm1_start_note.storage = FM1_START_STORAGE_OK;
    fm1_start_note.rescue = FM1_START_RESCUE_POWER;
    fm1_start_note_saved(&fm1_start_note);
    assert(fm1_start_note.save_verified == 0u); /* never in rescue */

    /* not at 396 MHz: two plain lines, then the codes */
    fm1_start_note_fill(&fm1_start_note, FM1_START_STEP_FAILED, 1u, 1u, physical, 0u, 9u, 0u, 0u);
    fm1_start_note.rescue = FM1_START_RESCUE_POWER;
    fm1_start_note_lines(&fm1_start_note, a, b, c);
#if FM1_MBOOT_RUNTIME_396
    assert(!strcmp(a, "396 MHZ START CHECK FAILED"));
    assert(!strcmp(b, "USE M-BOOTLOADER RECOVERY"));
#else
    assert(!strcmp(a, "REASON: NOT AT 396 MHZ"));
    assert(!strcmp(b, "INSTALL AGAIN TO SET 396 MHZ"));
#endif
    assert(!strcmp(c, "S03 E09 T00 W00 R01/01 C00"));
    check_lines(a, b, c);

    /* a failed step: the screen says why, with its codes and registers */
    fm1_start_note_fill(&fm1_start_note, FM1_START_STEP_FAILED, 0x40u, 0x20u, physical, 1u, 8u, 5u, 2u);
    fm1_start_note.rescue = FM1_START_RESCUE_POWER;
    fm1_start_note_lines(&fm1_start_note, a, b, c);
    assert(!strcmp(a, "REASON: POWER STEP"));
    assert(!strcmp(b, "S03 E08 T05 W02 R40/20 C01"));
    assert(!strcmp(c, "77 60 18 44 0C 00 00 1E 05 00 20"));
    check_lines(a, b, c);

    /* nothing read: all 0xff; values above a byte clamp to 0xff; clock flag beyond 1 means not read */
    for (i = 0u; i < 11u; ++i) odd[i] = 0x100u + i;
    fm1_start_note_fill(&fm1_start_note, FM1_START_STEP_NONE, 0x1ffu, 0u, 0, 7u, 0u, 0u, 0u);
    for (i = 0u; i < 11u; ++i) assert(fm1_start_note.regs[i] == 0xffu);
    assert(fm1_start_note.p3 == 0xffu && fm1_start_note.clock_ok == 0xffu);
    fm1_start_note_fill(&fm1_start_note, FM1_START_STEP_RAN, 1u, 1u, odd, 1u, 0u, 17u, 21u);
    for (i = 0u; i < 11u; ++i) assert(fm1_start_note.regs[i] == 0xffu);

    /* every reason and outcome fits and draws, at the widest values */
    for (r = 0u; r <= 4u; ++r)
        for (s = 0u; s <= 5u; ++s) {
            fm1_start_note_fill(&fm1_start_note, s, 0xffu, 0xffu, 0, s & 1u, 0xeeu, 0xddu, 0xccu);
            fm1_start_note.rescue = (uint8_t)r;
            fm1_start_note_lines(&fm1_start_note, a, b, c);
            check_lines(a, b, c);
        }
    fm1_start_note.rescue = FM1_START_RESCUE_STARTS; fm1_start_note_lines(&fm1_start_note, a, b, c);
    assert(!strcmp(a, "REASON: START FAILED TWICE"));
    fm1_start_note.rescue = FM1_START_RESCUE_KEY; fm1_start_note_lines(&fm1_start_note, a, b, c);
    assert(!strcmp(a, "REASON: OCT- HELD"));
    puts("PASS: start record fill, pack, storage, clamps and rescue screen lines incl. not-396 (fit 240 px, every glyph drawn)");
    return 0;
}
