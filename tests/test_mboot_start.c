/* SPDX-License-Identifier: GPL-3.0-only */
/* Real pre-supply orchestration, selector ramp, 396 measurement acceptance
 * and retained intent. Only target peripherals and the RAM leaf are modeled. */
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "../firmware/hal/fm1_vendor360_diag.h"

enum fault { NO_FAULT, LOST_CORE, LIVE_IRQ, TIMER_BAD, SOURCE_BAD, COUNT_BAD_360,
             LOAD_BAD, RAMP_FAIL, GUARD_AFTER_COPY, LEAF_REFUSES, POST_SOURCE_BAD,
             COUNT_BAD_396, FREQ_BAD_396, COUNTER_BUSY, INTERRUPTED };
static struct {
    uint32_t regs[32], source, reads, writes, loader_calls, leaf_calls, samples;
    int held, masked, timer;
    enum fault fault;
} m;

static int fm1_mboot_clock_is_360(void) { return m.source == 6 && m.fault != SOURCE_BAD; }
static int fm1_mboot_load_leaf(void)
{
    assert(!m.loader_calls++ && !m.writes && m.samples == 1u);
    if (m.fault == GUARD_AFTER_COPY) m.held = 0;
    return m.fault != LOAD_BAD;
}
static int fm1_mboot_clock_switch_ram(void)
{
    assert(!m.leaf_calls++ && m.held && m.masked && m.timer);
    assert(m.regs[6] == 0xb7u && m.regs[9] == 0x1fu);
    if (m.fault == LEAF_REFUSES) return 0;
    m.source = 7;
    return 1;
}
static int fm1_vp_target_clock_ok(void) { return m.source == 7 && m.fault != POST_SOURCE_BAD; }

enum { FM1_CM_OK = 0 };
static int fm1_clock_measure_once_target(uint32_t *lsb, uint32_t *sys, uint32_t *count)
{
    ++m.samples;
    *lsb = m.source == 7 ? 66000000u : 60000000u;
    *sys = *lsb * 6u;
    *count = m.source == 7 ? 360448u : 327680u;
    if (m.fault == COUNTER_BUSY) return 1;
    if (m.fault == COUNT_BAD_360 && m.source == 6) *count += 40000u; /* raw and scaled disagree */
    if (m.fault == COUNT_BAD_396 && m.source == 7) *count = UINT32_MAX;
    if (m.fault == FREQ_BAD_396 && m.source == 7) *sys = 360000000u;
    return FM1_CM_OK;
}
#define FM1_MBOOT_START_HOST_MODEL 1
#define FL_FAR(fn) (fn)
#include "../firmware/hal/fm1_mboot_start.h"

static int read_reg(void *p, uint32_t reg, uint32_t *val)
{ (void)p; ++m.reads; *val = m.regs[reg]; return 1; }
static int write_reg(void *p, uint32_t reg, uint32_t val)
{
    (void)p;
    assert(m.source == 6 && m.samples == 1 && m.loader_calls == 1 && !m.leaf_calls);
    m.regs[reg] = val;
    ++m.writes;
    return !(m.fault == RAMP_FAIL && m.writes == 3u);
}
static int held(void *p) { (void)p; return m.held; }
static int masked(void *p) { (void)p; return m.masked; }
static int timer(void *p) { (void)p; return m.timer; }
static uint32_t timeouts(void *p) { (void)p; return 0; }
static const fm1_vp_io_t io = {
    .read = read_reg, .write = write_reg, .core_held = held, .irq_disabled = masked,
    .timer_ready = timer, .handoff_loop = timer, .timeouts = timeouts,
};

