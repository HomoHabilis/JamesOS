/* SPDX-License-Identifier: GPL-3.0-only */
#include <assert.h>
#include <setjmp.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

static uint32_t model_read(uint32_t address);
static void model_write(uint32_t address, uint32_t value);
static jmp_buf watchdog;
#define FM1_MBOOT_CLOCK_HOST 1
#define MBC_READ(a) model_read(a)
#define MBC_WRITE(a, v) model_write(a, v)
#define MBC_SYNC() ((void)0)
#define MBC_HALT() longjmp(watchdog, 1)
#define MBC_RAM_LEAF
#include "../firmware/hal/fm1_mboot_clock_ram.h"

typedef struct { uint32_t address, value; } reg_t;
static reg_t regs[] = {
    {MBC_DIV, 0x10200}, {MBC_MUX, 0x1c1}, {MBC_SOURCE, 0x106},
    {MBC_PLL0_CTL, 0x45400203}, {MBC_PLL0_CONFIG, 0x3f503026},
    {MBC_PLL1_CTL, 0x0940022b}, {MBC_PLL1_CONFIG, 0x0750310c},
    {MBC_SFC_DIV, 1}, {MBC_T4_CTL, 9}, {MBC_T4_PERIOD, UINT32_MAX},
    {MBC_CACHE_CTL, 0x4000}, {MBC_SFC_CTL, 0}, {MBC_T4_CNT, 0xfffffff0}
};
static const reg_t expected[] = {
    {MBC_SOURCE, 0x140}, {MBC_PLL1_CTL, 0x09400228}, {MBC_PLL1_CONFIG, 0x075030c4},
    {MBC_PLL1_CTL, 0x09400229}, {MBC_PLL1_CTL, 0x0940022b}, {MBC_SOURCE, 0x107}
};
enum { NREG = sizeof(regs)/sizeof(regs[0]), NWRITE = sizeof(expected)/sizeof(expected[0]) };
static reg_t original[NREG];
static unsigned writes, drop_at, stall_after, drift_after;
static uint32_t written_at[NWRITE];

static uint32_t *at(uint32_t addr)
{
    for (unsigned i = 0; i < NREG; ++i)
        if (regs[i].address == addr) return &regs[i].value;
    assert(0 && "unexpected register");
    return 0;
}
static uint32_t model_read(uint32_t address)
{
    uint32_t *p = at(address);
    if (address == MBC_T4_CNT && writes != stall_after) *p += 24u;
    if (address == MBC_DIV && writes == drift_after) return *p ^ 0x100u;
    return *p;
}
static void model_write(uint32_t address, uint32_t value)
{
    assert(writes < NWRITE);
    assert(expected[writes].address == address && expected[writes].value == value);
    /* The main-clock mux is never written (0x101 stopped the CPU on hardware);
     * PLL1 is only touched while the CPU is parked on the main-PLL tap. */
    assert(address != MBC_MUX && *at(MBC_MUX) == 0x1c1u);
    if (address != MBC_SOURCE) assert((*at(MBC_SOURCE) & 0xffu) == 0x40u);
    written_at[writes++] = *at(MBC_T4_CNT);
    if (writes != drop_at) *at(address) = value;
}
static void reset(void)
{
    memcpy(regs, original, sizeof(regs));
    writes = drop_at = 0;
    drift_after = stall_after = UINT32_MAX;
}
static void expect_halt(void)
{
    if (!setjmp(watchdog)) {
        (void)fm1_mboot_clock_switch_ram();
        assert(0 && "attempted return to XIP");
    }
}
int main(void)
{
    memcpy(original, regs, sizeof(regs));
    reset();
    assert(fm1_mboot_clock_is_360());
    assert(fm1_mboot_clock_switch_ram() == 1 && writes == NWRITE);
    assert(written_at[1] - written_at[0] >= 20u * 24u);
    assert(written_at[4] - written_at[3] >= 100u * 24u);
    assert(written_at[5] - written_at[4] >= 900u * 24u);
    assert(*at(MBC_T4_CNT) - written_at[5] >= 20u * 24u);
    assert(*at(MBC_MUX) == 0x1c1u && *at(MBC_SOURCE) == 0x107u && *at(MBC_PLL1_CONFIG) == 0x075030c4u);
    assert(!fm1_mboot_clock_is_360());
    assert(fm1_mboot_clock_switch_ram() == 0 && writes == NWRITE);

    for (unsigned i = 0; i < 10; ++i) {
        reset();
        regs[i].value ^= 1;
        assert(fm1_mboot_clock_switch_ram() == 0 && writes == 0);
    }
    reset(); *at(MBC_CACHE_CTL) = 0;
    assert(!fm1_mboot_clock_switch_ram() && !writes);
    reset(); *at(MBC_SFC_CTL) = 0x80000000;
    assert(!fm1_mboot_clock_switch_ram() && !writes);
    reset(); stall_after = 0;
    assert(!fm1_mboot_clock_switch_ram() && !writes);

    for (unsigned n = 1; n <= NWRITE; ++n) {
        reset(); drop_at = n;
        expect_halt();
        assert(writes == n);
    }
    const unsigned waits[] = {1, 4, 5, 6};
    for (unsigned i = 0; i < sizeof(waits)/sizeof(waits[0]); ++i) {
        reset(); stall_after = waits[i];
        expect_halt();
        assert(writes == waits[i]);
    }
    reset(); drift_after = NWRITE;
    expect_halt();
    assert(writes == NWRITE);
    puts("PASS: guarded 360-to-396 switch parked on the main PLL, mux untouched, settles, every dropped write, stopped timer and final readback");
    return 0;
}
