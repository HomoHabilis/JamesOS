#!/usr/bin/env python3
"""Chord steps: the synth step-word chord layout and helpers in firmware/src/instrument.h
(tests/test_chord_steps.c). Host only; never touches hardware."""
import argparse, subprocess
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
ap = argparse.ArgumentParser(description=__doc__)
ap.add_argument('--reuse-dsp', action='store_true', help='accepted for the suite runner; no DSP objects are used')
ap.parse_args()
out = ROOT / 'build/chord-steps-test'
out.mkdir(parents=True, exist_ok=True)
binary = out / 'test_chord_steps'
subprocess.run(['cc', '-std=c11', '-O1', '-Wall', '-Wextra', '-Werror', '-Wno-unused-function', '-Wno-unused-variable', '-DDINGHY_HOST',
                '-Ifirmware/src', '-Ifirmware', '-Ifirmware/hal',
                'tests/test_chord_steps.c', '-o', str(binary)], cwd=ROOT, check=True)
subprocess.run([str(binary)], cwd=ROOT, check=True)
