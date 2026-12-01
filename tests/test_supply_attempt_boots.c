/* Host simulation uses the real supply policy and retained-attempt helpers.
 * No target boot or hardware I/O is performed. */
#include "../firmware/hal/fm1_vendor360_diag.h"
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
typedef struct {
  uint32_t r[32], reads, writes, fail_read, fail_write, timeouts;
} mock_t;
static int rd(void *p, uint32_t r, uint32_t *v) {
  mock_t *m = p;
  if (++m->reads == m->fail_read) {
    ++m->timeouts;
    return 0;
  }
  *v = m->r[r];
  return 1;
}
static int wr(void *p, uint32_t r, uint32_t v) {
  mock_t *m = p;
  ++m->writes;
  m->r[r] = v;
  if (m->writes == m->fail_write) {
    ++m->timeouts;
    return 0;
  }
  return 1;
}
static int hw_or(void *p, uint32_t r, uint32_t v) {
  mock_t *m = p;
  return wr(p, r, m->r[r] | v);
}
static int yes(void *p) {
  (void)p;
  return 1;
}
static uint32_t timeouts(void *p) { return ((mock_t *)p)->timeouts; }
static int eligible(void *p, const fm1_vp_sample_t *s) {
  (void)p;
  (void)s;
  return 1;
}
static fm1_vp_io_t ops(mock_t *m) {
  fm1_vp_io_t io = {m, rd, wr, yes, yes, yes, timeouts, eligible, hw_or, yes};
  return io;
}
static void setup(mock_t *m) {
  memset(m, 0, sizeof(*m));
  m->r[0] = 0x77;
  m->r[1] = 0x60;
  m->r[2] = 0x18;
  m->r[5] = 0x44;
  m->r[6] = 0x0c;
  m->r[9] = 0x1e;
  m->r[0x11] = 0x05;
  m->r[0x17] = 0x20;
}
static uint32_t boot(volatile fm1_vpd_attempt_t slots[2], mock_t *m,
                     uint32_t prior, int interrupt) {
  uint32_t seq = 0, rc;
  fm1_vp_report_t report;
  fm1_power_read_sample_t entry = {0};
  volatile fm1_vpd_attempt_t *intent;
  fm1_vp_io_t io = ops(m);
  if (fm1_vpd_requires_recovery(slots))
    return 100u;
  /* Same production preflight rule: an earlier error refuses without an intent.
   */
  if (prior)
    return FM1_VP_PREVIOUS_TIMEOUT;
  intent = fm1_vpd_attempt_begin(slots, 1u, 1u, 1u, 0u, 7u, &entry, &seq);
  assert(fm1_vpd_attempt_matches(intent, seq, 1u, 1u, 1u, 0u, 7u, &entry));
  if (interrupt)
    return 101u; /* power loss before a completion can be published */
  rc = fm1_vp_run(&io, 0u, &report);
  assert(report.write_count == m->writes);
  fm1_vpd_attempt_finish(slots, intent, rc, report.write_count);
  assert(fm1_vpd_completion_valid(slots, intent, rc, report.write_count));
  return rc;
}
int main(void) {
  volatile fm1_vpd_attempt_t slots[2];
  fm1_vpd_attempt_t before[2];
  mock_t m;
  memset((void *)slots, 0, sizeof(slots));
  memcpy(before, (const void *)slots, sizeof(before));
  setup(&m);
  assert(boot(slots, &m, 1u, 0) == FM1_VP_PREVIOUS_TIMEOUT);
  assert(!memcmp(before, (const void *)slots, sizeof(before)) &&
         !fm1_vpd_requires_recovery(slots));
  setup(&m);
  m.fail_read = 1;
  assert(boot(slots, &m, 0, 0) == FM1_VP_READ_ERROR && m.writes == 0);
  assert(!fm1_vpd_requires_recovery(slots)); /* next start must be eligible */
  /* A partially published or corrupt no-write completion is not proof: the
   * still-valid intent forces recovery on the next start. */
  {
    fm1_vpd_attempt_t saved = slots[1];
    slots[1].magic = 0;
    assert(fm1_vpd_requires_recovery(slots));
    slots[1] = saved;
  }
  setup(&m);
  assert(boot(slots, &m, 0, 0) == FM1_VP_OK && m.writes == 20);
  assert(!fm1_vpd_requires_recovery(slots));
  memset((void *)slots, 0, sizeof(slots));
  setup(&m);
  m.fail_write = 1;
  assert(boot(slots, &m, 0, 0) == FM1_VP_WRITE_ERROR && m.writes == 1);
  assert(fm1_vpd_requires_recovery(slots));
  setup(&m);
  assert(boot(slots, &m, 0, 0) == 100u && !m.writes);
  memset((void *)slots, 0, sizeof(slots));
  setup(&m);
  assert(boot(slots, &m, 0, 1) == 101u);
  assert(fm1_vpd_requires_recovery(slots));
  setup(&m);
  assert(boot(slots, &m, 0, 0) == 100u && !m.writes);
  puts("PASS: prior errors, pre-write faults, successful retry, ambiguous "
       "write and interrupted attempt");
}
