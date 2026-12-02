#!/usr/bin/env python3
"""Run host shared-delay ownership/fault checks; no device access."""
import argparse
from pathlib import Path
import platform
import subprocess
import sys

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / 'tests'))
from run_global_reverb import FLAGS


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--reuse-dsp', action='store_true')
    args = parser.parse_args()
    out = ROOT / 'build/global-delay-ownership-test'
    out.mkdir(parents=True, exist_ok=True)
    flags = [*FLAGS, '-DBR_FX_GLOBAL_DELAY=1', '-ffunction-sections', '-fdata-sections']
    with (out / 'compile.log').open('w') as log:
        if not args.reuse_dsp:
            subprocess.run(['sh', 'tools/build_braids_host.sh'], cwd=ROOT,
                           stdout=log, stderr=subprocess.STDOUT, check=True)
        objects = sorted((ROOT / 'build/host/braids').glob('*.o'))
        objects += sorted((ROOT / 'build/host/plaits_reference').glob('*.o'))
        if not objects:
            raise RuntimeError('No host DSP objects; run without --reuse-dsp')
        planner = out / 'planner.o'
        subprocess.run(['cc', *flags, '-c', 'firmware/src/audio_fixed8_plan_unit.c',
                        '-o', str(planner)], cwd=ROOT, stdout=log, stderr=subprocess.STDOUT, check=True)
        binary = out / 'test_global_delay_ownership'
        linker = '-Wl,-dead_strip' if platform.system() == 'Darwin' else '-Wl,--gc-sections'
        subprocess.run(['c++', '-x', 'c', *flags, 'tests/test_global_delay_ownership.c',
                        '-x', 'none', str(planner), *map(str, objects), linker, '-o', str(binary)],
                       cwd=ROOT, stdout=log, stderr=subprocess.STDOUT, check=True)
    result = subprocess.run([str(binary)], cwd=ROOT, capture_output=True, text=True)
    (out / 'result.log').write_text(result.stdout + result.stderr)
    print(result.stdout + result.stderr, end='')
    result.check_returncode()


if __name__ == '__main__':
    main()
