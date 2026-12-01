#!/usr/bin/env python3
"""Test the SMK-37 chord logic header on the host."""
import argparse
import subprocess
from pathlib import Path

ap = argparse.ArgumentParser(description=__doc__)
ap.add_argument('--reuse-dsp', action='store_true', help='accepted and ignored: no DSP objects needed')
ap.parse_args()
ROOT = Path(__file__).resolve().parents[1]
out = ROOT / 'build/smk37-chord-test'
out.mkdir(parents=True, exist_ok=True)
binary = out / 'test_smk37_chord'
subprocess.run(['cc', '-std=c11', '-Wall', '-Wextra', '-Werror', '-Ifirmware/src/smk37',
                'tests/test_smk37_chord.c', '-o', str(binary)], cwd=ROOT, check=True)
subprocess.run([str(binary)], cwd=ROOT, check=True)
print('SMK-37 chord checks passed')
