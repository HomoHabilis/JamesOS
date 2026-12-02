#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-only
# Build one app-only bench package with the release candidate's instrument features.
# JIELI_TOOLCHAIN and AC79_SDK are the same inputs as for tools/build.py.
set -eu
# Same container digest as the 1.0 RC builder on macOS.
: "${JIELI_DOCKER_IMAGE:=debian:bookworm-slim@sha256:7c7b2c966bc9ee8cedfeef67e0e279108992c77681fa595db4a9d65c06ccc587}"
export JIELI_DOCKER_IMAGE
cd "$(dirname "$0")/.."

if [ "$#" -lt 2 ] || [ "$#" -gt 3 ]; then
    echo "usage: $0 fm1|smk37 BUILD_NUMBER [--print-config]" >&2
    exit 2
fi
board=$1
number=$2
action=${3-}
case "$board" in fm1|smk37) ;; *) echo "unknown target: $board" >&2; exit 2 ;; esac
case "$action" in ''|--print-config) ;; *) echo "unknown argument: $action" >&2; exit 2 ;; esac

diagnostics=development
if [ "$board" = fm1 ]; then diagnostics=distribution; fi
set -- --target "$board" --build-number "$number" --diagnostics "$diagnostics" \
    --pattern-device-candidate --app-opt Oz
if [ "$board" = smk37 ]; then set -- "$@" --define FM1_ENABLE_CLOCK_COUNTER_PROBE=1; fi
if [ -n "$action" ]; then
    set -- "$@" "$action"
fi
exec python3 -B tools/build.py "$@"
