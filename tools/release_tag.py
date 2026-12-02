#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Pick or name the tag of a release of this fork, and the build identity it implies.

  tools/release_tag.py [--tag TAG] [--commit SHA]

Tags look like v1.0-midi-3600: the upstream JamesOS version this fork is
based on (VERSION), then the build number, which is also the package identity
(FM-1_926 + build, here FM-1_9263600). Upstream uses FM-1_967 + its own build
numbers, so the fork's identities never collide with upstream's.

The 1.0-based builds start at 3600 (FIRST_BUILD): the installer page tells an
FM-1 on m-bootloader (this fork from 3600) from one on the fork's 1.0a
(up to 2150) or 1.0b (2151 to 3599) builds by the build number alone.

- With --tag: an existing tag is released as it is (its own commit); a new one
  is created on --commit (default HEAD).
- Without --tag: a release tag already on --commit is reused; otherwise VERSION
  with the next build after the highest existing one (at least FIRST_BUILD).

Prints key=value lines for $GITHUB_OUTPUT: tag, version, build, product, commit, create.
"""
import argparse
import re
import subprocess
import sys

TAG = re.compile(r"v(?P<version>\d+\.\d+[a-z]?)-midi-(?P<build>\d{4})")
FIRST_BUILD = 3600              # web/installer.js: FM-1_926 builds from here run on m-bootloader
VERSION = "1.0"                 # upstream JamesOS release this source is based on


def git(*args):
    return subprocess.run(["git", *args], check=True, capture_output=True, text=True).stdout.strip()


def tags_with_commits():
    """{tag: commit} for every release tag in the repository."""
    out = git("for-each-ref", "--format=%(refname:short) %(objectname) %(*objectname)", "refs/tags")
    tags = {}
    for line in out.splitlines():
        name, obj, peeled = (line.split() + [""])[:3]
        if TAG.fullmatch(name):
            tags[name] = peeled or obj
    return tags


def pick(requested, commit, tags):
    """The release to make: (tag, commit, create)."""
    if requested:
        if not TAG.fullmatch(requested):
            raise ValueError(f"tag {requested!r} does not look like v{VERSION}-midi-{FIRST_BUILD}")
        if requested in tags:
            return requested, tags[requested], False
        build = TAG.fullmatch(requested)["build"]
        taken = [t for t in tags if TAG.fullmatch(t)["build"] == build]
        if taken:
            raise ValueError(f"build {build} is already released as {taken[0]}")
        return requested, commit, True
    here = sorted((t for t, c in tags.items() if c == commit), key=lambda t: int(TAG.fullmatch(t)["build"]))
    if here:
        return here[-1], commit, False
    build = max([FIRST_BUILD] + [int(TAG.fullmatch(t)["build"]) + 1 for t in tags])
    if build > 9999:
        raise ValueError("no build numbers left")
    return f"v{VERSION}-midi-{build}", commit, True


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--tag", default="")
    ap.add_argument("--commit", default="HEAD")
    a = ap.parse_args()
    try:
        tag, commit, create = pick(a.tag.strip(), git("rev-parse", a.commit + "^{commit}"), tags_with_commits())
    except ValueError as e:
        sys.exit(f"release_tag: {e}")
    m = TAG.fullmatch(tag)
    print(f"tag={tag}\nversion={m['version']}\nbuild={m['build']}\nproduct=FM-1_926{m['build']}\n"
          f"commit={commit}\ncreate={'true' if create else 'false'}")


if __name__ == "__main__":
    main()
