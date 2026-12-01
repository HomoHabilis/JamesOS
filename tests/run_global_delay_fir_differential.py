#!/usr/bin/env python3
"""Compare adaptive FIR and always-wide full global-delay jobs."""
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
out = ROOT / 'build/global-delay-fir-differential'
out.mkdir(parents=True, exist_ok=True)
with (out / 'compile.log').open('w') as log:
    if not args.reuse_dsp:
        subprocess.run(['sh', 'tools/build_braids_host.sh'], cwd=ROOT, stdout=log, stderr=subprocess.STDOUT, check=True)
    objs = sorted((ROOT / 'build/host/braids').glob('*.o')) + sorted((ROOT / 'build/host/plaits_reference').glob('*.o'))
    if not objs: raise RuntimeError('No host DSP objects')
    planner = out / 'planner.o'
    subprocess.run(['cc', *FLAGS, '-c', 'firmware/src/audio_fixed8_plan_unit.c', '-o', str(planner)], cwd=ROOT, stdout=log, stderr=subprocess.STDOUT, check=True)
    values = []
    for wide in (0, 1):
        binary = out / f'variant-{wide}'
        subprocess.run(['c++', '-x', 'c', *FLAGS, f'-DBR_FX_GD_FORCE_WIDE_TEST={wide}',
                        'tests/test_global_delay_fir_differential.c', '-x', 'none', str(planner),
                        *map(str, objs), '-o', str(binary)], cwd=ROOT, stdout=log, stderr=subprocess.STDOUT, check=True)
        values.append(subprocess.check_output([str(binary)], cwd=ROOT, text=True).strip())
if values[0] != values[1]: raise SystemExit(f'FAIL adaptive={values[0]} wide={values[1]}')
print(f'PASS adaptive FIR output and state: {values[0]}')
