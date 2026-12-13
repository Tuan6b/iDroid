#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later

# The GPU's host on this arm64 Linux machine (IDROID_TARGET=local scripts/build-gpu.sh lib host),
# on whatever Vulkan driver it has, lavapipe included:
#   scripts/gpu-local.sh start [LOG]   # and wait until it listens (work/local/gpu-host.log)
#   scripts/gpu-local.sh options       # what a boot with it gives ikernel, as boot-gpu.sh does:
#                                      #   scripts/test-boot.sh 600 work/local $(scripts/gpu-local.sh options)
#   scripts/gpu-local.sh stop
# The root needs the Metal bundle in System/Library/Extensions (build/gpu/bundle). Nothing is
# shown by this host: ikernel's panel link has the picture, out of the surfaces' memory.
set -e
cd "$(dirname "$0")/.."
D="${IDROID_LOCAL_DIR:-$PWD/work/local}"
SOCKET="$D/gpu-home/gpu.sock"  # in a directory of this user alone: the host takes whoever connects
case "$1" in
start)
    LOG="${2:-$D/gpu-host.log}"
    mkdir -p "$D/gpu-home/tmp"
    chmod 700 "$D/gpu-home"
    # shellcheck disable=SC2086 # a list of options
    HOME="$D/gpu-home" TMPDIR="$D/gpu-home/tmp" setsid build/gpu/host/bin/gpu-host ${HOST_FLAGS--v} "$SOCKET" \
        > "$LOG" 2>&1 < /dev/null &
    echo $! > "$D/gpu-host.pid"
    i=0
    until grep -q 'listening on' "$LOG" 2>/dev/null; do
        i=$((i + 1))
        [ $i -le 60 ] && kill -0 "$(cat "$D/gpu-host.pid")" 2>/dev/null || { echo "the host did not start:" >&2; tail -n 20 "$LOG" >&2; exit 1; }
        sleep 0.5
    done
    ;;
options)
    echo "--gpu $SOCKET --gpu-not cameracaptured --guest-env CA_DISABLE_PRECOMPILED_PIPELINES=1" \
        "--guest-env CA_DISABLE_COMPRESSED_CG_IMAGES=1 --guest-env RB_DISABLE_GPU=1" \
        "--guest-env CA_DISABLE_COMPUTE_BLUR=1 --guest-env CA_DISABLE_BACKDROP_COMPUTE=1"
    ;;
stop)
    [ ! -f "$D/gpu-host.pid" ] || kill "$(cat "$D/gpu-host.pid")" 2>/dev/null || true
    rm -f "$D/gpu-host.pid"
    ;;
*) sed -n 5,13p "$0" | cut -c3- >&2; exit 2 ;;
esac