static void check(uint32_t source, uint32_t recorded_source, int high_rails, enum fault fault,
                  uint32_t expected, uint32_t counted, unsigned samples, unsigned loads, unsigned leaves)
{
    fm1_vpd_attempt_t slots[2] = {{0}};
    fm1_power_read_sample_t entry = {0};
    uint32_t seq, writes = UINT32_MAX;
    memset(&m, 0, sizeof(m));
    m.regs[0] = 0x04u;
    m.regs[6] = high_rails ? 0xb7u : 0xb3u;
    m.regs[9] = high_rails ? 0x1fu : 0x1bu;
    m.source = source;
    m.held = fault != LOST_CORE;
    m.masked = fault != LIVE_IRQ;
    m.timer = fault != TIMER_BAD;
    m.fault = fault;

    volatile fm1_vpd_attempt_t *intent = fm1_vpd_attempt_begin(slots, 1, 1, 1, 0, recorded_source, &entry, &seq);
    assert(fm1_vpd_requires_recovery(slots));
    uint32_t status = fm1_mboot_before_supply(&io, recorded_source, &writes);
    assert(status == expected && writes == counted);
    assert(m.samples == samples && m.loader_calls == loads && m.leaf_calls == leaves);
    assert(writes == m.writes + (m.leaf_calls && fault != LEAF_REFUSES ? 1u : 0u));
    if (fault == INTERRUPTED) {
        /* Any power cut after the leaf and before finishing the supply policy. */
        assert(fm1_vpd_requires_recovery(slots));
    } else {
        fm1_vpd_attempt_finish(slots, intent, status, writes);
        assert(fm1_vpd_completion_valid(slots, intent, status, writes));
        assert(fm1_vpd_requires_recovery(slots) == (status != FM1_VP_OK && writes != 0u));
    }
}

int main(void)
{
    check(6,6,0,NO_FAULT,       FM1_VP_OK,             9,2,1,1);
    check(6,6,1,NO_FAULT,       FM1_VP_OK,             1,2,1,1);
    check(7,7,1,NO_FAULT,       FM1_VP_OK,             0,1,0,0);
    check(7,2,0,NO_FAULT,       FM1_VP_INELIGIBLE,     0,0,0,0);
    check(6,6,0,LOST_CORE,      FM1_VP_CORE_NOT_HELD,  0,0,0,0);
    check(6,6,0,LIVE_IRQ,       FM1_VP_IRQ_NOT_DISABLED,0,0,0,0);
    check(6,6,0,TIMER_BAD,      FM1_VP_WAIT_ERROR,     0,0,0,0);
    check(6,6,0,SOURCE_BAD,     FM1_VP_INELIGIBLE,     0,0,0,0);
    check(6,6,0,COUNT_BAD_360,  FM1_VP_INELIGIBLE,     0,1,0,0);
    check(6,6,0,COUNTER_BUSY,   FM1_VP_INELIGIBLE,     0,1,0,0);
    check(6,6,0,LOAD_BAD,       FM1_VP_READBACK_ERROR, 0,1,1,0);
    check(6,6,0,GUARD_AFTER_COPY,FM1_VP_CORE_NOT_HELD, 0,1,1,0);
    check(6,6,0,RAMP_FAIL,      FM1_VP_WRITE_ERROR,    3,1,1,0);
    check(6,6,0,LEAF_REFUSES,   FM1_VP_INELIGIBLE,     8,1,1,1);
    check(6,6,1,LEAF_REFUSES,   FM1_VP_INELIGIBLE,     0,1,1,1);
    check(6,6,1,POST_SOURCE_BAD,FM1_VP_INELIGIBLE,     1,1,1,1);
    check(6,6,1,COUNT_BAD_396,  FM1_VP_INELIGIBLE,     1,2,1,1);
    check(6,6,0,FREQ_BAD_396,   FM1_VP_INELIGIBLE,     9,2,1,1);
    check(7,7,1,COUNT_BAD_396,  FM1_VP_INELIGIBLE,     0,1,0,0);
    check(6,6,0,INTERRUPTED,    FM1_VP_OK,             9,2,1,1);
    puts("PASS: m-bootloader startup sequence, clock measurement and retained failure accounting");
    return 0;
}
