#!/usr/bin/env python3
"""Compare every mocked GPIO write and scanner state for normal vs expired-PWM shortcut."""
from pathlib import Path
import subprocess, sys
R = Path(__file__).resolve().parents[1]
SRC = R
OUT = R/'build/pwm-expired-integration-test'
OUT.mkdir(parents=True, exist_ok=True)
for tail in (0,1):
    paths=[]
    for mode in (0,1):
        exe=OUT/f'gpio-{tail}-{mode}'
        cmd=['cc','-std=c11','-O2','-Wno-unused-function','-I'+str(R/'firmware/hal'),'-I'+str(SRC/'firmware/hal'),
             '-DFM1_INPUT_FAST_SHIFT=1','-DFM1_INPUT_FAST_SR_SHADOW=1',
             '-DFM1_INPUT_COMPACT_SHIFT=0','-DFM1_INPUT_SHADOW_RESYNC=1',f'-DFM1_INPUT_SKIP_EXPIRED_PWM={mode}',f'-DFM1_INPUT_SKIP_PWM_TAIL={tail}',
             '-DFM1_INPUT_INCREMENTAL_SHIFT=0','-DFM1_INPUT_ONE_BIT_DIM_PULSE=0',   # this test predates them; they are on by default now
             str(R/'tests/test_pwm_expired.c'),'-o',str(exe)]
        r=subprocess.run(cmd,cwd=R,capture_output=True,text=True)
        (OUT/f'compile-{tail}-{mode}.log').write_text(r.stdout+r.stderr)
        if r.returncode: print(r.stderr,file=sys.stderr); raise SystemExit(r.returncode)
        trace=OUT/f'trace-{tail}-{mode}.bin';paths.append(trace)
        with trace.open('wb') as f: r=subprocess.run([str(exe)],cwd=R,stdout=f,stderr=subprocess.PIPE)
        if r.returncode: raise SystemExit(f'FAIL: tail={tail} shadow={mode} rc={r.returncode}: {r.stderr.decode()}')
    if paths[0].read_bytes()!=paths[1].read_bytes():
        raise SystemExit(f'FAIL: tail={tail}: store/state traces differ; see {OUT}')
    print(f'PASS tail={tail}: all GPIO stores, unowned bits, 196608 words and 1760 scan states match',flush=True)
