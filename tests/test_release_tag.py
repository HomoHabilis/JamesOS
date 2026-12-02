#!/usr/bin/env python3
"""Release tag selection (tools/release_tag.py); no git or network."""
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
from release_tag import pick  # noqa: E402

A, B = "a" * 40, "b" * 40


def fails(*args):
    try:
        pick(*args)
    except ValueError:
        return True
    return False


assert pick("", A, {}) == ("v1.0-midi-3600", A, True)
assert pick("", B, {"v1.0a-midi-2150": A, "v1.0b-midi-2151": A}) == ("v1.0-midi-3600", B, True)
assert pick("", B, {"v1.0-midi-3600": A}) == ("v1.0-midi-3601", B, True)
assert pick("", A, {"v1.0a-midi-2150": A}) == ("v1.0a-midi-2150", A, False)
assert pick("", A, {"v1.0-midi-3600": A, "v1.0-midi-3603": A}) == ("v1.0-midi-3603", A, False)
assert pick("", B, {"v1.1-midi-3700": A, "v1.0b-midi-2151": A}) == ("v1.0-midi-3701", B, True)
assert pick("v1.0b-midi-2151", B, {"v1.0b-midi-2151": A}) == ("v1.0b-midi-2151", A, False)
assert pick("v1.1-midi-3800", B, {"v1.0-midi-3600": A}) == ("v1.1-midi-3800", B, True)
assert fails("v1.1-midi-3600", B, {"v1.0-midi-3600": A})
assert fails("1.0a-midi-2150", B, {})
assert fails("v1.0a-midi-215", B, {})
print("release tag selection passed")
