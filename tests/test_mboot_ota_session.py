#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Exercise the runtime-clock build's app-only OTA session against real release packages."""
import argparse
import os
from pathlib import Path
import struct
import subprocess
import sys
import tempfile

root = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(root / 'tools'))
from fm1_install import logical_image
from validate_package import decrypt, validate


def file_offset(raw, kind):
    logical = logical_image(raw)
    count = struct.unpack_from('<H', decrypt(logical[:64]), 8)[0]
    for index in range(count):
        start = 64 + 80 * index
        entry = decrypt(logical[start:start + 80])
        if struct.unpack_from('<H', entry)[0] == kind:
            return struct.unpack_from('<I', entry, 8)[0]
    raise ValueError(f'Package has no member of type {kind}')


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--product', required=True, choices=['fm1', 'smk37'])
    parser.add_argument('--stock-package', type=Path, required=True)
    parser.add_argument('--app-package', type=Path, required=True)
    args = parser.parse_args()
    smk = args.product == 'smk37'
    stock = args.stock_package.read_bytes()
    app = args.app_package.read_bytes()
    for package, vendor in [(stock, True), (app, False)]:
        record = validate(package)
        assert record['identity'].startswith('SMK-37 Pro_' if smk else 'FM-1_'), record
        assert record['loader_identity_source'].startswith('pinned V15') == vendor, record

    with tempfile.TemporaryDirectory() as tmp:
        exe = Path(tmp) / 'session'
        flash = Path(tmp) / 'flash.bin'
        flags = ['-DBR_PRODUCT=BR_PRODUCT_ID_SMK37'] if smk else []
        subprocess.run(['cc', '-std=c11', '-O2', '-DFM1_MBOOT_RUNTIME_396=1', *flags,
                        str(root / 'tests/fm1_official_ota_session_host.c'), '-o', str(exe)], check=True)

        def session(package, *, drop=None, retry=False):
            env = os.environ.copy()
            env.pop('OTA_TEST_DROP_AT', None)
            if drop is not None:
                env['OTA_TEST_DROP_AT'] = hex(drop)
            argv = [str(exe), str(package), str(flash), 'ack']
            if retry:
                argv.append(str(args.app_package))
            return subprocess.run(argv, env=env, text=True, capture_output=True, check=True).stdout

        # The official loader must be refused whether the head matches or differs.
        image = bytearray(b'\xff' * 0x100000)
        offset = file_offset(stock, 0)
        image[:0x4000] = logical_image(stock)[offset:offset + 0x4000]
        for delta in (0, 1):
            image[0x3fff] ^= delta
            flash.write_bytes(image)
            log = session(args.stock_package, retry=True)
            assert 'ota_session=-7 staging_erases=0 notices=0 commits=0 writes=0' in log, log
            assert 'next_session=0 staging_erases=5 notices=0 commits=1' in log, log

        off = file_offset(app, 100)
        log = session(args.app_package, drop=off)
        assert 'ota_session=-6 staging_erases=0 notices=0 commits=0 writes=0' in log, log

        # A disconnect after the first staged chunk cleans only the staging window.
        log = session(args.app_package, drop=off + 32 + 512, retry=True)
        assert 'ota_session=-9 staging_erases=10 notices=0 commits=0 writes=1' in log, log
        assert 'next_session=0 staging_erases=5 notices=0 commits=1' in log, log
    print(f'{args.product}: official writer refused, app-only update staged, interruptions and retry passed')


if __name__ == '__main__':
    main()
