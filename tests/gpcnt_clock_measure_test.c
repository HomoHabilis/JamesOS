#define FM1_CLOCK_MEASURE_NO_TARGET_ADAPTER 1
#include "../firmware/hal/fm1_clock_measure.h"

#include <assert.h>
#include <stdio.h>
#include <string.h>

typedef struct {
    uint32_t clk_con0, sys_div, clk_con1, t4_con, t4_cnt;
    uint32_t gpcnt_con, gpcnt_num;
    uint32_t original_clk_con1, original_gpcnt_con;
    uint32_t writes, irq_depth, irq_saves, irq_restores;
    uint32_t complete, elapsed_ticks, saw_running_config, timer_reads;
} mock_t;

static uint32_t mock_read(void *ctx, uint32_t address)
{
    mock_t *m = (mock_t *)ctx;
    if (address == FM1_CM_CLK_CON0_ADDR) return m->clk_con0;
    if (address == FM1_CM_SYS_DIV_ADDR) return m->sys_div;
    if (address == FM1_CM_CLK_CON1_ADDR) return m->clk_con1;
    if (address == FM1_CM_T4_CON_ADDR) return m->t4_con;
    if (address == FM1_CM_T4_PRD_ADDR) return 0xffffffffu;
    if (address == FM1_CM_T4_CNT_ADDR) {
        uint32_t value = m->t4_cnt;
        ++m->timer_reads;
        /* Make a regression to an unbounded read loop fail this test quickly. */
        if (!m->elapsed_ticks) assert(m->timer_reads <= FM1_CM_T4_STALL_POLLS + 1u);
        m->t4_cnt += m->elapsed_ticks;
        return value;
    }
    if (address == FM1_CM_GPCNT_NUM_ADDR) return m->gpcnt_num;
    if (address == FM1_CM_GPCNT_CON_ADDR) {
        if ((m->gpcnt_con & FM1_CM_CON_EN) && m->complete &&
            (uint32_t)(m->t4_cnt - 1000u) >= FM1_CM_SAMPLE_CYCLES) {
            m->gpcnt_con |= FM1_CM_CON_PND;
            m->gpcnt_num = 291271u; /* 53 1/3 MHz over 32*2^12 at 24 MHz */
        }
        if ((m->gpcnt_con & FM1_CM_CON_EN) &&
            (m->clk_con1 & FM1_CM_MUX_MASK) == FM1_CM_MUX_HSB &&
            ((m->gpcnt_con & FM1_CM_CON_GSS_MASK) >> 12) == FM1_CM_GSS_OSC &&
            ((m->gpcnt_con & FM1_CM_CON_CSS_MASK) >> 1) == FM1_CM_CSS_LSB &&
            ((m->gpcnt_con & FM1_CM_CON_GTS_MASK) >> 8) == FM1_CM_CYCLE)
            m->saw_running_config = 1u;
        return m->gpcnt_con;
    }
    assert(!"unexpected mock register read");
    return 0u;
}

static void mock_write(void *ctx, uint32_t address, uint32_t value)
{
    mock_t *m = (mock_t *)ctx;
    ++m->writes;
    if (address == FM1_CM_CLK_CON1_ADDR) { m->clk_con1 = value; return; }
    if (address == FM1_CM_GPCNT_CON_ADDR) {
        uint32_t pending = m->gpcnt_con & FM1_CM_CON_PND;
        if (value & FM1_CM_CON_CLR_PEND)
            pending = 0u; /* official CLR_PEND command semantics */
        m->gpcnt_con = (value & ~(FM1_CM_CON_CLR_PEND | FM1_CM_CON_PND)) | pending;
        if (!(m->gpcnt_con & FM1_CM_CON_EN))
            m->gpcnt_con &= ~FM1_CM_CON_PND;
        return;
    }
    assert(!"unexpected mock register write");
}

static uint32_t mock_irq_save(void *ctx)
{
    mock_t *m = (mock_t *)ctx;
    ++m->irq_saves;
    ++m->irq_depth;
    return m->irq_depth;
}

static void mock_irq_restore(void *ctx, uint32_t state)
{
    mock_t *m = (mock_t *)ctx;
    assert(m->irq_depth == state);
    --m->irq_depth;
    ++m->irq_restores;
}

