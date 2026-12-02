#!/usr/bin/env python3
"""Host-only feedback-zero single-op differential; never accesses hardware.
Strict and device-FP profiles compare direct all-algorithm state, full Voice
PCM/RNG, and canonical engine state. Retain artifacts on any mismatch.
"""
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path
import shutil, subprocess, tempfile
from run_six_op_shared_postprocess import COMMON, PROFILES, VARIANTS
ROOT = Path(__file__).resolve().parents[1]
sources = []
for sub in ('plaits', 'stmlib'):
    sources.extend(sorted((ROOT / 'firmware/plaits/upstream' / sub).rglob('*.cc')))
sources.append(ROOT / 'firmware/braids/upstream/braids/resources.cc')
fixtures = ['tests/test_six_op_shared_postprocess.cc',
            'tests/test_six_op_feedback_zero_state.cc',
            'tests/test_six_op_amplitude_cache.cc',
            'tests/test_six_op_feedback_alias.cc',
            'tests/test_six_op_scaling_reuse.cc']
base = Path(tempfile.mkdtemp(prefix='six-op-combined-'))
passed = False
try:
    for profile, options in PROFILES.items():
        outputs = {}
        for enabled in (0, 1):
            out = base / ('%s-%d' % (profile, enabled)); out.mkdir()
            flags = COMMON + options + VARIANTS['all'] + [
                '-DFM1_PLAITS_SQUARE_SUM_TABLE=1',
                '-DFM1_SIX_OP_FEEDBACK_ZERO_DISPATCH=%d' % enabled,
                '-DFM1_SIX_OP_SCALING_REUSE=%d' % enabled]
            def compile_one(item):
                i, src = item; obj = out / ('%03d.o' % i)
                subprocess.run(['c++', *flags, '-c', str(src), '-o', str(obj)], cwd=ROOT, check=True)
                return obj
            with ThreadPoolExecutor(max_workers=2) as pool:
                objects = list(pool.map(compile_one, enumerate(sources)))
            outputs[enabled] = []
            for fixture in fixtures:
                exe = out / Path(fixture).stem
                subprocess.run(['c++', *flags, fixture, *map(str, objects), '-o', str(exe)], cwd=ROOT, check=True)
                result = out / (Path(fixture).stem + '.bin')
                with result.open('wb') as stream:
                    subprocess.run([str(exe)], cwd=ROOT, stdout=stream, check=True)
                outputs[enabled].append(result)
            if enabled:
                exe = out / 'kernel'
                subprocess.run(['c++', *flags, 'tests/test_six_op_feedback_zero_kernel.cc',
                                *map(str, objects), '-o', str(exe)], cwd=ROOT, check=True)
                subprocess.run([str(exe)], cwd=ROOT, check=True)
        for fixture, reference, candidate in zip(fixtures, outputs[0], outputs[1]):
            if reference.read_bytes() != candidate.read_bytes():
                raise SystemExit('%s %s: output or state differs' % (profile, fixture))
            print('%s %s: output and state match' % (profile, fixture), flush=True)
    passed = True
finally:
    if passed: shutil.rmtree(base)
    else: print('Retained binaries and streams: %s' % base, flush=True)
