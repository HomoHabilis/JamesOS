/* Whole-unit poly lends all three non-global delay rings. The selected
 * physical row must also be cleared when the voice memory is returned. */
#define BR_FX_GLOBAL_DELAY 1
#define main reconstruction_fixture_main
#include "test_partial_frame_reconstruction.c"
#undef main

int main(void)
{
    for (uint32_t selected = 0u; selected < BR_SYNTH_PARTS; ++selected) {
        void *buffer = 0;
        uint32_t bytes = 0u;
        configure(BR_KIT_808, 0u);
        br_fx_init();
        br_delay_line[0][0] = 12345; br_delay_line[0][BR_FX_DELAY_SAMPLES - 1u] = -12345;
        assert(br_fx_poly_loan_acquire(selected, 3u * sizeof br_delay_line[0], &buffer, &bytes));
        assert(buffer == br_delay_line[1] && bytes == 3u * sizeof br_delay_line[0]);
        for (uint32_t p = 1u; p < BR_PARTS; ++p) {
            br_delay_line[p][0] = (int16_t)(100 + p);
            br_delay_line[p][BR_FX_DELAY_SAMPLES - 1u] = (int16_t)(-100 - (int32_t)p);
        }
        assert(br_fx_poly_loan_release());
        assert(br_delay_line[0][0] == 12345 && br_delay_line[0][BR_FX_DELAY_SAMPLES - 1u] == -12345);
        for (uint32_t p = 1u; p < BR_PARTS; ++p) {
            assert(br_delay_line[p][0] == 0 && br_delay_line[p][BR_FX_DELAY_SAMPLES - 1u] == 0);
            assert(br_fx_delay_alias[p] == br_delay_line[p]);
        }
    }
    puts("PASS global delay reserves ring 0 and clears all returned poly rings");
    return 0;
}
