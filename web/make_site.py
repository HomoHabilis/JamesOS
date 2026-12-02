#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Make the installer site (GitHub Pages):

  index.html                 index_pkg.html with fm1pkg.js, fm1ota.js, installer.js and the metadata inlined
  firmware/APP.fwsc          this build's application package, for an FM-1 already on m-bootloader
  firmware/MOVE.fwsc         the same build with m-bootloader 3.0, for an FM-1 on JamesOS 1.0b or the official V15
  firmware/V16.fwsc          the same with the project store cleared, for an FM-1 on the official V16 only
  firmware/FM-1_015.fwsc     the official V15, to return to

  web/make_site.py APP.fwsc VERSION OUT_DIR --move MOVE.fwsc --v16 V16.fwsc [--v15 FM-1_015.fwsc] [--source URL]

MOVE and V16 are made from APP by tools/build_mboot_move_package.py (without
and with --clear-vm). The page installs only bytes that match the identities,
update loaders and SHA-256 digests recorded here, and each package is checked
here for the loader the page expects: this build's own for APP, M-VAVE's
for MOVE ("ota-FM-1_015") and V16 ("ota-FM-1_016", the name it answers under
when started from V16).
"""
import argparse
import hashlib
import json
import re
import sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
ROOT = HERE.parent
sys.path.insert(0, str(ROOT / "tools"))
import validate_package  # noqa: E402
import base_package  # noqa: E402

BLOCKS, BLK, KEEP = 20, 0x30, 0x2F
IDENTITY = re.compile(r"FM-1_926\d{4}")


def strip_module(src):
    """A module's source for inlining: no export keywords, no imports."""
    src = re.sub(r"^export\s+", "", src, flags=re.M)
    return re.sub(r"^import .*?;\n", "", src, flags=re.M)


def product_of(raw):
    """The package identity: one marker byte after each of the first 20 blocks (fm1pkg.js productOf)."""
    return "".join(chr((m - i - 1) & 0xFF) for i in range(BLOCKS) if (m := raw[i * BLK + KEEP]) != 0x7D)


def entry(raw, name, **more):
    return {"product": product_of(raw), "pkg": "firmware/" + name,
            "sha256": hashlib.sha256(raw).hexdigest(), **more}


def check(path, identity, loader, clears_vm):
    """A package's bytes, refused unless the validator finds this identity, loader and VM option."""
    raw = path.read_bytes()
    info = validate_package.validate(raw, expected_identity=identity)
    if not (loader.fullmatch(info.get("loader_identity") or "") and bool(info.get("clears_vm")) == clears_vm):
        raise SystemExit(f"{path}: loader {info.get('loader_identity')!r}, clears the project store: "
                         f"{info.get('clears_vm')}; expected {loader.pattern}, {clears_vm}")
    return raw, info["loader_identity"]


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("app", type=Path)
    ap.add_argument("version")
    ap.add_argument("out", type=Path)
    ap.add_argument("--move", type=Path, required=True)
    ap.add_argument("--v16", type=Path, required=True)
    ap.add_argument("--v15", type=Path, default=ROOT / "build" / "base" / "FM-1_015.fwsc")
    ap.add_argument("--source", default="https://github.com/aarongrando/JamesOS")
    a = ap.parse_args()

    product = product_of(a.app.read_bytes())
    if not IDENTITY.fullmatch(product):
        raise SystemExit(f"{a.app}: identity {product!r} is not a JamesOS package of this fork (FM-1_926xxxx)")
    app, app_loader = check(a.app, product, re.compile(r"ota-FM-1_9\d\d"), False)
    move, move_loader = check(a.move, product, re.compile("ota-FM-1_015"), False)
    v16, v16_loader = check(a.v16, product, re.compile("ota-FM-1_016"), True)
    v15 = base_package.fetch_v15(a.v15)

    html = (HERE / "index_pkg.html").read_text(encoding="utf-8")
    lib = "\n".join(strip_module((HERE / f).read_text(encoding="utf-8"))
                    for f in ("fm1pkg.js", "fm1ota.js", "installer.js"))
    stem = f"jamesos-{re.sub(r'[^A-Za-z0-9.-]', '-', a.version)}"
    names = {"app": stem + ".fwsc", "move": stem + "-with-bootloader.fwsc",
             "v16": stem + "-with-bootloader-from-v16.fwsc", "stock": "FM-1_015.fwsc"}
    files = {"app": app, "move": move, "v16": v16, "stock": v15}
    meta = json.dumps({"version": a.version, "source": a.source,
                       "app": entry(app, names["app"], loader=app_loader),
                       "move": entry(move, names["move"], loader=move_loader),
                       "v16": entry(v16, names["v16"], loader=v16_loader),
                       "stock": entry(v15, names["stock"])})
    for mark in ("/*LIB*/", "/*META*/"):
        if html.count(mark) != 1:
            raise SystemExit(f"index_pkg.html must contain {mark} once; update make_site.py")
    html = html.replace("/*LIB*/", lib).replace("/*META*/", meta)

    fw = a.out / "firmware"
    fw.mkdir(parents=True, exist_ok=True)
    for old in fw.glob("*.fwsc"):
        old.unlink()
    for k, raw in files.items():
        (fw / names[k]).write_bytes(raw)
    licenses = a.out / "licenses"
    licenses.mkdir(exist_ok=True)
    for f in (HERE / "licenses").glob("*.txt"):
        (licenses / f.name).write_bytes(f.read_bytes())
    (a.out / "index.html").write_text(html, encoding="utf-8")
    (a.out / ".nojekyll").write_text("", encoding="utf-8")
    print(f"site: {a.out}: index.html ({len(html)} B), {product}: " +
          ", ".join(f"{names[k]} ({len(files[k])} B)" for k in files) +
          f"; loaders {app_loader}, {move_loader}, {v16_loader}; licences")


if __name__ == "__main__":
    main()
