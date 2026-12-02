#!/usr/bin/env python3
"""Build both shared-reverb row-sum variants and compare their real-app DSP hashes."""
from pathlib import Path
import subprocess
import sys

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / 'tests'))
from run_global_reverb import FLAGS

out = ROOT / 'build/gr-fixed-rows-test'
out.mkdir(parents=True, exist_ok=True)
with (out / 'compile.log').open('w') as log:
    if '--reuse-dsp' not in sys.argv:
        subprocess.run(['sh', 'tools/build_braids_host.sh'], cwd=ROOT, stdout=log, stderr=subprocess.STDOUT, check=True)
    objects = sorted((ROOT / 'build/host/braids').glob('*.o'))
    objects += sorted((ROOT / 'build/host/plaits_reference').glob('*.o'))
    if not objects:
        raise RuntimeError('No host DSP objects')
    planner = out / 'planner.o'
    subprocess.run(['cc', *FLAGS, '-c', 'firmware/src/audio_fixed8_plan_unit.c', '-o', str(planner)],
                   cwd=ROOT, stdout=log, stderr=subprocess.STDOUT, check=True)
    results = []
    for enabled in (0, 1):
        binary = out / f'variant-{enabled}'
        subprocess.run(['c++', '-x', 'c', *FLAGS, f'-DBR_FX_GR_FIXED_ROWS={enabled}',
                        'tests/test_gr_fixed_rows.c', '-x', 'none', str(planner),
                        *map(str, objects), '-o', str(binary)], cwd=ROOT,
                       stdout=log, stderr=subprocess.STDOUT, check=True)
        results.append(subprocess.check_output([str(binary)], cwd=ROOT, text=True).strip())
if results[0] != results[1]:
    raise SystemExit(f'FAIL baseline={results[0]} fixed={results[1]}')
print(f'PASS fixed-row reverb matches baseline: {results[0]}')
