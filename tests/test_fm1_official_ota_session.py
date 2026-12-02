#!/usr/bin/env python3
"""Exercise the FM-1 official-loader update session with in-memory flash.

Supply a valid from-V15 package. The test synthesizes current and differing
boot-area flash images from that package; it never touches hardware.
"""
import argparse
import pathlib
import struct
import subprocess
import sys
import tempfile

root = pathlib.Path(__file__).resolve().parents[1]
sys.path.insert(0, str(root / 'tools'))
from validate_package import decrypt

ap = argparse.ArgumentParser()
ap.add_argument('--package', required=True, type=pathlib.Path)
ap.add_argument('--update-package', required=True, type=pathlib.Path)
args = ap.parse_args()
raw = args.package.read_bytes()
logical = bytearray(b''.join(raw[i * 48:i * 48 + 47] for i in range(20)) + raw[960:])
entry = decrypt(logical[64:144])
offset, length = struct.unpack_from('<II', entry, 8)
assert length >= 0x4000
boot = logical[offset:offset + 0x4000]
with tempfile.TemporaryDirectory() as temp:
    d = pathlib.Path(temp)
    exe, package, flash = d/'session', d/'package.fwsc', d/'flash.bin'
    subprocess.run(['cc', '-std=c11', '-O2', str(root/'tests/fm1_official_ota_session_host.c'), '-o', str(exe)], check=True)
    package.write_bytes(raw)
    image = bytearray(b'\xff' * 0x100000)
    image[:len(boot)] = boot
    def run(img, ack=False):
        flash.write_bytes(img)
        cmd = [str(exe), str(package), str(flash)] + (['ack'] if ack else [])
        return subprocess.run(cmd, check=True, capture_output=True, text=True).stdout
    result = run(image)
    assert 'ota_session=-16 staging_erases=0 notices=3 commits=0 writes=0' in result, result
    result = run(image, ack=True)
    assert 'ota_session=-16 staging_erases=0 notices=1 commits=0 writes=0' in result, result
    sequential = subprocess.run([str(exe), str(package), str(flash), 'ack', str(args.update_package)], check=True, capture_output=True, text=True).stdout
    assert 'ota_session=-16 staging_erases=0 notices=1 commits=0 writes=0' in sequential, sequential
    assert 'next_session=0 staging_erases=5 notices=0 commits=1' in sequential, sequential
    image[0x3fff] ^= 1
    result = run(image)
    assert 'ota_session=0 staging_erases=5 notices=0 commits=1' in result, result
    print('FM-1: identical head sends current notice without erase or commit; different compatible head stages and commits.')
