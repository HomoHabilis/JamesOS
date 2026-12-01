/* SPDX-License-Identifier: GPL-3.0-only */
/* Chord steps on the sequencer grid: a step block with more than one note lists the chord's notes. Renders one
 * bank with single notes, chords of two to four notes, sharps, a tie and a held step, checks that a chord block
 * differs from the same step without its chord, and writes the grid as a PPM crop (argv[1]). Host only. */
#define DINGHY_HOST 1
#define main host_unused_main
#include "../firmware/src/dinghy.c"
#undef main
#include "hd_look.h"
#include "host_intro.h"
#include <assert.h>

#define GRID_Y 36u
#define GRID_H 92u

static void grid(uint16_t *out)
{
    br_ui.redraw = 1u; br_draw();
    memcpy(out, &fb[GRID_Y * 240u], GRID_H * 240u * sizeof(uint16_t));
}

static void chord(uint32_t step, uint32_t root, const uint8_t *more, uint32_t n)
{
    br_part[0].step[step] = BR_NOTE_STEP(root, 100);
    for (uint32_t i = 0; i < n; ++i) assert(br_step_chord_toggle(0, step, more[i]) == BR_CHORD_ADDED);
}

int main(int argc, char **argv)
{
    static uint16_t a[GRID_H * 240u], b[GRID_H * 240u];
    char path[512];
    if (argc > 1) hd_crop_dir = argv[1];
    br_app_init(); host_after_intro();
    br_ui.part = 0u; br_ui.page = BR_PAGE_SEQ; br_ui.screen[BR_PAGE_SEQ] = 0u; br_ui.message[0] = 0;
    br_ui.message_until = 0u; br_ui.step_edit_active = 0u;
    br_part[0].length = 16u;
    for (uint32_t i = 0; i < 16u; ++i) br_part[0].step[i] = 0u;

    br_part[0].step[0] = BR_NOTE_STEP(60, 100);                          /* C4 alone */
    chord(1, 60, (const uint8_t[]){64}, 1);                               /* C4 E4 */
    chord(2, 60, (const uint8_t[]){64, 67}, 2);                           /* C major */
    chord(3, 60, (const uint8_t[]){64, 67, 71}, 3);                       /* C major 7, the widest column */
    chord(4, 61, (const uint8_t[]){65, 68, 72}, 3);                       /* C#4 F4 G#4 C5 */
    chord(5, 54, (const uint8_t[]){58, 61, 66}, 3);                       /* F#3 A#3 C#4 F#4: all sharps */
    br_part[0].step[6] = BR_NOTE_STEP(66, 100);                          /* F#4 alone */
    chord(7, 57, (const uint8_t[]){60, 64, 67}, 3);                       /* A3 C4 E4 G4, the narrow last column */
    chord(8, 36, (const uint8_t[]){67}, 1);                               /* C2 G4: the widest span */
    chord(9, 62, (const uint8_t[]){65, 69}, 2); br_part[0].step[9] |= BR_STEP_TIE;
    chord(11, 63, (const uint8_t[]){66, 70, 73}, 3);                      /* D#4 F#4 A#4 C#5 */
    chord(15, 59, (const uint8_t[]){62, 66}, 2);
    grid(a);
    snprintf(path, sizeof path, "%s/chord-grid.ppm", hd_crop_dir);
    hd_write_crop(path, a, 240, 0, 0, 0, 240, GRID_H, 3);

    /* A chord block must look different from the same step with one note. */
    uint32_t saved = br_part[0].step[3];
    br_part[0].step[3] &= ~BR_STEP_CHORD_MASK;
    grid(b);
    br_part[0].step[3] = saved;
    HD_CHECK(memcmp(a, b, sizeof a), "a chord block differs from the single-note block");

    /* Held step 3: the grid and the knob label. */
    br_ui.step_edit_active = 1u; br_ui.step_press_part = 0u; br_ui.step_press_step = 3u;
    br_ui.step_press_key = 3u; br_ui.step_press_kit = 0u;
    grid(b);
    snprintf(path, sizeof path, "%s/chord-grid-held.ppm", hd_crop_dir);
    hd_write_crop(path, b, 240, 0, 0, 0, 240, GRID_H, 3);
    return hd_failures ? 1 : 0;
}
