#!/usr/bin/env python3
"""Compare bypass-key elision off/on with the real host audio engine."""
import argparse
from pathlib import Path
import subprocess

ROOT = Path(__file__).resolve().parents[1]
FLAGS = [
    '-std=c11', '-O2', '-fwrapv', '-Wno-unused-function',
    '-DFM1_NATIVE_OUTPUT_32K=0', '-DFM1_NATIVE_OUTPUT_48K=0',
    '-DBR_AUDIO_INTERNAL_BLOCK160=0', '-DBR_AUDIO_INTERNAL_BLOCK256=1',
    '-DPLAITS_INTERNAL_SAMPLE_RATE=44100', '-DFM1_PLAITS_SOURCE_RATE_32K=0',
    '-DFM1_PLAITS_SOURCE_RATE_44100=1', '-DFM1_PLAITS_SOURCE_RATE_38400=0',
    '-DFM1_PLAITS_SOURCE_RATE_48000=0', '-DFM1_PLAITS_SRC_LAGRANGE4=0',
    '-DFM1_PLAITS_SRC_FLOAT_PHASE_FRACTION=0', '-DFM1_PLAITS_PHASE_LUT=0',
    '-DBR_FX_RATE_SIGNED_441_RECIP=0', '-DBR_FX_TAPE_WOW_DELTA_LUT=0',
    '-DBR_AUDIO_FOREGROUND_FIXED8_PLAN=0', '-Ifirmware/src', '-Ifirmware/gen',
]


def main():
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument('--reuse-dsp', action='store_true',
                    help='Reuse existing host DSP objects when their sources are unchanged')
    args = ap.parse_args()
    out = ROOT / 'build/bypass-key-elision-test'
    out.mkdir(parents=True, exist_ok=True)
    with (out / 'compile.log').open('w') as log:
        if not args.reuse_dsp:
            subprocess.run(['sh', 'tools/build_braids_host.sh'], cwd=ROOT,
                           stdout=log, stderr=subprocess.STDOUT, check=True)
        objects = sorted((ROOT / 'build/host/braids').glob('*.o'))
        objects += sorted((ROOT / 'build/host/plaits_reference').glob('*.o'))
        if not objects:
            raise RuntimeError('No host DSP objects; run without --reuse-dsp')
        planner = out / 'planner.o'
        subprocess.run(['cc', *FLAGS, '-c', 'firmware/src/audio_fixed8_plan_unit.c',
                        '-o', str(planner)], cwd=ROOT, stdout=log,
                       stderr=subprocess.STDOUT, check=True)
        for value in (0, 1):
            subprocess.run(['c++', '-x', 'c', *FLAGS,
                            f'-DBR_AUDIO_KIT_BYPASS_KEY_ELISION={value}',
                            'tests/test_bypass_key_elision.c', '-x', 'none',
                            str(planner), *map(str, objects), '-o', str(out / f'test_{value}')],
                           cwd=ROOT, stdout=log, stderr=subprocess.STDOUT, check=True)
    results = []
    for value in (0, 1):
        result = subprocess.run([str(out / f'test_{value}')], cwd=ROOT,
                                capture_output=True, text=True)
        (out / f'result_{value}.log').write_text(result.stdout + result.stderr)
        result.check_returncode()
        results.append(result.stdout)
    if results[0] != results[1]:
        raise SystemExit(f'bypass-key differential mismatch:\n{results[0]}\n{results[1]}')
    print(results[0], end='')
    print('bypass key elision: audio and compressor state match')


if __name__ == '__main__':
    main()
