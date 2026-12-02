#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Fetch the files the release and the installer page need but this tree does not track.

  web/base_package.py --mboot DIR          the inputs of the m-bootloader packages (below) into DIR
  web/base_package.py --v15 DEST.fwsc      the official FM-1 V15
  web/base_package.py --releases DIR       upstream's 1.0a packages, as host-test fixtures

--mboot writes upstream's published JamesOS-1.0b-build-3124-from-v15.fwsc,
which carries M-VAVE's update loader, and m-bootloader 3.0's fm1-uboot.boot
(github.com/jvitkauskas/m-bootloader, MIT, web/licenses/). With this build's
application package they make the two packages that install JamesOS 1.0
together with m-bootloader (tools/build_mboot_move_package.py, docs/BUILD.md).
The official V15 is FM-1_015.fwsc as M-VAVE publishes it in m-vave/fm1_open
under Apache-2.0 (web/licenses/). Each file is read at a fixed release or
commit and accepted only with its SHA-256, the same digests that
tools/validate_package.py and tools/build_mboot_move_package.py pin. An
existing DEST with that digest is kept. --releases restores the eight packages
that upstream tracks in releases/ and that tests/run_validate_package_padding.py
and tests/run_vendor_boot_validation.py read.
"""
import hashlib
import sys
import urllib.request
from pathlib import Path

STOCK_3124 = "JamesOS-1.0b-build-3124-from-v15.fwsc"
STOCK_3124_URL = "https://github.com/aarongrando/JamesOS/releases/download/v1.0b-build-3124/" + STOCK_3124
STOCK_3124_SHA256 = "59e23d91de1d961ecfbfbff57d2597b10bad234b2e8662a11175daf3567ca081"
MBOOT = "fm1-uboot.boot"
MBOOT_URL = "https://github.com/jvitkauskas/m-bootloader/releases/download/v3.0/" + MBOOT
MBOOT_SHA256 = "ea52dcec2658904c26fb3c9204dfa9437f094fbce341e0184af583954151e02d"

RELEASES_URL = "https://raw.githubusercontent.com/HomoHabilis/JamesOS/4e25c583990bda210cf4e519a31c254b83b9b17e/releases/"
RELEASES = {
    "JamesOS-1.0a-build-2103-from-v15.fwsc": "a54bb59fcb4e2a932bb1a4bb613971a1174e50c828a7bc69e94d72a23ae813ad",
    "JamesOS-1.0a-build-2103.fwsc": "267b9b58a47e60cd6675ffb494adfdbeacd1a76e8e36a678522a8b875d25f89e",
    "JamesOS-1.0a-build-2104-from-v15.fwsc": "edc080e0fcf0ebc56ff69bf52db2bb960006420c5904953a5884563e0b72fed6",
    "JamesOS-1.0a-build-2104.fwsc": "2257a08ad27793f07d204cc4b173c6e821408d0f4e65f556b3a1e4544bc76f58",
    "JamesOS-1.0a-build-2105-from-v15.fwsc": "fa6fb07ecfa0ae92a34ddd3c09b09b37308cf5f41384f4c14dd6535941a334e1",
    "JamesOS-1.0a-build-2105.fwsc": "320ea899311024ef558f12f7b61ac0aaa9bb63024a292135202e017089c46fb4",
    "JamesOS-1.0a-build-2108-from-v15.fwsc": "75c0ea9251db9ab08d3886bfc784a7ddd1638a679257b16f714975cff597c729",
    "JamesOS-1.0a-build-2108.fwsc": "e597224b7845a6f9cbef30016f5208fe1e8e7cee1647f1c30fa8ff4675f54942",
}

V15_URL = ("https://raw.githubusercontent.com/m-vave/fm1_open/3be7fbdbd3bb137bacbd65d68412c210eb977870/"
           "sdk/firmware/FM-1_015.fwsc")
V15_SHA256 = "db1642b2b6fa5c2cccb11ffd13878068bb28601678d3644049f99dc40e7edb8a"


def fetch(dest, url, sha256):
    """Write the package at url to dest, verified; returns its bytes."""
    dest = Path(dest)
    if dest.exists() and hashlib.sha256(dest.read_bytes()).hexdigest() == sha256:
        return dest.read_bytes()
    with urllib.request.urlopen(url, timeout=60) as r:
        raw = r.read()
    digest = hashlib.sha256(raw).hexdigest()
    if digest != sha256:
        raise SystemExit(f"{url}: SHA-256 {digest}, expected {sha256}")
    dest.parent.mkdir(parents=True, exist_ok=True)
    dest.write_bytes(raw)
    return raw


def fetch_v15(dest):
    """Write the official V15 to dest, verified; returns its bytes."""
    return fetch(dest, V15_URL, V15_SHA256)


def fetch_mboot(directory):
    """Write the 3124 from-V15 package and m-bootloader's fm1-uboot.boot into directory, verified;
    returns their paths."""
    stock, boot = Path(directory) / STOCK_3124, Path(directory) / MBOOT
    fetch(stock, STOCK_3124_URL, STOCK_3124_SHA256)
    fetch(boot, MBOOT_URL, MBOOT_SHA256)
    return stock, boot


def fetch_releases(directory):
    """Write upstream's eight tracked 1.0a packages into directory, verified."""
    for name, sha256 in RELEASES.items():
        fetch(Path(directory) / name, RELEASES_URL + name, sha256)


if __name__ == "__main__":
    args = sys.argv[1:]
    if args[:1] == ["--v15"] and len(args) == 2:
        fetch_v15(args[1])
        print(f"{args[1]}: official FM-1 V15, {V15_SHA256}")
    elif args[:1] == ["--releases"] and len(args) == 2:
        fetch_releases(args[1])
        print(f"{args[1]}: {len(RELEASES)} upstream 1.0a packages")
    elif args[:1] == ["--mboot"] and len(args) == 2:
        for f in fetch_mboot(args[1]):
            print(f"{f}: {hashlib.sha256(f.read_bytes()).hexdigest()}")
    else:
        sys.exit(__doc__)
