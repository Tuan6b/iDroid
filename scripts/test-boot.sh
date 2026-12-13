#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later

# Boots the whole system of work/local/root (or IDROID_LOCAL_DIR's) on this arm64 Linux
# machine, without a device or a GPU, and says how far it gets:
#   scripts/test-boot.sh [SECONDS [LOG_DIR [ikernel options]]]
# LOG_DIR (work/local by default) gets boot.log (ikernel's, to triage with triage-log.sh) and
# progress.log: every half minute the guest's processes, and what the panel shows as numbers
# and the words tesseract reads on it, before and after a tap and a swipe. No picture is kept:
# it is the firmware's.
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
setsid "$IK" --root "$D/root" --battery-socket "$D/battery.sock" --log missing "$@" /sbin/launchd > "$OUT/boot.log" 2>&1 < /dev/null &
# The battery, as the app sends it (kernel/hostlink.h): with no reading the gauge is empty, and
# iOS 18 puts its low battery alert over the Home Screen.
python3 - "$D/battery.sock" <<'P' &
import socket, struct, sys, time
for _ in range(100):
    try:
        s = socket.socket(socket.AF_UNIX)
        s.connect(sys.argv[1])
        # 80%, discharging, on battery, present, 25.0 C, 3900 mV, -200 mA, 2500 mAh, 10 cycles
        s.sendall(struct.pack("<I9i", 0x54424449, 80, 3, 0, 1, 250, 3900, -200, 2500, 10))
        break
    except OSError:
        time.sleep(0.02)
P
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
# What the panel shows: a frame's numbers and its words.
look() {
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
}
# Where the last frame has the app whose name is the word $1, as "x y" across the panel; nothing
# if it has not. The icon is over its name, which is not itself a target.
icon_at() {
  timeout 60 tesseract "$SHOT/a.png" - tsv 2>/dev/null |
    awk -F'\t' -v word="$1" 'NR == 2 { w = $9; h = $10 }
      $12 == word { print ($7 + $9 / 2) / w, ($8 + $10 / 2) / h - 0.035; exit }' || true
}
while :; do
  sleep 30
  T=$(($(date +%s) - START))
  N=$(guests | sort | tr '\n' ' ')
  echo "== ${T}s: $(echo "$N" | wc -w) processes: $N"
  look
  # Two minutes in, a finger: each round opens Settings where the Home Screen shows it, then
  # swipes up, which leaves the app (or the Lock Screen) for the Home Screen.
  if [ "$T" -ge 120 ]; then
    AT=$(icon_at Settings)
    if [ -n "$AT" ]; then
      echo "-- tap on Settings ($AT)"
      # shellcheck disable=SC2086 # two numbers
      timeout 20 python3 tools/panel.py tap $AT || true
      sleep 8; look
    fi
    echo "-- swipe up"
    timeout 20 python3 tools/panel.py wake swipe 0.5 0.995 0.5 0.3 0.3 || true
    sleep 4; look
  fi
  [ -n "$N" ] || { echo "the system ended"; break; }
  [ "$T" -lt "$SECONDS_TO_RUN" ] || break
done 2>&1 | tee "$OUT/progress.log"
# A screen that stayed dark: where the two processes that draw it wait goes to boot.log
# (addresses, for scripts/sym.sh).
if tail -n 3 "$OUT/progress.log" | grep -q 'panel: [0-4]% lit'; then
  # shellcheck disable=SC2046 # a list of pids
  kill -30 $(pgrep -u "$(id -u)" -x 'SpringBoard|backboardd') && sleep 10 || true
fi
dkill
scripts/triage-log.sh "$OUT/boot.log" 2>&1 | tee "$OUT/triage.log"
