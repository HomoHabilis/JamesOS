/* Actual FM-1 scanner with mocked GPIO and TIMER4; no hardware. */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../firmware/hal/fm1_gpio.h"
static volatile uint32_t regs[8][16];
#undef FM1_PR
#define FM1_PR(p, r) (regs[(p)][(r) / 4u])
static uint32_t fake_clock, write_cost, captured, rising, latches;
static uint64_t tick_elapsed, shortened_cases;
static uint32_t fake_ticks(void) { return fake_clock++; }
static void fake_write(uint32_t port, uint32_t value)
{
    uint32_t old = FM1_PR(port, FM1_OUT);
    FM1_PR(port, FM1_OUT) = value;
    fake_clock += write_cost;
    if (port == FM1_PA && !(old & 8u) && (value & 8u)) {
        captured = (captured << 1) | ((value >> 4) & 1u);
        ++rising;
    }
    if (port == FM1_PA && !(old & 2u) && (value & 2u)) {
        if ((value & ((1u << 9) | (1u << 10))) ||
            (FM1_PR(FM1_PH, FM1_OUT) & ((1u << 6) | (1u << 9)))) abort();
        ++latches;
    }
}
#define FM1_INPUT_TICKS() fake_ticks()
#define FM1_INPUT_GPIO_OUT_WRITE(port, value) fake_write((port), (value))
#include "../firmware/hal/fm1_input.h"

static void hex_bytes(const volatile uint8_t *p, uint32_t count)
{
    for (uint32_t i = 0; i < count; ++i) printf("%02x", p[i]);
}
static void scenario(uint32_t cost)
{
    memset((void *)regs, 0, sizeof regs);
    memset((void *)&fm1_in, 0, sizeof fm1_in);
    memset(fm1_led, 0, sizeof fm1_led);
    memset(fm1_led_mid, 0, sizeof fm1_led_mid);
    memset(fm1_led_dim, 0, sizeof fm1_led_dim);
    memset(fm1_led_bg, 0, sizeof fm1_led_bg);
    fm1__tick_col = 0u; write_cost = cost; fm1_led_bg_ns = 2000u;
    for (uint32_t i = 0; i < FM1_NENC; ++i) fm1_in.enc_prev[i] = fm1_in.enc_last[i] = 0xffu;
    /* Adjacent columns cover no pulse, each layer, bright overlap and mixed priority. */
    for (uint32_t i = 0; i < FM1_NCOL; ++i) {
        fm1_led[i] = i % 3u == 0u ? 0x02u : 0u;
        fm1_led_mid[i] = i % 4u == 0u ? 0x06u : i % 4u == 1u ? 0x04u : 0u;
        fm1_led_dim[i] = i % 3u == 1u ? 0x08u : i % 3u == 2u ? 0x06u : 0u;
        fm1_led_bg[i] = i % 2u ? 0x10u : 0u;
    }
    for (uint32_t t = 0; t < 440u; ++t) {
        uint32_t p = fm1__tick_col, n = (p + 1u) % FM1_NCOL;
        uint32_t expected = 0xffffu ^ (1u << n) ^ (n < 2u ? 1u << (11u + n) : 0u);
        /* Exercise presses, releases and changing row 0/5 encoder inputs. */
        uint32_t raw = ((t / 11u) * 13u + p * 7u) & 63u;
        FM1_PR(FM1_PA, FM1_IN) = ~((raw & 1u) | ((raw & 0x1eu) << 4));
        FM1_PR(FM1_PB, FM1_IN) = ~((raw & 0x20u) << 2);
        fake_clock = 0xffffff00u + t * 2400u; /* includes TIMER4 wrap */
        uint32_t start = fake_clock;
        captured = rising = latches = 0u;
        fm1_input_tick();
        if (rising != 16u || latches != 1u || captured != expected ||
            fm1__tick_col != n || fm1_in.raw[p] != raw) abort();
        tick_elapsed += (uint32_t)(fake_clock - start);
        if ((uint32_t)(fake_clock - start) < 360u) ++shortened_cases;
        /* Compare logical scan/debounce/encoder state; timestamps intentionally differ. */
        printf("%u:%u:%04x:%08x:%08x:%08x:%08x:%08x:%u:", cost, t, captured,
               fm1_in.notes, fm1_in.buttons, fm1_in.pressed, fm1_in.released,
               fm1_in.notes_pressed, fm1_in.frames);
        hex_bytes(fm1_in.raw, FM1_NCOL); putchar(':');
        hex_bytes(fm1_in.cnt, FM1_NKEY); putchar(':');
        hex_bytes(fm1_in.enc_prev, FM1_NENC); putchar(':');
        hex_bytes(fm1_in.enc_last, FM1_NENC); putchar(':');
        hex_bytes(fm1_in.enc_rest, FM1_NENC); putchar(':');
        for (uint32_t k = 0; k < FM1_NENC; ++k)
            printf("%04x%02x%04x", fm1_in.enc_still[k], (uint8_t)fm1_in.enc_sub[k], (uint16_t)fm1_in.enc_steps[k]);
        putchar('\n');
    }
}
int main(void)
{
    scenario(1u); scenario(8u);
    fprintf(stderr, "%llu %llu\n", (unsigned long long)tick_elapsed, (unsigned long long)shortened_cases);
    return ferror(stdout) ? 1 : 0;
}
