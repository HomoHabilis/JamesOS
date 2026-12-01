#!/usr/bin/env python3
"""Start record and rescue reason lines (firmware/src/start_note.h), plus the boot wiring that fills them."""
from pathlib import Path
import re
import subprocess
import tempfile
import host_target                      # product selection: BR_HOST_TARGET (default fm1)

root = Path(__file__).resolve().parents[1]
TARGET = host_target.target()

with tempfile.TemporaryDirectory(prefix="fm1-start-note-") as tmp:
    for opt in ("-O0", "-O2"):
        exe = Path(tmp) / ("start-note" + opt)
        subprocess.run(["cc", "-std=c11", "-Wall", "-Wextra", "-Werror", "-Wno-unused-function", opt,
                        str(root / "tests/test_start_note.c"), "-o", str(exe)], check=True)
        subprocess.run([str(exe)], check=True)

# Boot wiring, as the selected product compiles it. One path on both products (owner, 24 Nov 2026):
# the step runs on every normal start; a read-only entry check (safe mode, 396 MHz clock) comes before
# any attempt record, and a refusal enters rescue. There is no skip anywhere.
text = host_target.select_product((root / "firmware/src/platform.c").read_text(), TARGET)
text = re.sub(r"/\*.*?\*/|//[^\n]*", "", text, flags=re.DOTALL)
start = text.index("fm1_vpd_requires_recovery(fm1_vpd_attempts)")
prior = text.rindex("prior_errors=", 0, start)
check = text.index("fm1_vp_target_entry_check(&vp_target,&vp_seen)", start)
begin = text.index("fm1_vpd_attempt_begin(", start)
run = text.index("fm1_vp_run(&vp_io", start)
assert start < check < begin < run, "the entry check must come before any attempt record or write"
assert prior < start and "early_ctx.timeouts" in text[prior:start] and "fm1_p33_timeouts" in text[prior:start]
assert re.search(r"vp_rc\s*=\s*prior_errors\s*\?\s*FM1_VP_PREVIOUS_TIMEOUT\s*:\s*fm1_vp_target_entry_check", text[start:begin]), \
    "prior bus errors must refuse entry before recording an attempt"
assert "vp_rescue=1u;vp_step=FM1_START_STEP_FAILED;" in text[check:begin], "a refused entry must enter rescue"
failed = text.index("vp_rescue=1u;vp_step=FM1_START_STEP_FAILED;", run)
assert "vp_rc!=FM1_VP_OK" in text[run:failed], "any step result but OK must enter rescue"
assert "BR_PRODUCT_SMK37" not in text[start:run], "both products take the same path"
for word in ("fm1_vp_target_preflight", "FM1_START_STEP_SKIPPED"):
    assert word not in text, "the supply step is never skipped: " + word
storage = text.index("fm1_start_note.storage = flash_ok ? FM1_START_STORAGE_OK : FM1_START_STORAGE_NONE;")
assert text.index("recovery_key()") < storage < text.index("lcd_init();", storage)
fill = text.index("fm1_start_note_fill(&fm1_start_note,vp_step")
bss = text.index("for (d = _bss_start; d < _bss_end; d++) *d = 0;")
assert bss < fill, "the record lives in BSS: fill it after BSS is cleared"
power = text.index("fm1_start_note.rescue=FM1_START_RESCUE_POWER;")
assert fill < power < text.index("recovery_main();", power)
starts = text.index("fm1_start_note.rescue = FM1_START_RESCUE_STARTS;")
key = text.index("fm1_start_note.rescue = FM1_START_RESCUE_KEY;")
assert starts < text.index("recovery_main();", starts) < key < text.index("recovery_main();", key)
assert text.index("recovery_key()") < key
recovery = (root / "firmware/src/recovery.c").read_text()
assert "fm1_start_note_lines(&fm1_start_note" in recovery
print("PASS: start record wiring (one path, no skip, entry check before any record, storage, reason before each rescue)" +
      (" (SMK-37 Pro)" if TARGET == "smk37" else ""))
