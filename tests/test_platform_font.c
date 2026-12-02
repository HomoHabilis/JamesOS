/* Test the actual one-shot renderer used by rescue, update and crash screens. */
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#define DINGHY_HOST 1
static uint16_t captured[240u * 40u];
static uint32_t captured_x, captured_y, captured_w, captured_h, blits, syncs;
static void lcd_sync(void) { ++syncs; }
static void lcd_blit(uint32_t x, uint32_t y, uint32_t w, uint32_t h, const uint16_t *pixels)
{
    uint32_t i;
    assert(w * h <= sizeof captured / sizeof captured[0]);
    captured_x=x; captured_y=y; captured_w=w; captured_h=h; ++blits;
    for (i=0; i<w*h; ++i) captured[i]=pixels[i];
}
#include "../firmware/src/gfx.c"

static void check(const char *s, uint32_t scale,
                  uint32_t box, int align)
{
    static uint16_t expected[240u * 40u];
    const int w = hd_text_width_scaled(s, (int32_t)scale);
    const int x = align == 1 ? ((int)box-w)/2 : align == 2 ? (int)box-w : 0;
    uint32_t i, ink = 0;
    assert(w <= (int)box);
    /* The reference: the interface's own text call on a black canvas of the box's size. */
    cv_begin(box, 8u*scale, C_BLACK);
    cv_oy=0; cv_ox=0;
    hd_text(x, 0, s, C_WHITE, (int32_t)scale);
    for (i=0; i<box*8u*scale; ++i) { expected[i]=cv_px[i]; ink += cv_px[i] != 0u; }
    assert(ink);
    cv_oy=-13; cv_ox=7;
    draw_text_box(0, 20, box, scale, s, C_WHITE, align);
    assert(cv_oy == -13 && cv_ox == 7 && captured_x == 0u && captured_y == 20u);
    assert(captured_w == box && captured_h == 8u*scale);
    for (i=0; i<box*captured_h; ++i) assert(captured[i] == expected[i]);
    for (; *s; ++s) assert(hd_text_index((uint8_t)*s, (int32_t)scale) || *s == ' ');   /* no missing-glyph box */
}
int main(void)
{
    const char *strings[] = {"JAMESOS USB RESCUE", "CONNECT USB", "OPEN THE INSTALLER",
        "UNKNOWN FLASH", "AUDIO OFF", "UPDATE", "PACKAGE", "CHECK HEAD", "LOADER",
        "CONFIRM", "RESTART", "DRY RUN OK", "FAILED", "UBOOT (USB)",
        "JAMESOS CRASH", "FFFFFFFF", "01234567"};
    uint32_t i;
    for (i=0; i<sizeof strings/sizeof strings[0]; ++i)
        check(strings[i], 2u, i >= 15u ? 220u : 240u, i >= 15u ? 0 : 1);
    check("JAMESOS USB RESCUE", 2u, 240u, 1);
    check("JAMESOS CRASH", 2u, 240u, 1);
    check("396 MHZ START CHECK FAILED", 1u, 240u, 1);
    check("S01 E00 T00 W00 R00/00 C01", 1u, 240u, 2);
    check("CLOCK ALREADY SET", 2u, 240u, 1);
    assert(blits == sizeof strings/sizeof strings[0]+5u && syncs == 3u*blits   /* cv_begin and the blit, plus the reference's cv_begin */);
    puts("PASS: update, rescue and crash text fits and is the interface's own text");
    return 0;
}
