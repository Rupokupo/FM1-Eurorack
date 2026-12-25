#!/usr/bin/env bash
set -uo pipefail

GRN='\033[1;32m'
DIM='\033[0;32m'
CYN='\033[1;36m'
YEL='\033[1;33m'
RST='\033[0m'

REPO="$HOME/FM1-Eurorack"
SRC_BIN="$REPO/release-v2.5.0"
OLD_REL="/mnt/c/Users/urban/Desktop/release-v2.5.0"
REL="/mnt/c/Users/urban/Desktop/release-v2.5.1"
ZIP="/mnt/c/Users/urban/Desktop/EuroTRK-v2.5.1-The-Fat-Lady.zip"

echo -e "${GRN}==================================================================${RST}"
echo -e "${GRN}  EUROTRK v2.5.1 'THE FAT LADY' — RELEASE PACKAGER${RST}"
echo -e "${GRN}==================================================================${RST}"

rm -rf "$REL" && mkdir -p "$REL/docs"

echo -e "${GRN}--- [1/4] Samlar alla 5 plattformsbinärer & firmware ---${RST}"
for f in \
    "$SRC_BIN/EuroTRK-2.5.0-win-x64.vcvplugin" \
    "$SRC_BIN/EuroTRK-2.5.0-lin-x64.vcvplugin" \
    "$SRC_BIN/EuroTRK-PC-v2.5.0.exe" \
    "$SRC_BIN/EuroTRK-Linux-v2.5.0" \
    "$SRC_BIN/EuroTRK-FM1-v2.5.0.bin" \
    "$REPO/build/felucca.fwsc"
do
    if [ -f "$f" ]; then
        cp "$f" "$REL/"
        echo -e "  ${GRN}[OK]${RST} $(basename "$f")"
    else
        echo -e "  ${YEL}[SAKNAS]${RST} $f"
    fi
done

echo -e "\n${GRN}--- [2/4] Samlar manualer (SWE & EN) till docs/ ---${RST}"
for d in \
    "$REPO"/docs/EuroTRK-*-v2.5.*-Manual-*.txt \
    "$OLD_REL"/EuroTRK-*-v2.5.*-Manual-*.txt
do
    if [ -f "$d" ]; then
        bn="$(basename "$d")"
        if [ ! -f "$REL/docs/$bn" ]; then
            cp "$d" "$REL/docs/"
            echo -e "  ${GRN}[OK]${RST} docs/$bn"
        fi
    fi
done
[ -f "$REPO/LICENSE" ] && cp "$REPO/LICENSE" "$REL/LICENSE.txt" && echo -e "  ${GRN}[OK]${RST} LICENSE.txt"

echo -e "\n${GRN}--- [3/4] Skapar README.txt i roten ---${RST}"
cat << 'README_EOF' > "$REL/README.txt"
================================================================================
EUROTRK v2.5.1 "THE FAT LADY" — RELEASE PACKAGE (ENGLISH & SVENSKA)
16-Track Eurorack & MIDI Tracker | 51/51 Features | 16 Patterns (2,048 Steps)
================================================================================

PACKAGE CONTENTS:
- EuroTRK-2.5.0-win-x64.vcvplugin : VCV Rack 2 module for Windows (73 HP)
- EuroTRK-2.5.0-lin-x64.vcvplugin : VCV Rack 2 module for Linux x64
- EuroTRK-PC-v2.5.0.exe           : Standalone Windows PC tracker (zero deps)
- EuroTRK-Linux-v2.5.0            : Native Linux X11/ALSA tracker (+ Pi ARM)
- EuroTRK-FM1-v2.5.0.bin          : Custom standalone firmware for M-VAVE FM-1
- docs/                           : Extended Manuals (VCV, Desktop, FM-1 | SWE & EN)
- SHA256SUMS.txt                  : File integrity checksums

IMPORTANT — USB MIDI HOST WIRING:
Both M-VAVE FM-1 and USB MIDI-to-CV modules (e.g., Behringer CM1A) are pure USB
Devices. Two USB Devices CANNOT communicate directly over a passive USB cable.
Connect them via a PC/VCV Host, an active USB MIDI Host box (CME H4MIDI/U6MIDI,
Kenton, DoreMIDI, Raspberry Pi), or classic TRS / 5-pin DIN MIDI.
================================================================================
README_EOF
echo -e "  ${GRN}[OK]${RST} README.txt"

echo -e "\n${GRN}--- [4/4] Genererar SHA256SUMS.txt & ZIP ---${RST}"
(cd "$REL" && find . -type f ! -name "SHA256SUMS.txt" | sort | sed 's|^\./||' | xargs sha256sum > SHA256SUMS.txt)
echo -e "${DIM}$(cat "$REL/SHA256SUMS.txt")${RST}"

if command -v zip >/dev/null 2>&1; then
    rm -f "$ZIP"
    (cd "$(dirname "$REL")" && zip -rq "$ZIP" "$(basename "$REL")")
    echo -e "\n${GRN}[ZIP KLAR]${RST} ${CYN}$ZIP${RST}"
fi

echo -e "\n${GRN}==================================================================${RST}"
echo -e "${GRN}  KLART! Komplett paket ligger i: ${CYN}$REL${RST}"
echo -e "${GRN}==================================================================${RST}"
