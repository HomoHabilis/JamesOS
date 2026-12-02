/* SPDX-License-Identifier: GPL-3.0-only */
#include <assert.h>
#include <stdint.h>
#include <stdio.h>

static uint32_t limits[0x400u/4u], reads;
static uint32_t guard_read(uint32_t addr)
{
    assert(addr >= 0x01eee000u && addr < 0x01eee400u && !(addr & 3u));
    ++reads;
    return limits[(addr - 0x01eee000u)/4u];
}
#define FM1_MBOOT_GUARD_READ(addr) guard_read(addr)
#include "../firmware/hal/fm1_mboot_guard.h"

int main(void)
{
    const uint32_t start = 0x01c08020u, end = start + 40u;
    assert(!fm1_mboot_leaf_writable(end, start));
    assert(!fm1_mboot_leaf_executable(start, start));
    assert(!fm1_mboot_leaf_writable(0u, start));
    assert(!fm1_mboot_leaf_executable(start, 0xffffffffu));
    assert(reads == 0);
    assert(fm1_mboot_leaf_writable(start, end));
    assert(fm1_mboot_leaf_executable(start, end));
    limits[0x348/4] = 0x100u;
    assert(!fm1_mboot_leaf_writable(start, end));

    for (unsigned slot = 0; slot < 8; ++slot) {
        limits[0x348/4] = 1u << slot;
        uint32_t *low = &limits[0x2c0/4 + slot], *high = &limits[0x280/4 + slot];
        *low = start - 32u; *high = start - 1u;
        assert(fm1_mboot_leaf_writable(start, end));
        *high = start;
        assert(!fm1_mboot_leaf_writable(start, end));
        *low = end; *high = end;
        assert(!fm1_mboot_leaf_writable(start, end)); /* last cache line */
        *low = start + 64u; *high = *low;
        assert(fm1_mboot_leaf_writable(start, end));
        *high = *low - 1u;
        assert(!fm1_mboot_leaf_writable(start, end));
    }
    limits[0x348/4] = 0;
    assert(fm1_mboot_leaf_writable(start, end));

    limits[0x384/4] = 0x02000120u; limits[0x380/4] = 0x02080000u;
    limits[0x38c/4] = 0x01c00000u; limits[0x388/4] = 0x01c07effu;
    assert(!fm1_mboot_leaf_executable(start, end)); /* usual run-time PC guard */
    limits[0x38c/4] = start; limits[0x388/4] = end - 1u;
    assert(fm1_mboot_leaf_executable(start, end));
    --limits[0x388/4];
    assert(!fm1_mboot_leaf_executable(start, end));
    limits[0x384/4] = start; limits[0x380/4] = end - 1u;
    assert(fm1_mboot_leaf_executable(start, end));
    limits[0x388/4] = start - 1u;
    assert(!fm1_mboot_leaf_executable(start, end)); /* malformed second window */
    puts("PASS: early SRAM write slots and PC windows");
}
