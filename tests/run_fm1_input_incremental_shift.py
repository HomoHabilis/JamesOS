#!/usr/bin/env python3
"""FM-1 scanner with a modelled 595 chain: the one-bit column advance and the
one-bit dim pulse must leave every latched column word, the LED lines after
each tick and the key/encoder state identical to the 16-bit shift."""
from pathlib import Path
import subprocess
root = Path(__file__).resolve().parents[1]
out = root / 'build/fm1-input-incremental-shift'
out.mkdir(parents=True, exist_ok=True)
base = ['-DFM1_INPUT_FAST_SHIFT=1', '-DFM1_INPUT_FAST_SR_SHADOW=1', '-DFM1_INPUT_COMPACT_SHIFT=0',
        '-DFM1_INPUT_SHADOW_RESYNC=1', '-DFM1_INPUT_SKIP_EXPIRED_PWM=1', '-DFM1_INPUT_SKIP_PWM_TAIL=1']
# The header's defaults are the shipped scanner (both on), so the variants that leave one off say so.
variants = {'reference': ['-DFM1_INPUT_INCREMENTAL_SHIFT=0', '-DFM1_INPUT_ONE_BIT_DIM_PULSE=0'],
            'incremental': ['-DFM1_INPUT_INCREMENTAL_SHIFT=1', '-DFM1_INPUT_ONE_BIT_DIM_PULSE=0'],
            'one-bit-dim': ['-DFM1_INPUT_INCREMENTAL_SHIFT=1', '-DFM1_INPUT_ONE_BIT_DIM_PULSE=1']}
traces, clocks = {}, {}
for name, flags in variants.items():
    exe = out / name
    subprocess.run(['cc', '-std=c11', '-O2', '-Wall', '-Wno-unused-function', *base, *flags,
                    'tests/test_fm1_input_incremental_shift.c', '-o', str(exe)], cwd=root, check=True)
    result = subprocess.run([str(exe)], cwd=root, capture_output=True)
    if result.returncode:
        raise SystemExit(f'FAIL: {name} exited {result.returncode}')
    traces[name], clocks[name] = result.stdout, int(result.stderr.split()[0])
for name in ('incremental', 'one-bit-dim'):
    if traces[name] != traces['reference']:
        raise SystemExit(f'FAIL: {name} trace differs from the 16-bit reference')
    if clocks[name] >= clocks['reference']:
        raise SystemExit(f'FAIL: {name} did not reduce shift clocks')
print(f"PASS: latched words, lines and scan state match; shift clocks {clocks['reference']} -> "
      f"{clocks['incremental']} -> {clocks['one-bit-dim']}")
