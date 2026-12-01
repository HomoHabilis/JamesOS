#!/usr/bin/env python3
"""Run the opt-in shared-delay host fixture; never access hardware."""
import argparse
from pathlib import Path
import subprocess
import sys
ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / 'tests'))
from run_global_reverb import FLAGS
ap = argparse.ArgumentParser(description=__doc__)
ap.add_argument('--reuse-dsp', action='store_true')
args = ap.parse_args()
out = ROOT / 'build/global-delay-test'
out.mkdir(parents=True, exist_ok=True)
with (out / 'compile.log').open('w') as log:
    if not args.reuse_dsp:
        subprocess.run(['sh', 'tools/build_braids_host.sh'], cwd=ROOT, stdout=log, stderr=subprocess.STDOUT, check=True)
    objects = sorted((ROOT / 'build/host/braids').glob('*.o')) + sorted((ROOT / 'build/host/plaits_reference').glob('*.o'))
    if not objects: raise RuntimeError('No host DSP objects')
    planner = out / 'planner.o'
    subprocess.run(['cc', *FLAGS, '-DBR_FX_GLOBAL_DELAY=1', '-c', 'firmware/src/audio_fixed8_plan_unit.c', '-o', str(planner)], cwd=ROOT, stdout=log, stderr=subprocess.STDOUT, check=True)
    binary = out / 'test_global_delay'
    subprocess.run(['c++', '-x', 'c', *FLAGS, 'tests/test_global_delay.c', '-x', 'none', str(planner), *map(str, objects), '-o', str(binary)], cwd=ROOT, stdout=log, stderr=subprocess.STDOUT, check=True)
subprocess.run([str(binary)], cwd=ROOT, check=True)
