#!/bin/sh
# Fallen Imperium - the macOS app icon: the Windows icon (its 256x256 picture) -> an .icns, with the tools every Mac has
# (sips, iconutil). Usage: make-icns.sh ti4.ico out.icns
set -e
ico=$1
out=$2
work=$(mktemp -d "${TMPDIR:-/tmp}/ti4icns.XXXXXX")
trap 'rm -r "$work"' EXIT
mkdir "$work/ti4.iconset"
sips -s format png "$ico" --out "$work/base.png" >/dev/null
for s in 16 32 128 256 512; do
  sips -z $s $s "$work/base.png" --out "$work/ti4.iconset/icon_${s}x${s}.png" >/dev/null
  d=$((s * 2))
  sips -z $d $d "$work/base.png" --out "$work/ti4.iconset/icon_${s}x${s}@2x.png" >/dev/null
done
iconutil -c icns "$work/ti4.iconset" -o "$out"
