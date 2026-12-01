#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# Build both device packages on a Mac with Colima. --check resolves inputs without Docker.
set -euo pipefail
cd "$(dirname "$0")/.."
export PATH="/usr/local/bin:/opt/homebrew/bin:$PATH"
export DOCKER_CONTEXT=colima
mode=${1:-build}
case "$mode" in build|--check) ;; *) echo "Usage: $0 [--check]" >&2; exit 2 ;; esac

device_tools="${JAMESOS_DEVICE_TOOLS:?Set JAMESOS_DEVICE_TOOLS to the directory that holds toolchain/current and AC79_SDK}"
export JIELI_TOOLCHAIN="${JIELI_TOOLCHAIN:-$device_tools/toolchain/current}"
export AC79_SDK="${AC79_SDK:-$device_tools/AC79_SDK}"
if [[ ! -x "$JIELI_TOOLCHAIN/pi32v2/bin/clang" || ! -d "$AC79_SDK" ]]; then
    echo "Set JAMESOS_DEVICE_TOOLS to the RC device-tools directory." >&2
    exit 1
fi
fm1_number=${FM1_BUILD_NUMBER:?Set FM1_BUILD_NUMBER to a checked, unused build identity}
smk_number=${SMK37_BUILD_NUMBER:?Set SMK37_BUILD_NUMBER to a checked, unused build identity}
if [[ "$fm1_number" == "$smk_number" ]]; then
    echo "Use distinct FM1_BUILD_NUMBER and SMK37_BUILD_NUMBER values." >&2
    exit 2
fi

if [[ "$mode" == build ]]; then
    docker version --format 'Colima Docker server {{.Server.Version}}'
fi
for target in fm1 smk37; do
    number="$fm1_number"
    if [[ "$target" == smk37 ]]; then number="$smk_number"; fi
    config=$(tools/build_mboot_runtime.sh "$target" "$number" --print-config)
    package=$(python3 -c 'import json,sys; print(json.load(sys.stdin)["package_path"])' <<< "$config")
    identity=$(python3 -c 'import json,sys; print(json.load(sys.stdin)["identity"])' <<< "$config")
    printf '%s -> %s\n' "$identity" "$PWD/$package"
    if [[ "$mode" == build ]]; then
        tools/build_mboot_runtime.sh "$target" "$number"
        python3 -B tools/validate_package.py "$package" --identity "$identity"
    fi
done
