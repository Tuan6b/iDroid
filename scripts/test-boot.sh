#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later

# Boots the whole system of work/local/root (or IDROID_LOCAL_DIR's) on this arm64 Linux
# machine, without a device or a GPU, and says how far it gets:
#   scripts/test-boot.sh [SECONDS [LOG_DIR [ikernel options]]]
# LOG_DIR (work/local by default) gets boot.log (ikernel's, to triage with triage-log.sh) and
# progress.log: every half minute the guest's processes, and what the panel shows as numbers
# and the words tesseract reads on it. No picture is kept: it is the firmware's.
set -e
cd "$(dirname "$0")/.."
IDROID_TARGET=local
export IDROID_TARGET
. scripts/device.sh
SECONDS_TO_RUN="${1:-600}"
OUT="${2:-$D}"
[ $# -lt 2 ] || shift
[ $# -lt 1 ] || shift
[ -e "$D/root/sbin/launchd" ] || { echo "no firmware in $D/root (fwprep install -root $D/root)" >&2; exit 1; }
dkill
dput build/android/ikernel "$IK"
scripts/prepare-data.sh >/dev/null
setsid "$IK" --root "$D/root" --log missing "$@" /sbin/launchd > "$OUT/boot.log" 2>&1 < /dev/null &
SHOT="$(mktemp -d)"
trap 'dkill; rm -rf "$SHOT"' EXIT
START=$(date +%s)
guests() {
  for p in $(ps -o pid= -u "$(id -u)"); do
    for t in /proc/"$p"/task/*; do
      case "$(readlink "$t/exe" 2>/dev/null)" in "$IK"*) cat "/proc/$p/comm" 2>/dev/null; break ;; esac
    done
  done
}
while :; do
  sleep 30
  T=$(($(date +%s) - START))
  N=$(guests | sort | tr '\n' ' ')
  echo "== ${T}s: $(echo "$N" | wc -w) processes: $N"
  if timeout 20 python3 tools/panel.py shot "$SHOT/a.png" >"$SHOT/out" 2>&1; then
    sed "s|$SHOT/||" "$SHOT/out"
    python3 - "$SHOT/a.png" <<'P' || true
import sys
from PIL import Image
im = Image.open(sys.argv[1]).convert("RGB")
px = list(im.resize((im.width // 8, im.height // 8)).getdata())
lit = sum(1 for p in px if max(p) > 24)
print(f"   panel: {100 * lit // len(px)}% lit, {len(set(px))} colours")
P
    command -v tesseract >/dev/null &&
      echo "   words: $(timeout 60 tesseract "$SHOT/a.png" - 2>/dev/null | tr -s ' \n' '  ' | cut -c1-600)"
  else
    echo "   panel: no frame ($(tail -n 1 "$SHOT/out" | cut -c1-120))"
  fi
  [ -n "$N" ] || { echo "the system ended"; break; }
  [ "$T" -lt "$SECONDS_TO_RUN" ] || break
done 2>&1 | tee "$OUT/progress.log"
dkill
scripts/triage-log.sh "$OUT/boot.log" 2>&1 | tee "$OUT/triage.log"
