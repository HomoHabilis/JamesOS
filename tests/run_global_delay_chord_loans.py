#!/usr/bin/env python3
"""Run global-delay chord loan ownership checks with existing host DSP objects."""
from pathlib import Path
import subprocess
import host_target
host_target.activate(host_target.target(), with_poly=True)
from run_drive import FLAGS, ROOT
objects = sorted((ROOT / 'build/host/braids').glob('*.o')) + sorted((ROOT / 'build/host/plaits_reference').glob('*.o'))
if not objects:
    raise SystemExit('Host DSP objects are required')
out = ROOT / 'build/global-delay-chord-loans'
out.mkdir(parents=True, exist_ok=True)
exe = out / 'test'
subprocess.run(['c++', '-x', 'c', *FLAGS, '-DBR_FX_GLOBAL_DELAY=1',
                '-DFM1_DEVELOPMENT_DIAGNOSTICS=0', 'tests/test_global_delay_chord_loans.c',
                'firmware/src/audio_fixed8_plan_unit.c', '-x', 'none', *map(str, objects),
                '-o', str(exe)], cwd=ROOT, check=True)
subprocess.run([str(exe)], cwd=ROOT, check=True)
