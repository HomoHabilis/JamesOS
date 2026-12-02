#!/usr/bin/env python3
"""Exercise the runtime clock switch and retained supply attempts without hardware."""
from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory

tests = Path(__file__).resolve().parent
with TemporaryDirectory(prefix="mboot-start-") as directory:
    for name in ("mboot_guard", "mboot_clock_ram", "mboot_rails", "mboot_start"):
        executable = Path(directory) / name
        for optimization in ("-O0", "-O2"):
            subprocess.run([
                "cc", "-std=c11", optimization, "-Wall", "-Wextra", "-Werror",
                "-Wno-unused-function", "-Wno-misleading-indentation",
                str(tests / f"test_{name}.c"), "-o", str(executable),
            ], check=True)
            subprocess.run([executable], check=True)
