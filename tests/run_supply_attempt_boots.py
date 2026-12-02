#!/usr/bin/env python3
"""Exercise retained-attempt recovery across simulated starts; never accesses hardware."""
from pathlib import Path
import subprocess
import tempfile

root = Path(__file__).resolve().parents[1]
with tempfile.TemporaryDirectory(prefix='supply-attempt-') as tmp:
    binary = Path(tmp) / 'test'
    for opt in ('-O0', '-O2'):
        subprocess.run(['cc', '-std=c11', opt, '-Wall', '-Wextra', '-Wno-unused-function',
                        '-Wno-misleading-indentation', str(root / 'tests/test_supply_attempt_boots.c'),
                        '-o', str(binary)], check=True)
        subprocess.run([str(binary)], check=True)
