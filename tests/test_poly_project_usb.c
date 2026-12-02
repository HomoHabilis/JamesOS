/* SPDX-License-Identifier: GPL-3.0-only */
/* The control protocol's PROJECT_SAVE and PROJECT_LOAD while polyphony is on and a tail still rings.
 * Build 3506 silenced the tail by rebuilding every track's engine (br_engine_init) with polyphony left on:
 * the poly voices lie over the same memory, and the next block rendered one from rebuilt memory (a frame
 * count of 0x0304ffe0 on the unit, a write through all of RAM). Both commands must leave polyphony first.
 * Run by tests/run_poly_ui.py; under the address sanitizer the old code stops in plaits_render. */
#define POLY_UI_HOST_TEST 1
#include "poly_ui_host.h"
#include <stdio.h>
#include <stdlib.h>
#define CHECK(x) do { if (!(x)) { printf("FAIL line %d: %s\n", __LINE__, #x); exit(1); } } while (0)
static int32_t blk[2u * HALF_FRAMES];
static uint64_t energy;
static void tick(void)
{
    uint32_t i;
    ++fm1_ms; br_app_tick(); memset(blk, 0, sizeof blk); app_audio(blk, HALF_FRAMES);
    for (i = 0u; i < 2u * HALF_FRAMES; ++i) energy += (uint64_t)((int64_t)blk[i] * blk[i] >> 16);
}
static void ticks(uint32_t n) { while (n--) tick(); }
static void keys(uint32_t mask) { host_note_pressed |= mask & ~fm1_in.notes; fm1_in.notes = mask; ticks(3); }
static uint8_t reply[160];
static uint32_t request(uint32_t cmd, const uint8_t *body, uint32_t n)
{
    static uint8_t msg[600], wire[700]; uint32_t i, sum = 0u, w; static uint32_t seq;
    msg[0] = 1u; msg[1] = 0u; msg[2] = (uint8_t)++seq; msg[3] = (uint8_t)cmd; msg[4] = (uint8_t)n; msg[5] = (uint8_t)(n >> 8);
    if (n) memcpy(msg + 6, body, n);
    for (i = 0; i < 6u + n; ++i) sum += msg[i];
    msg[6u + n] = (uint8_t)~sum;
    wire[0] = 0x7D; wire[1] = 0x4A; wire[2] = 0x43; w = 3u + jcp_pack7(msg, 7u + n, wire + 3);
    jcp_host_len = 0u; br_jcp_frame(wire, w);
    if (!jcp_host_len) return 0xFFu;
    jcp_unpack7(jcp_host_out + 4, jcp_host_len - 5u, msg, sizeof msg); memcpy(reply, msg + 6, 100);
    return reply[0];
}
static void wait_poly(void)
{
    uint32_t i;
    for (i = 0u; i < 4000u && !br_poly_mode_active(); ++i) tick();
    CHECK(br_poly_mode_active());
}
static void voices_sane(void)                       /* every voice's queue of rendered frames is within its 64 */
{
    uint32_t i, count;
    for (i = 0u; i < br_poly_scheduler.source.allocator.limit; ++i) {
        uint8_t *v = br_poly_scheduler.source.storage.voice[i];
        if (!v) continue;
        memcpy(&count, v + plaits_state_header_bytes - 16u, 4);
        CHECK(count <= 64u);
    }
}
static void ringing_chord(void)                     /* a chord, let go: its tail still sounds */
{
    keys(1u | 1u << 4 | 1u << 7); ticks(200); keys(0u); ticks(20);
    CHECK(br_poly_mode_active());
    CHECK(!(br_engine_quiet() && br_fx_quiet()));
}
static void command(uint32_t cmd, const uint8_t *body, uint32_t n)
{
    uint32_t r = request(cmd, body, n), i;
    for (i = 0u; i < 200u && r == JCP_BUSY; ++i) { tick(); r = request(cmd, body, n); }   /* a client asks again */
    if (r != JCP_OK) printf("command 0x%02x: status %u \"%s\"\n", cmd, r, (const char *)reply + 2);
    CHECK(r == JCP_OK);
    CHECK(!br_poly_mode_active());                  /* the engines were not rebuilt under the poly voices */
}
int main(void)
{
    static const uint8_t hello[8] = {0x34, 0x12, 1, 1, 1, 'T', 0, 0};
    /* This host binds no project store, so every slot scans as unreadable (USED DATA): the save carries the
     * replace flag (0x40), which the protocol asks for before it saves over such a slot. */
    static const uint8_t save[7] = {4 | 0x40, 'D', 'A', 'W', 'N', ' ', '1'}, load[1] = {4};
    uint64_t before;
    br_app_init(); fm1_ms = 2000;
    br_part[0].sound.voice_mode = 2u; tick();
    br_load_preset(br_ui.part, BR_FIRST_PLAITS + 8u); ticks(3);
    wait_poly();
    CHECK(request(0x01, hello, 8) == JCP_OK);

    ringing_chord();
    command(0x52, save, 7);                         /* PROJECT_SAVE */
    ticks(50); wait_poly();
    before = energy; ringing_chord(); ticks(200);
    CHECK(energy > before); voices_sane();

    command(0x51, load, 1);                         /* PROJECT_LOAD of the slot just written, tail ringing */
    ticks(50); wait_poly();
    before = energy; ringing_chord(); ticks(200);
    CHECK(energy > before); voices_sane();
    printf("poly project usb: ok\n");
    return 0;
}
