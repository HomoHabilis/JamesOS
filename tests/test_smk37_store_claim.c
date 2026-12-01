/* SPDX-License-Identifier: GPL-3.0-only */
/* SMK-37 store claim (src/platform.c smk37_claim_sector, smk37_store_enable) against a simulated 1 MiB flash.
 * run_smk37_units.py extracts the two real functions from platform.c into SMK37_STORE_CLAIM_SRC. */
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "smk37_flash_map.h"

static uint8_t flash[SMK37_FLASH_SIZE];
static uint8_t ota_flash_ok = 1u;
static unsigned erases, writes, parked, erase_fails;

static int st_read(uint32_t off, void *dst, uint32_t n)
{
    uint8_t *d = dst;
    while (n--) *d++ = flash[smk37_project_physical(off++)];
    return 0;
}
static int flash_worker_park(void) { ++parked; return 0; }
static int flash_worker_resume(void) { assert(parked); --parked; return 0; }
static void fm1_wdt_feed(void) {}
/* As the device's fl_erase4k and fl_write (hal/fm1_flash.h): they take logical offsets and translate
 * project offsets to physical sectors themselves. */
static int fl_erase4k(uint32_t off, uint32_t *took)
{
    *took = 0u;
    off = smk37_project_physical(off);
    assert(parked && !(off & 0xFFFu) && SMK37_APP_WRITE_OK(off, 0x1000u));
    assert(off < SMK37_STORE_HI);                       /* never the update area or the stock data above it */
    if (erase_fails) { --erase_fails; return -1; }
    memset(flash + off, 0xff, 0x1000u); ++erases; return 0;
}
static int fl_write(uint32_t off, const uint8_t *src, uint32_t n)
{
    off = smk37_project_physical(off);
    assert(parked && SMK37_APP_WRITE_OK(off, n));
    for (uint32_t i = 0; i < n; ++i) flash[off + i] &= src[i];
    ++writes; return 0;
}

#include SMK37_STORE_CLAIM_SRC

static const uint8_t tag[] = "JamesOS-K store 1";
static uint8_t snapshot[SMK37_FLASH_SIZE];

static void blank(void) { memset(flash, 0xff, sizeof flash); erases = writes = erase_fails = 0u; }
static int tagged(void) { return !memcmp(flash + SMK37_STORE_OWNER, tag, sizeof tag); }
static void fill(uint32_t phys, uint32_t n, uint8_t seed)
{ for (uint32_t i = 0; i < n; ++i) flash[phys + i] = (uint8_t)(seed + i * 37u); }
/* Everything outside the JamesOS-K store sectors is as it was. */
static void outside_unchanged(void)
{
    for (uint32_t o = 0; o < SMK37_FLASH_SIZE; ++o) {
        int store = (o >= SMK37_PROJECT_LO && o < SMK37_STORE_HI && (o & ~0xFFFu) != 0xAB000u && (o & ~0xFFFu) != 0xAF000u);
        if (!store) assert(flash[o] == snapshot[o]);
    }
}
static void store_erased_but_tag(void)
{
    for (uint32_t o = SMK37_PROJECT_LO; o < SMK37_STORE_HI; ++o) {
        uint32_t s = o & ~0xFFFu;
        if (s == 0xAB000u || s == 0xAF000u) continue;
        if (o >= SMK37_STORE_OWNER && o < SMK37_STORE_OWNER + sizeof tag) continue;
        assert(flash[o] == 0xffu);
    }
}
/* Stock settings data (VM) as a stock V004/V015/V016 keyboard may leave it: anywhere in 0x9B000-0xC0000. */
static void stock_vm(void)
{
    fill(0x9C000u, 0x1000u, 1);                      /* below the store: V015 VM start, kept */
    fill(0x9D000u, 0x400u, 2);                       /* first project sector */
    fill(0xA3000u, 0x1000u, 3);
    fill(0xAB000u, 0x30Fu, 4);                       /* the two skipped sectors: kept */
    fill(0xAF000u, 0x10u, 5);
    fill(0xB8FF0u, 0x10u, 6);                        /* last physical project sector, tail only */
    fill(SMK37_SETTINGS_LO + 0x800u, 0x20u, 7);
    fill(SMK37_STORE_OWNER, 0x40u, 8);               /* e.g. the spent stock update record */
    fill(SMK37_OTA_LO, 0x1000u, 9);                  /* staged loader: kept */
    fill(0xC0000u, 0x2000u, 10);                     /* Bluetooth and calibration: kept */
    fill(0xF4000u, 0x1000u, 11);
}

int main(void)
{
    /* erased store: claimed, nothing erased */
    blank(); assert(smk37_store_enable() == 1 && tagged() && !erases && writes == 1u);
    /* already claimed: accepted untouched, projects kept */
    fill(0x9D000u, 0x800u, 20); fill(0xB0000u, 0x100u, 21); memcpy(snapshot, flash, sizeof flash);
    writes = 0u; assert(smk37_store_enable() == 1 && !writes && !erases && !memcmp(snapshot, flash, sizeof flash));
    /* stock settings in project, settings and owner sectors: only those sectors erased, then claimed */
    blank(); stock_vm(); memcpy(snapshot, flash, sizeof flash);
    assert(smk37_store_enable() == 1 && tagged() && erases == 5u && writes == 1u);   /* 0x9D000, 0xA3000, 0xB8000, settings, owner */
    store_erased_but_tag(); outside_unchanged();
    assert(!memcmp(flash + 0xAB000u, snapshot + 0xAB000u, 0x1000u) && !memcmp(flash + 0xAF000u, snapshot + 0xAF000u, 0x1000u));
    /* data in every project sector, including those past the skipped sectors: all cleared */
    { uint8_t keep[2][0x1000]; memcpy(snapshot, flash, sizeof flash);
      blank(); for (uint32_t o = SMK37_PROJECT_LO; o < SMK37_PROJECT_HI; o += 0x1000u) fill(smk37_project_physical(o) + 0x800u, 4u, (uint8_t)o);
      fill(0xAB000u, 0x30Fu, 4); fill(0xAF000u, 0x10u, 5); memcpy(keep[0], flash + 0xAB000u, 0x1000u); memcpy(keep[1], flash + 0xAF000u, 0x1000u);
      assert(smk37_store_enable() == 1 && tagged() && erases == 26u); store_erased_but_tag();
      assert(!memcmp(keep[0], flash + 0xAB000u, 0x1000u) && !memcmp(keep[1], flash + 0xAF000u, 0x1000u));
      memcpy(flash, snapshot, sizeof flash); }
    /* the next start sees the tag and changes nothing */
    memcpy(snapshot, flash, sizeof flash); erases = writes = 0u;
    assert(smk37_store_enable() == 1 && !erases && !writes && !memcmp(snapshot, flash, sizeof flash));
    /* a failed erase: not claimed; the next start finishes the claim */
    blank(); stock_vm(); erase_fails = 1u;
    assert(smk37_store_enable() == 0 && !tagged());
    assert(smk37_store_enable() == 1 && tagged()); store_erased_but_tag();
    /* a torn tag (some bits programmed) is erased and written again */
    blank(); flash[SMK37_STORE_OWNER] = 'J'; flash[SMK37_STORE_OWNER + 1] = 0x21u;
    assert(smk37_store_enable() == 1 && tagged() && erases == 1u);
    /* unknown flash chip: never claimed, nothing erased */
    blank(); stock_vm(); ota_flash_ok = 0u; assert(smk37_store_enable() == 0 && !writes && !erases); ota_flash_ok = 1u;
    puts("SMK-37 store claim: ok");
    return 0;
}
