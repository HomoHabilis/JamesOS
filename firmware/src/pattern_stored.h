/* SPDX-License-Identifier: GPL-3.0-only */
#ifndef FM1_PATTERN_STORED_H
#define FM1_PATTERN_STORED_H
#include "pattern_snapshot.h"
/* Part of the pattern owner (pattern_owner.c), in a header of its own so that the control protocol can use it
 * where the owner's select, copy and paste are macros (dinghy.c). */
/* A stored (not active) pattern, for the control protocol: read or changed while another
 * pattern plays. Foreground main loop only (where pattern switches are served); needs no
 * quiescence, because the live sequencer fields are not written. open decodes the pattern
 * into the staging snapshot, taken with the audio hand-over's own claim, and hands it out;
 * a pattern never used is BR_PS_STORED_UNUSED, or with create a blank one (not stored until
 * commit). commit encodes and replaces the stored copy; FULL changes nothing. Every open
 * that did not return BUSY, UNUSED or FAULT must be closed. BUSY: a switch is queued or in
 * flight, a project transaction holds the buffers, or pattern is the active one. */
enum { BR_PS_STORED_OK=0, BR_PS_STORED_BUSY, BR_PS_STORED_UNUSED, BR_PS_STORED_FULL, BR_PS_STORED_FAULT };
int br_ps_stored_open(uint32_t pattern, int create, br_pattern_snapshot **snapshot);
int br_ps_stored_commit(uint32_t pattern, const br_pattern_snapshot *snapshot);
void br_ps_stored_close(void);
/* Bytes the store holds, and the most a stored write may bring it to. */
void br_ps_stored_usage(uint32_t *bytes, uint32_t *limit);
#endif
