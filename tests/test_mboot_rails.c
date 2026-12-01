/* SPDX-License-Identifier: GPL-3.0-only */
#include <assert.h>
#include <stdio.h>
#include "../firmware/hal/fm1_mboot_rails.h"

enum fault { NONE, READ_FAIL, READ_TIMEOUT, WRITE_FAIL, WRITE_TIMEOUT,
             BAD_READBACK, LOSE_CORE, LOSE_IRQ, LOSE_DOMAIN, WAIT_FAIL };
typedef struct {
    uint8_t regs[0x18];
    uint32_t reads, writes, waits, timeouts, inject_at;
    enum fault fault;
    int irq_off, held, timer, failed;
} model;

static model initial(unsigned domain, unsigned core)
{
    model m = { .irq_off = 1, .held = 1, .timer = 1 };
    m.regs[0] = 0x77u;
    m.regs[6] = 0xB0u | domain;
    m.regs[9] = 0x10u | core;
    return m;
}

static int read_reg(void *ctx, uint32_t reg, uint32_t *val)
{
    model *m = ctx;
    assert(m->irq_off && m->held && !m->failed);
    ++m->reads;
    *val = m->regs[reg];
    if (m->reads == m->inject_at && (m->fault == READ_FAIL || m->fault == READ_TIMEOUT)) {
        m->failed = 1;
        if (m->fault == READ_FAIL) return 0;
        ++m->timeouts;
    }
    return 1;
}

static int write_reg(void *ctx, uint32_t reg, uint32_t val)
{
    model *m = ctx;
    assert(!m->failed && m->irq_off && m->held && m->timer);
    assert(m->writes == m->waits);
    assert(reg == 6u || reg == 9u);
    if (reg == 9u) assert((m->regs[6] & 7u) == 7u);
    /* The model deliberately sets high bits. Each write advances just one
     * level and preserves every other bit of the entire register byte. */
    assert(val == m->regs[reg] + 1u);
    m->regs[reg] = (uint8_t)val;
    if (++m->writes != m->inject_at) return 1;
    switch (m->fault) {
    case WRITE_FAIL: m->failed = 1; return 0;
    case WRITE_TIMEOUT: m->failed = 1; ++m->timeouts; break;
    case BAD_READBACK: m->regs[reg] ^= 0x80u; break;
    case LOSE_CORE: m->held = 0; break;
    case LOSE_IRQ: m->irq_off = 0; break;
    default: break;
    }
    return 1;
}
static int wait_step(void *ctx)
{
    model *m = ctx;
    assert(!m->failed && m->irq_off && m->held);
    assert(++m->waits == m->writes);
    if (m->fault == LOSE_DOMAIN && m->waits == m->inject_at)
        --m->regs[6];
    if (m->fault == WAIT_FAIL && m->waits == m->inject_at) { m->failed = 1; return 0; }
    return 1;
}
static uint32_t timeout_count(void *ctx) { return ((model *)ctx)->timeouts; }
static int irq_disabled(void *ctx) { return ((model *)ctx)->irq_off; }
static int core_held(void *ctx) { return ((model *)ctx)->held; }
static int timer_ready(void *ctx) { return ((model *)ctx)->timer; }

static uint32_t run(model *m)
{
    fm1_vp_io_t io = {
        .ctx = m, .read = read_reg, .write = write_reg, .irq_disabled = irq_disabled,
        .core_held = core_held, .handoff_loop = wait_step, .timeouts = timeout_count,
        .timer_ready = timer_ready
    };
    fm1_vp_report_t report;
    uint32_t status = fm1_mboot_prepare_rails(&io, &report);
    assert(report.status == status && report.write_count == m->writes);
    assert(report.timeouts == m->timeouts);
    return status;
}

int main(void)
{
    model m;
    for (unsigned domain = 0; domain <= 7u; ++domain) {
        for (unsigned core = 0; core <= 15u; ++core) {
            m = initial(domain, core);
            if (domain < 3u || core < 11u) {
                assert(run(&m) == FM1_VP_INELIGIBLE && !m.writes);
            } else {
                assert(run(&m) == FM1_VP_OK && m.writes == 7u - domain + 15u - core);
                assert(m.waits == m.writes && m.regs[6] == 0xb7u && m.regs[9] == 0x1fu);
            }
        }
    }
    m = initial(3, 11);
    m.regs[0] = 0x08u;
    assert(run(&m) == FM1_VP_OK);
    unsigned total_reads = m.reads;
    for (unsigned at = 1; at <= total_reads; ++at) {
        for (enum fault f = READ_FAIL; f <= READ_TIMEOUT; ++f) {
            m = initial(3, 11); m.fault = f; m.inject_at = at;
            assert(run(&m) == FM1_VP_READ_ERROR && m.reads == at);
        }
    }
    for (unsigned at = 1; at <= 8; ++at) {
        const enum fault faults[] = { WRITE_FAIL, WRITE_TIMEOUT, BAD_READBACK, LOSE_CORE, LOSE_IRQ, WAIT_FAIL };
        const unsigned expected[] = { FM1_VP_WRITE_ERROR, FM1_VP_WRITE_ERROR, FM1_VP_READBACK_ERROR,
                                      FM1_VP_CORE_NOT_HELD, FM1_VP_IRQ_NOT_DISABLED, FM1_VP_WAIT_ERROR };
        for (unsigned i = 0; i < sizeof(faults)/sizeof(faults[0]); ++i) {
            m = initial(3, 11); m.fault = faults[i]; m.inject_at = at;
            assert(run(&m) == expected[i] && m.writes == at);
        }
    }
    m = initial(3, 11); m.fault = LOSE_DOMAIN; m.inject_at = 5;
    assert(run(&m) == FM1_VP_READBACK_ERROR && m.writes == 5);
    m = initial(3, 11); m.regs[0] = 0x0cu;
    assert(run(&m) == FM1_VP_UNSAFE_MODE && !m.writes);
    m = initial(3, 11); m.timeouts = 1;
    assert(run(&m) == FM1_VP_PREVIOUS_TIMEOUT && !m.reads && !m.writes);
    m = initial(3, 11); m.timer = 0;
    assert(run(&m) == FM1_VP_WAIT_ERROR && !m.writes);
    puts("PASS: m-bootloader pre-clock rail ramp and fault injection");
    return 0;
}
