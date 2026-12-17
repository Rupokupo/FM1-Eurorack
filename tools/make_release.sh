#!/usr/bin/env bash
set -euo pipefail
VER="${1:?Ange versionsnummer, t.ex. ./tools/make_release.sh v2.4.7}"
cd "$(dirname "$0")/.."

./tests/verify_all.sh
[ -x ./build.sh ] && ./build.sh || true

DIR="release-${VER}"
mkdir -p "$DIR"
cp pc/EuroTRK-PC-v2.4.7.exe "$DIR/EuroTRK-PC-${VER}.exe"
cp linux/EuroTRK-Linux-v2.4.7 "$DIR/EuroTRK-Linux-${VER}"
cp EuroTRK-Desktop-v2.4.7-Manual-EN.txt "$DIR/EuroTRK-Desktop-${VER}-Manual-EN.txt"
cp EuroTRK-Desktop-v2.4.7-Manual-SWE.txt "$DIR/EuroTRK-Desktop-${VER}-Manual-SWE.txt"
cp EuroTRK-FM1-v2.4.7-Manual-EN.txt "$DIR/EuroTRK-FM1-${VER}-MANUAL-EN.txt"
cp EuroTRK-FM1-v2.4.7-Manual-SWE.txt "$DIR/EuroTRK-FM1-${VER}-MANUAL-SWE.txt"
FW=$(find . -maxdepth 3 -name "*.fwsc" ! -path "./release-*/*" | head -n 1)
[ -n "$FW" ] && cp "$FW" "$DIR/EuroTRK-FM1-${VER}.fwsc"
(cd "$DIR" && rm -f SHA256SUMS.txt && sha256sum * > SHA256SUMS.txt)

git tag -f "$VER" && git push -f origin "$VER"
if command -v gh >/dev/null 2>&1; then
  gh release delete "$VER" -y 2>/dev/null || true
  gh release create "$VER" "$DIR"/* --title "EuroTRK $VER — M-VAVE FM-1 + Windows & Linux Desktop" --generate-notes
else
  echo "Klart i $DIR/ (installera gh med: sudo apt install -y gh && gh auth login)"
fi
