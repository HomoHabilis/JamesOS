#!/usr/bin/env python3
"""Chord steps built from keys held on a step (tests/test_chord_step_keys.c), on the FM-1 and the SMK-37 Pro
(the product comes from the suite configuration). Host only; never touches hardware."""
import argparse, subprocess
from run_bank import FLAGS, ROOT  # noqa: E402

ap = argparse.ArgumentParser(description=__doc__)
ap.add_argument('--reuse-dsp', action='store_true', help='use the existing build/host objects')
a = ap.parse_args()
out = ROOT / 'build/chord-step-keys-test'
out.mkdir(parents=True, exist_ok=True)
if not a.reuse_dsp:
    subprocess.run(['sh', 'tools/build_braids_host.sh'], cwd=ROOT, check=True, stdout=subprocess.DEVNULL)
objects = sorted((ROOT / 'build/host/braids').glob('*.o')) + sorted((ROOT / 'build/host/plaits_reference').glob('*.o'))
planner = out / 'planner.o'
subprocess.run(['cc', *FLAGS, '-c', 'firmware/src/audio_fixed8_plan_unit.c', '-o', str(planner)], cwd=ROOT, check=True)
binary = out / 'test_chord_step_keys'
subprocess.run(['c++', '-x', 'c', *FLAGS, '-Ifirmware/src/smk37', 'tests/test_chord_step_keys.c',
                '-x', 'none', str(planner), *map(str, objects), '-o', str(binary)], cwd=ROOT, check=True)
subprocess.run([str(binary)], cwd=ROOT, check=True)
print('chord step keys passed')