static void init(mock_t *m)
{
    memset(m, 0, sizeof(*m));
    m->clk_con0 = FM1_CM_MAIN_SEL_PLL;
    m->sys_div = (FM1_CM_SYS_HSB_RAW << 16) | (FM1_CM_SYS_LSB_RAW << 8);
    m->clk_con1 = 0xA5A50000u; /* unrelated muxes must survive */
    m->t4_con = 0x4009u;
    m->t4_cnt = 1000u;
    m->gpcnt_con = 0x80000000u; /* arbitrary saved non-measurement config */
    m->original_clk_con1 = m->clk_con1;
    m->original_gpcnt_con = m->gpcnt_con;
    m->complete = 1u;
    m->elapsed_ticks = 1000u;
}

static fm1_clock_measure_result_t run(mock_t *m, uint32_t *lsb, uint32_t *sys,
                                      uint32_t *raw)
{
    const fm1_clock_measure_io_t io = {
        m, mock_read, mock_write, mock_irq_save, mock_irq_restore
    };
    return fm1_clock_measure_once(&io, lsb, sys, raw);
}

int main(void)
{
    mock_t m;
    uint32_t lsb, sys, raw, writes;

    init(&m);
    lsb = sys = raw = 0xDEADBEEFu;
    assert(run(&m, &lsb, &sys, &raw) == FM1_CM_OK);
    assert(m.saw_running_config);
    assert(m.clk_con1 == m.original_clk_con1);
    assert(m.gpcnt_con == m.original_gpcnt_con);
    assert(m.irq_depth == 0u && m.irq_saves == 2u && m.irq_restores == 2u);
    assert(lsb == 53333313u && sys == 319999878u && raw == 291271u);

    init(&m);
    m.clk_con1 |= FM1_CM_MUX_HSB;
    writes = m.writes;
    assert(run(&m, &lsb, &sys, &raw) == FM1_CM_BUSY);
    assert(m.writes == writes && m.irq_depth == 0u);

    init(&m);
    m.gpcnt_con |= FM1_CM_CON_PND;
    writes = m.writes;
    assert(run(&m, &lsb, &sys, &raw) == FM1_CM_BUSY);
    assert(m.writes == writes && m.irq_depth == 0u);

    init(&m);
    m.gpcnt_con |= FM1_CM_CON_EN;
    writes = m.writes;
    assert(run(&m, &lsb, &sys, &raw) == FM1_CM_BUSY);
    assert(m.writes == writes && m.irq_depth == 0u);

    init(&m);
    m.complete = 0u;
    assert(run(&m, &lsb, &sys, &raw) == FM1_CM_TIMEOUT);
    assert(m.clk_con1 == m.original_clk_con1);
    assert(m.gpcnt_con == m.original_gpcnt_con);
    assert(m.irq_depth == 0u && m.irq_saves == 2u && m.irq_restores == 2u);

    init(&m);
    m.t4_con = 0u;
    writes = m.writes;
    assert(run(&m, &lsb, &sys, &raw) == FM1_CM_BAD_T4);
    assert(m.writes == writes && m.irq_saves == 0u);

    init(&m);
    m.elapsed_ticks = 0u;
    lsb = sys = raw = 0xDEADBEEFu;
    assert(run(&m, &lsb, &sys, &raw) == FM1_CM_BAD_T4);
    assert(m.saw_running_config && m.timer_reads == FM1_CM_T4_STALL_POLLS + 1u);
    assert(m.clk_con1 == m.original_clk_con1 && m.gpcnt_con == m.original_gpcnt_con);
    assert(m.irq_depth == 0u && m.irq_saves == m.irq_restores);
    assert(lsb == 0xDEADBEEFu && sys == 0xDEADBEEFu && raw == 0xDEADBEEFu);

    init(&m);
    m.elapsed_ticks = 1u;
    assert(run(&m, &lsb, &sys, &raw) == FM1_CM_OK);
    assert(m.timer_reads > FM1_CM_T4_STALL_POLLS);
    assert(lsb == 53333313u && sys == 319999878u && raw == 291271u);

    puts("GPCNT clock measure mock tests passed");
    return 0;
}
