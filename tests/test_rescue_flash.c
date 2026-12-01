/* Exercise real recovery entry and OTA dispatch with mocked hardware. */
#include "../firmware/product.h"
#include "../firmware/src/start_note.h"
#include <assert.h>
#include <setjmp.h>
#include <stdint.h>
#include <string.h>
#define FM1_TICKS_PER_US 1u
#define FL_FAR(fn) fn
#define APP_NAME "TEST"
#define C_BLACK 0
#define C_WHITE 1
static jmp_buf returned;
static uint32_t recovery_active, fm1_ms;
static uint8_t flash_ok, ota_flash_ok;
static struct {
  uint32_t pending;
} bootguard;
static struct {
  int uboot_req, ota_req;
} usb;
static struct {
  int buttons;
} fm1_in;
volatile fm1_start_note_t fm1_start_note;
static unsigned tick, probe_calls, park_calls, resume_calls, ota_calls;
static int probe_known, fail_park, fail_resume;
static char flash_message[40];
static uint32_t fm1_ticks(void) { return ++tick; }
static void fm1_wdt_feed(void) {}
static void usb_poll(void) {}
static void usb_retry(uint32_t t) { (void)t; }
static void usb_detach(void) {}
static void fm1_delay_ms(int ms) { (void)ms; }
static void bootguard_clear(void *p) { (void)p; }
static void fm1_enter_uboot(void) {}
static void ota_service(void) {}
static void ota_session(void) { ++ota_calls; }
static void fm1_input_init(void) {}
static void fm1_input_scan(void) {}
static int bootguard_manual(int b) {
  (void)b;
  return 0;
}
static int flash_worker_park(void) {
  ++park_calls;
  return fail_park;
}
static int flash_worker_resume(void) {
  ++resume_calls;
  return fail_resume;
}
static int fl_jedec_ram(void) {
  ++probe_calls;
  return probe_known;
}
static int fl_jedec_known(int id) { return id; }
static void lcd_init(void) {}
static void lcd_fill(int x, int y, int w, int h, int color) {
  (void)x;
  (void)y;
  (void)w;
  (void)h;
  (void)color;
}
static void draw_text_box(int x, int y, int w, unsigned size, const char *text,
                          int color, int scale) {
  (void)x;
  (void)w;
  (void)size;
  (void)color;
  (void)scale;
  if (y == 124) {
    strncpy(flash_message, text, sizeof(flash_message) - 1);
    flash_message[sizeof(flash_message) - 1] = 0;
  }
}
static void lcd_sync(void) {}
static void usb_start(void) { longjmp(returned, 1); }
#include "../firmware/src/recovery.c"
static void check(int known, int park_failed, int resume_failed) {
  int expected = known && !park_failed && !resume_failed;
  /* Same BSS state as the early preflight-failure route: no earlier SMK probe.
   */
  flash_ok = ota_flash_ok = 0;
  recovery_active = 0;
  usb.ota_req = 0;
  probe_calls = park_calls = resume_calls = ota_calls = 0;
  probe_known = known;
  fail_park = park_failed;
  fail_resume = resume_failed;
  flash_message[0] = 0;
  if (!setjmp(returned))
    recovery_main();
  assert(recovery_active && bootguard.pending == 2);
  assert(park_calls == 1 && probe_calls == (unsigned)!park_failed &&
         resume_calls == (unsigned)!park_failed);
  assert(!strcmp(flash_message,
                 expected ? "OPEN THE INSTALLER" : "UNKNOWN FLASH"));
#if BR_PRODUCT_SMK37
  assert(ota_flash_ok == expected);
#else
  assert(flash_ok == expected);
#endif
  usb.ota_req = 1;
  recovery_step();
  assert(!usb.ota_req && ota_calls == (unsigned)expected);
}
int main(void) {
  check(1, 0, 0);
  check(0, 0, 0);
  check(1, 1, 0);
  check(1, 0, 1);
  return 0;
}
