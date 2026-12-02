/* SPDX-License-Identifier: GPL-3.0-only */
#ifndef SMK37_PANEL_LOGIC_H
#define SMK37_PANEL_LOGIC_H
#include <stdint.h>
#include "smk37_chord.h"
/* Pure decisions of the SMK-37 panel. */

/* NOTE REPEAT as a tap. On the drum track it toggles the RETRIGGER page: a tap opens it, a tap
 * again returns to the page it came from (any page button leaves it as usual). On synth tracks it is
 * the punch shift key, as before. blocked: a step press is pending (drum track only; SAVE open never
 * reaches the panel code). retrig_shown: the page now shown is RETRIGGER. opened: NOTE REPEAT opened it. */
enum { SMK_REPEAT_NONE, SMK_REPEAT_PUNCH, SMK_REPEAT_OPEN_RETRIG, SMK_REPEAT_RETURN };
static inline uint32_t smk_repeat_decide(uint32_t on_drum, uint32_t retrig_shown, uint32_t opened,
                                         uint32_t blocked)
{
    if (!on_drum) return SMK_REPEAT_PUNCH;
    if (blocked) return SMK_REPEAT_NONE;
    if (!retrig_shown) return SMK_REPEAT_OPEN_RETRIG;
    return opened ? SMK_REPEAT_RETURN : SMK_REPEAT_NONE;
}

/* FADER BANK: it switches the bank and opens that bank's real mixer page (bank 0: MIXER, bank 1: KIT
 * LEVEL), which stays until a page button leaves it. With a step held it only switches the bank and says
 * which one. It never shows the brief peek. */
enum { SMK_BANK_PAGE, SMK_BANK_MESSAGE };
static inline uint32_t smk_bank_press_decide(uint32_t step_locked)
{
    return step_locked ? SMK_BANK_MESSAGE : SMK_BANK_PAGE;
}

/* A fader moved: the brief 1.6 s peek of the bank's mixer shows only off the mixer pages (MIXER, KIT
 * LEVEL), and not while a step is held. On a mixer page the move just updates the page. */
static inline uint32_t smk_fader_peek_wanted(uint32_t step_locked, uint32_t on_mixer_page)
{
    return !step_locked && !on_mixer_page;
}

/* HOME screen 4's PADS knob: what the 16 pads do where they are not the step grid / RETRIG / pattern pads. */
enum { SMK_PADS_DRUMS = 0, SMK_PADS_PUNCH = 1 };
/* The pads' job now: SMK_PADROUTE_CHORD (Chord mode, wins whenever the pads are free), SMK_PADROUTE_PUNCH (the
 * punch effects), SMK_PADROUTE_DRUMS (they play the drum track, on every such page) or none. grid_mode: the pads
 * are the step grid / RETRIG / pattern pads; es_mode: the SAVE menu is open. punch_page: br_punch_page().
 * chord_active: Chord mode is on and the selected track is a synth track. */
enum { SMK_PADROUTE_NONE, SMK_PADROUTE_PUNCH, SMK_PADROUTE_DRUMS, SMK_PADROUTE_CHORD };
static inline uint32_t smk_pad_route(uint32_t grid_mode, uint32_t es_mode, uint32_t punch_page, uint32_t pad_mode,
                                     uint32_t chord_active)
{
    if (grid_mode || es_mode) return SMK_PADROUTE_NONE;
    if (chord_active) return SMK_PADROUTE_CHORD;
    if (pad_mode == SMK_PADS_DRUMS) return SMK_PADROUTE_DRUMS;
    return punch_page ? SMK_PADROUTE_PUNCH : SMK_PADROUTE_NONE;
}
/* The pattern page's pads. They press the FM-1's keys (0..26, F3 up): pads 1 to 11 the eleven pattern keys
 * (the black keys). On ARRANGE's BLOCK screen pads 1 to 7 are instead the first seven white keys, which mute
 * tracks 1 to 3 and drum lanes 1 to 4 for the cursor block; the block's pattern is changed on ARRANGE.
 * Returns the key, or SMK_PAD_NO_KEY for a pad with no job. */
