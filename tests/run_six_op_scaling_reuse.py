#!/usr/bin/env python3
"""Host differential for exact SixOp scaling reuse; no device access.
Full Voice PCM/RNG and canonical operator/envelope/state are compared under
strict and device-FP profiles, with retained Voice selectors. Max two workers.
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
fixtures = ['tests/test_six_op_shared_postprocess.cc', 'tests/test_six_op_scaling_reuse.cc']
base = Path(tempfile.mkdtemp(prefix='six-op-scaling-reuse-'))
passed = False
try:
    for profile, options in PROFILES.items():
        outputs = {}
        for variant, enabled, stats in [('base', 0, 0), ('reuse', 1, 0), ('stats', 1, 1)]:
            out = base / ('%s-%s' % (profile, variant)); out.mkdir()
            flags = COMMON + options + VARIANTS['all'] + ['-DFM1_PLAITS_SQUARE_SUM_TABLE=1',
                '-DFM1_SIX_OP_SCALING_REUSE=%d' % enabled]
            if stats: flags += ['-DFM1_SIX_OP_SCALING_REUSE_TEST=1']
            def compile_one(item):
                i, src = item; obj = out / ('%03d.o' % i)
                subprocess.run(['c++', *flags, '-c', str(src), '-o', str(obj)], cwd=ROOT, check=True)
                return obj
            with ThreadPoolExecutor(max_workers=2) as pool:
                objects = list(pool.map(compile_one, enumerate(sources)))
            outputs[variant] = []
            for fixture in fixtures:
                exe = out / Path(fixture).stem
                subprocess.run(['c++', *flags, fixture, 'tests/test_six_op_scaling_reuse_stats.cc',
                                *map(str, objects), '-o', str(exe)], cwd=ROOT, check=True)
                result = out / (Path(fixture).stem + '.bin')
                with result.open('wb') as stream:
                    subprocess.run([str(exe)], cwd=ROOT, stdout=stream, check=True)
                outputs[variant].append(result)
        for fixture, ref, test, stats in zip(fixtures, outputs['base'], outputs['reuse'], outputs['stats']):
            if ref.read_bytes() != test.read_bytes() or ref.read_bytes() != stats.read_bytes():
                raise SystemExit('%s %s: output or state differs' % (profile, fixture))
            print('%s %s: output and canonical state match' % (profile, fixture), flush=True)
    passed = True
finally:
    if passed: shutil.rmtree(base)
    else: print('Retained binaries and streams: %s' % base, flush=True)
