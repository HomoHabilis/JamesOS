#!/usr/bin/env python3
"""Compare scanner GPIO/logic traces with and without the PWM-tail experiment."""
from pathlib import Path
import subprocess
import sys
root = Path(__file__).resolve().parents[1]
out = root / 'build/fm1-input-skip-pwm-tail'
out.mkdir(parents=True, exist_ok=True)
results = []
with (out / 'compile.log').open('w') as log:
    for flag in (0, 1):
        exe = out / f'scanner-{flag}'
        # The header's defaults are the shipped scanner (all on). This comparison is of the tail skip alone
        # on the original register path, so every other selector is stated as off.
        command = ['cc', '-std=c11', '-O2', '-Wno-unused-function',
                   '-DFM1_INPUT_FAST_SHIFT=0', '-DFM1_INPUT_FAST_SR_SHADOW=0', '-DFM1_INPUT_SHADOW_RESYNC=0',
                   '-DFM1_INPUT_SKIP_EXPIRED_PWM=0', '-DFM1_INPUT_INCREMENTAL_SHIFT=0',
                   '-DFM1_INPUT_ONE_BIT_DIM_PULSE=0',
                   f'-DFM1_INPUT_SKIP_PWM_TAIL={flag}', 'tests/test_fm1_input_skip_pwm_tail.c', '-o', str(exe)]
        result = subprocess.run(command, cwd=root, stdout=log, stderr=subprocess.STDOUT)
        log.flush()
        if result.returncode:
            print((out / 'compile.log').read_text(), file=sys.stderr)
            raise SystemExit(result.returncode)
        result = subprocess.run([str(exe)], cwd=root, capture_output=True)
        (out / f'trace-{flag}.txt').write_bytes(result.stdout)
        (out / f'timing-{flag}.txt').write_bytes(result.stderr)
        if result.returncode:
            raise SystemExit(f'FAIL: scanner {flag} exited {result.returncode}; artifacts in {out}')
        results.append(result)
if results[0].stdout != results[1].stdout:
    raise SystemExit(f'FAIL: scanner input/state traces differ; artifacts in {out}')
base, opt = (list(map(int, r.stderr.split())) for r in results)
if opt[0] >= base[0]:
    raise SystemExit(f'FAIL: mocked elapsed ticks did not decrease: {base[0]} -> {opt[0]}')
print(f'PASS: 16 GPIO edges, dark-before-latch, scan and debounce/encoder traces match; mocked ticks {base[0]} -> {opt[0]}')
