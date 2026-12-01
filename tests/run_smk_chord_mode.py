#!/usr/bin/env python3
"""SMK-37 Chord mode through the real UI and the polyphonic engine (tests/test_smk_chord_mode.c); never touches hardware."""
import argparse, subprocess
import host_target
host_target.activate('smk37', with_poly=True)       # SMK-37 Pro only: -DBR_PRODUCT=... in every compile
from run_drive import FLAGS, ROOT

ap = argparse.ArgumentParser(description=__doc__)
ap.add_argument('--reuse-dsp', action='store_true', help='accepted for the suite runner; DSP objects are never rebuilt here')
ap.parse_args()
objects = sorted((ROOT / 'build/host/braids').glob('*.o')) + sorted((ROOT / 'build/host/plaits_reference').glob('*.o'))
if not objects:
    raise SystemExit('No host DSP objects; run tools/build_braids_host.sh with the product defines first')
out = ROOT / 'build/smk-chord-mode-test'
out.mkdir(parents=True, exist_ok=True)
binary = out / 'test_smk_chord_mode'
flags = [f for f in FLAGS if not f.startswith(('-DBR_PRODUCT=', '-DBR_CAP_POLY='))]
subprocess.run(['c++', '-x', 'c', *flags, '-DBR_PRODUCT=BR_PRODUCT_ID_SMK37', '-DFM1_DEVELOPMENT_DIAGNOSTICS=0',
                'tests/test_smk_chord_mode.c', 'firmware/src/audio_fixed8_plan_unit.c', '-x', 'none',
                *map(str, objects), '-o', str(binary)], cwd=ROOT, check=True)
subprocess.run([str(binary)], cwd=ROOT, check=True)
