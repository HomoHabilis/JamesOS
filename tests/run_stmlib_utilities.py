#!/usr/bin/env python3
"""Exercise each vendored utility copy with address and undefined-behavior checks."""
import os
from pathlib import Path
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[1]
CXX = os.environ.get("CXX", "clang++")

with tempfile.TemporaryDirectory(prefix="jamesos-stmlib-") as directory:
    for library in ("braids", "plaits"):
        executable = Path(directory) / library
        subprocess.run([
            CXX, "-std=c++14", "-O1", "-g", "-Wall", "-Wextra", "-Werror",
            "-fsanitize=address,undefined", "-fno-sanitize-recover=all",
            "-DTEST_PLAITS_MAP=" + str(int(library == "plaits")),
            "-I" + str(ROOT / "firmware" / library / "upstream"),
            str(ROOT / "tests/test_stmlib_utilities.cc"),
            str(ROOT / "tests/stmlib_utilities_peer.cc"), "-o", str(executable),
        ], check=True)
        subprocess.run([str(executable)], check=True)
        print(library + ": allocator, stream, hash vectors and header-linkage checks passed")
print("Plaits wide-key lookup and voice-capacity checks passed")
