#!/usr/bin/env python3
"""SMK-37 keybed scan (firmware/hal/smk37/smk37_input.h smk__keys): the real function, cut out of the header
and built with stand-ins for the matrix reads, against frame-by-frame contact sequences. Host only; never
touches hardware. Checks that a one-frame misread (both contacts, or contact 2 alone, for one frame) plays
nothing, while real presses, fast strikes and releases behave as before."""
import argparse, re, subprocess, tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
ap = argparse.ArgumentParser(description=__doc__)
ap.add_argument('--reuse-dsp', action='store_true', help='accepted for the suite runner; no DSP objects are used')
ap.parse_args()
src = (ROOT / 'firmware/hal/smk37/smk37_input.h').read_text()
m = re.search(r'static SMK_SCAN void smk__keys\(uint32_t now\)\n\{.*?\n\}\n', src, re.S)
assert m, 'smk__keys not found'
keys_fn = m.group(0).replace('static SMK_SCAN void', 'static void')
rel = re.search(r'#define SMK_KEY_REL (\d+)u', src).group(1)

harness = r'''
#include <stdint.h>
#include <stdio.h>
#include <assert.h>
#define FM1_NKEY 1u
#define SMK_KEY_REL %(rel)su
#define FM1_TICKS_PER_US 24u
static const uint8_t SMK_KEYC[1][2] = {{0x00, 0x01}};    /* contact 1 = bit 0, contact 2 = bit 1 */
static struct { uint8_t ks_stab[1], ks_rel[1]; uint32_t ks_t1[1]; } fm1_in;
static uint32_t raw;                                      /* this frame's contacts */
static uint32_t smk__closed(uint32_t code) { return (raw >> (code & 15u)) & 1u; }
static uint32_t smk_trim_key[1];
static uint32_t smk_curve(uint32_t trim, uint32_t x) { (void)trim; return x; }
static uint32_t smk_vel7(uint32_t x) { return x; }        /* reports x = 0x3FF - T */
static int events, last_vel = -1;
static void smk__key_event(uint32_t k, uint32_t vel) { (void)k; ++events; last_vel = (int)vel; }
%(fn)s
#define FRAME (1600u * FM1_TICKS_PER_US)                  /* 1.6 ms in ticks */
static uint32_t t;
static void run(const char *frames)                       /* one char per frame: 0..3 = contact bits */
{
    for (const char *f = frames; *f; ++f) { raw = (uint32_t)(*f - '0'); t += FRAME; smk__keys(t); }
}
static void reset(void) { fm1_in.ks_stab[0] = 0; fm1_in.ks_rel[0] = 0; events = 0; last_vel = -1; }
int main(void)
{
    /* a normal press: contact 1, then 2 two frames later; held; released */
    reset(); run("0113333");
    assert(events == 1 && last_vel == 0x3FF - (10 + 2 * 16));
    run("0000"); assert(events == 2 && last_vel == 0);
    printf("normal press timed from contact 1, release after %%u frames ok\n", SMK_KEY_REL);
    /* one-frame misreads while nothing is pressed: no note */
    reset(); run("0300000"); assert(events == 0 && fm1_in.ks_stab[0] == 0);
    reset(); run("0200000"); assert(events == 0 && fm1_in.ks_stab[0] == 0);
    reset(); run("03030202030"); assert(events == 0);
    printf("one-frame misreads (both contacts, contact 2 alone, repeated) play nothing ok\n");
    /* a real fast strike, both contacts in one frame and held: plays one frame later at the same velocity as before */
    reset(); run("033"); assert(events == 1 && last_vel == 0x3FF - 10);
    run("3330000"); assert(events == 2 && last_vel == 0);
    reset(); run("022"); assert(events == 1 && last_vel == 0x3FF - 10);
    printf("fast strike and contact 2 alone, held: full velocity one frame later ok\n");
    /* both contacts seen at once, then contact 2 lifts (contact 1 held), then down again: timed from the first sight */
    reset(); run("0313"); assert(events == 1 && last_vel == 0x3FF - (10 + 2 * 16));
    printf("skipped contact 1 then normal motion ok\n");
    printf("smk keyscan: all passed\n");
    return 0;
}
''' % {'rel': rel, 'fn': keys_fn}
with tempfile.TemporaryDirectory(prefix='smk-keyscan-') as d:
    c = Path(d) / 'keyscan.c'; c.write_text(harness)
    exe = Path(d) / 'keyscan'
    subprocess.run(['cc', '-std=c11', '-O1', '-Wall', '-Werror', '-Wno-unused-function', str(c), '-o', str(exe)], check=True)
    subprocess.run([str(exe)], check=True)
