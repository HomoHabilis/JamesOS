/* Check the text cell table and glyph coverage without firmware or a device. */
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include "../firmware/src/james_font.h"
#include "../firmware/src/james_font_hd.h"

int main(void) {
    for (unsigned c=32; c<=126; ++c) {
        uint32_t w=james_font_width((uint8_t)c);
        assert(w>0 && w<=8);
        /* Scale 2 draws everything scale 1 does. */
        assert(!james_hd_index_s1[c-32u] || james_hd_index_s2[c-32u]);
    }
    assert(james_font_width(0) == 5u && james_font_width(127) == 5u && james_font_width(255) == 5u);
    /* Numeric columns and values use the same cell width as the capitals. */
    for (unsigned c = '0'; c <= '9'; ++c)
        assert(james_font_width((uint8_t)c) == james_font_width('A'));
    assert(james_font_width(' ') == 3u && james_font_width('+') == 5u && james_font_width('M') == 6u);
    /* Capitals, digits and the marks the rescue, update and crash screens use have glyphs at both scales. */
    for (const char *p = "ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789-:/()"; *p; ++p)
        assert(james_hd_index_s1[(unsigned)*p-32u] && james_hd_index_s2[(unsigned)*p-32u]);
    puts("PASS: 95 text cells are bounded; capitals, digits and screen marks have glyphs at scales 1 and 2");
    return 0;
}
