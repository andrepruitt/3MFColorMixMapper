#!/bin/bash
# Capture six real Store windows. Use the development build, no signing keys.
set -euo pipefail
[[ "$(uname -s)" == Darwin ]] || { echo "Run this on macOS"; exit 1; }
out="${1:-build-store/screenshots}"
mkdir -p "$out"
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
for name in 01-comparison 02-mapping 03-colormix 04-printer 05-part 06-simulation; do
  echo "Arrange the $name view using a model you can distribute."
  echo "Hide personal information. Press Return, then click the app window (Esc cancels)."
  read -r
  screencapture -iW -o -t png "$tmp/window.png"
  test -s "$tmp/window.png"
  # Preserve the aspect ratio and pad to the Store canvas without cropping controls.
  sips -Z 2880 "$tmp/window.png" --out "$tmp/fit.png" >/dev/null
  height=$(sips -g pixelHeight "$tmp/fit.png" | awk '/pixelHeight/ {print $2}')
  if ((height > 1800)); then
    sips --resampleHeight 1800 "$tmp/fit.png" >/dev/null
  fi
  sips --padToHeightWidth 1800 2880 --padColor 131416 "$tmp/fit.png" --out "$tmp/pad.png" >/dev/null
  # JPEG removes the alpha channel from window captures.
  sips -s format jpeg -s formatOptions best "$tmp/pad.png" --out "$out/$name.jpg" >/dev/null
  rm "$tmp/window.png"
done
echo "Review captures in $out before uploading."
