#!/usr/bin/env python3
"""Check all borrowed poly rings are cleared without touching global delay."""
from pathlib import Path
import platform
import subprocess
import host_target
host_target.activate(host_target.target(), with_poly=True)
from run_drive import FLAGS, ROOT
out = ROOT / 'build/global-delay-poly-release-test'
out.mkdir(parents=True, exist_ok=True)
objects = sorted((ROOT / 'build/host/braids').glob('*.o')) + sorted((ROOT / 'build/host/plaits_reference').glob('*.o'))
if not objects: raise SystemExit('Host DSP objects are required')
planner = out / 'planner.o'
subprocess.run(['cc', *FLAGS, '-DBR_FX_GLOBAL_DELAY=1', '-c', 'firmware/src/audio_fixed8_plan_unit.c', '-o', str(planner)], cwd=ROOT, check=True)
binary = out / 'test_global_delay_poly_release'
linker = '-Wl,-dead_strip' if platform.system() == 'Darwin' else '-Wl,--gc-sections'
subprocess.run(['c++', '-x', 'c', *FLAGS, '-pthread', '-ffunction-sections', '-fdata-sections',
                'tests/test_global_delay_poly_release.c', '-x', 'none', str(planner),
                *map(str, objects), linker, '-o', str(binary)], cwd=ROOT, check=True)
subprocess.run([str(binary)], cwd=ROOT, check=True)