#define SMK_PAD_NO_KEY 0xFFu
#define SMK_BLOCK_MUTE_PADS 7u
static inline uint32_t smk_pattern_pad_key(uint32_t pad, uint32_t block_screen)
{
    static const uint8_t pattern_key[11] = {1, 3, 5, 8, 10, 13, 15, 17, 20, 22, 25};
    static const uint8_t mute_key[SMK_BLOCK_MUTE_PADS] = {0, 2, 4, 6, 7, 9, 11};
    if (block_screen) return pad < SMK_BLOCK_MUTE_PADS ? mute_key[pad] : SMK_PAD_NO_KEY;
    return pad < 11u ? pattern_key[pad] : SMK_PAD_NO_KEY;
}
/* BLOCK screen pad lights: pads 1 to 3 (tracks) blue, 4 to 7 (drum lanes) in the lane colours of the drum and
 * punch pads; full where the cursor block mutes, a sixth where it sounds, dark with no block under the cursor
 * and on pads 8 to 16. Writes r, g, b. */
static inline void smk_block_pad_rgb(uint32_t pad, uint32_t on_block, uint32_t mutes, uint8_t rgb[3])
{
    static const uint8_t color[SMK_BLOCK_MUTE_PADS][3] = {
        {3, 8, 24}, {3, 8, 24}, {3, 8, 24}, {20, 3, 2}, {19, 11, 1}, {2, 14, 21}, {12, 4, 18}};
    uint32_t i, dim;
    rgb[0] = rgb[1] = rgb[2] = 0u;
    if (pad >= SMK_BLOCK_MUTE_PADS || !on_block) return;
    dim = (mutes >> pad) & 1u ? 1u : 6u;
    for (i = 0; i < 3u; ++i) rgb[i] = (uint8_t)(color[pad][i] / dim);
}
/* Pad light divisor in DRUMS mode: full while held, a quarter otherwise. */
static inline uint32_t smk_drum_pad_dim(uint32_t held) { return held ? 1u : 4u; }

/* ---- Chord mode pads (pad 0 top-left; 0..7 the top row, 8..15 the bottom row) ----
 * 0 1 2 3 = DIM MIN MAJ SUS, 8 9 10 11 = 6 m7 M7 9, 12 = LOCK, 13 = KEY, 14 / 15 = VOICING - / +;
 * pads 4..7 are reserved and do nothing. */
enum { SMK_PADFN_NONE = -1, SMK_PADFN_KEY = 16, SMK_PADFN_VOICE_DOWN = 17, SMK_PADFN_VOICE_UP = 18 };
/* The function of a pad: SMK_CH_* (0..8, for smk_chord_func), SMK_PADFN_KEY / VOICE_*, or SMK_PADFN_NONE. */
static inline int smk_chord_pad_function(uint32_t pad)
{
    if (pad < 4u) return (int)(SMK_CH_DIM + pad);
    if (pad >= 8u && pad < 12u) return (int)(SMK_CH_E6 + (pad - 8u));
    if (pad == 12u) return SMK_CH_LOCK;
    if (pad == 13u) return SMK_PADFN_KEY;
    if (pad == 14u) return SMK_PADFN_VOICE_DOWN;
    if (pad == 15u) return SMK_PADFN_VOICE_UP;
    return SMK_PADFN_NONE;
}
static const char *const smk_pc_name[12] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};
/* One VOICING step, clamped to -12..12. */
static inline int32_t smk_chord_voicing_step(int32_t voicing, int32_t direction)
{
    voicing += direction > 0 ? 1 : direction < 0 ? -1 : 0;
    return voicing > 12 ? 12 : voicing < -12 ? -12 : voicing;
}
/* A chord pad's light divisor: 0 off (reserved pads), 1 full, 4 dim. held: bit per pad physically down.
 * Full when the pad is held, or (types / extensions) is the latched one while LOCK is on, or LOCK is on
 * (the LOCK pad), or Key Mode is on (the KEY pad). Voicing pads are full only while held. */
static inline uint32_t smk_chord_pad_dim(uint32_t pad, const smk_chord_t *s, uint32_t key_on, uint16_t held)
{
    int f = smk_chord_pad_function(pad);
    if (f == SMK_PADFN_NONE) return 0u;
    if (held >> pad & 1u) return 1u;
    if (f == SMK_CH_LOCK) return s->lock ? 1u : 4u;
    if (f == SMK_PADFN_KEY) return key_on ? 1u : 4u;
    if (f < (int)SMK_CH_E6) return s->lock && s->latch_type == (uint32_t)f + 1u ? 1u : 4u;
    if (f < (int)SMK_CH_LOCK) return s->lock && (s->latch_ext >> (f - SMK_CH_E6) & 1u) ? 1u : 4u;
    return 4u;
}
#endif
