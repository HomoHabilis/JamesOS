#!/usr/bin/env python3
"""Test rescue flash detection and actual OTA dispatch for both products."""
import os
from pathlib import Path
import subprocess
import sys
import tempfile

sys.path.insert(0, str(Path(__file__).resolve().parent))
import host_target

# This runner builds the test for both products itself, so the suite's product flags must not be added
# (they redefine BR_PRODUCT, which -Werror refuses on the SMK-37 configuration).
env = dict(os.environ)
env.pop(host_target.ENV_CFLAGS, None)

root = Path(__file__).resolve().parent
with tempfile.TemporaryDirectory(prefix="rescue-flash-") as tmp:
    for product in ("BR_PRODUCT_ID_FM1", "BR_PRODUCT_ID_SMK37"):
        exe = Path(tmp) / product
        subprocess.run(["cc", "-std=c11", "-O2", "-Wall", "-Wextra", "-Werror",
                        "-Wno-unused-function", "-Wno-unused-variable", "-DBR_PRODUCT=" + product,
                        str(root / "test_rescue_flash.c"), "-o", str(exe)], check=True, env=env)
        subprocess.run([str(exe)], check=True)
print("PASS: early rescue flash detection and OTA gate for both products")
