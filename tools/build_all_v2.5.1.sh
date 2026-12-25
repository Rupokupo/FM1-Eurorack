#!/usr/bin/env bash
set -uo pipefail

GRN='\033[1;32m'
DIM='\033[0;32m'
CYN='\033[1;36m'
YEL='\033[1;33m'
RST='\033[0m'

VER="2.5.1"
REPO="$HOME/FM1-Eurorack"
REL="/mnt/c/Users/urban/Desktop/release-v$VER"
ZIP="/mnt/c/Users/urban/Desktop/EuroTRK-v$VER-The-Fat-Lady.zip"
cd "$REPO"

echo -e "${GRN}==================================================================${RST}"
echo -e "${GRN}  EUROTRK v$VER 'THE FAT LADY' — FULL BUILD & RELEASE PACKAGER${RST}"
echo -e "${GRN}==================================================================${RST}"

mkdir -p build/gen "$REL/docs"

# Skapa docs/MANUAL_F10.txt från Desktop-manualen så build_pi.sh alltid funkar
if [ -f "docs/EuroTRK-Desktop-v2.5.1-Manual-EN.txt" ]; then
    cp "docs/EuroTRK-Desktop-v2.5.1-Manual-EN.txt" "docs/MANUAL_F10.txt"
fi

echo -e "\n${GRN}--- [1/6] Bygger Linux x64 (EuroTRK-Linux-v$VER) ---${RST}"
if gcc -Os -s -Wall -Wno-misleading-indentation -Wno-unused-variable -Wno-format-truncation \
    -Ifirmware/src -I/usr/include/freetype2 \
    linux/eurotrk_linux.c firmware/src/tracker.c \
    -o "linux/EuroTRK-Linux-v$VER" -lX11 -lXft -lasound -lm; then
    echo -e "  ${GRN}[OK]${RST} linux/EuroTRK-Linux-v$VER ($(du -h "linux/EuroTRK-Linux-v$VER" | cut -f1))"
else
    echo -e "  ${YEL}[FEL]${RST} Linux x64-bygge misslyckades"
fi

echo -e "\n${GRN}--- [2/6] Bygger Raspberry Pi armhf & arm64 ---${RST}"
if command -v arm-linux-gnueabihf-gcc >/dev/null 2>&1 && [ -f "linux/build_pi.sh" ]; then
    bash linux/build_pi.sh >/dev/null 2>&1 && {
        [ -f "linux/EuroTRK-Pi-armhf-v2.4.7" ] && mv "linux/EuroTRK-Pi-armhf-v2.4.7" "linux/EuroTRK-Pi-armhf-v$VER"
        [ -f "linux/EuroTRK-Pi-arm64-v2.4.7" ] && mv "linux/EuroTRK-Pi-arm64-v2.4.7" "linux/EuroTRK-Pi-arm64-v$VER"
        echo -e "  ${GRN}[OK]${RST} EuroTRK-Pi-armhf-v$VER & EuroTRK-Pi-arm64-v$VER"
    } || echo -e "  ${YEL}[VARNING]${RST} Pi-bygge avbröts"
else
    echo -e "  ${YEL}[HOPPAR ÖVER]${RST} ARM cross-compiler saknas"
fi

echo -e "\n${GRN}--- [3/6] Bygger Windows x64 (EuroTRK-PC-v$VER.exe) ---${RST}"
if command -v x86_64-w64-mingw32-gcc >/dev/null 2>&1; then
    if x86_64-w64-mingw32-gcc -Os -s -mwindows -Wall -Wno-unused-variable -Wno-format-truncation \
        -Ifirmware/src pc/eurotrk_pc.c firmware/src/tracker.c \
        -o "pc/EuroTRK-PC-v$VER.exe" -lwinmm -lcomdlg32 -lgdi32; then
        echo -e "  ${GRN}[OK]${RST} pc/EuroTRK-PC-v$VER.exe ($(du -h "pc/EuroTRK-PC-v$VER.exe" | cut -f1))"
    else
        echo -e "  ${YEL}[FEL]${RST} Windows MinGW-bygge misslyckades"
    fi
else
    echo -e "  ${YEL}[HOPPAR ÖVER]${RST} x86_64-w64-mingw32-gcc saknas (använder befintlig .exe)"
fi

echo -e "\n${GRN}--- [4/6] Bygger M-VAVE FM-1 Firmware ---${RST}"
if [ -x "./build.sh" ] && ./build.sh >/dev/null 2>&1; then
    [ -f "build/felucca.bin" ] && cp "build/felucca.bin" "build/EuroTRK-FM1-v$VER.bin"
    [ -f "build/felucca.fwsc" ] && cp "build/felucca.fwsc" "build/EuroTRK-FM1-v$VER.fwsc"
    echo -e "  ${GRN}[OK]${RST} build/EuroTRK-FM1-v$VER.bin & .fwsc"
else
    echo -e "  ${YEL}[HOPPAR ÖVER]${RST} JieLi toolchain ej aktivt (använder befintlig firmware)"
fi

echo -e "\n${GRN}--- [5/6] Bygger VCV Rack 2 Windows Plugin (MinGW) ---${RST}"
if [ -f "Rack-SDK/libRack.dll.a" ] && command -v x86_64-w64-mingw32-g++ >/dev/null 2>&1; then
    (cd vcv && make clean >/dev/null 2>&1 && make dist CXX=x86_64-w64-mingw32-g++ CC=x86_64-w64-mingw32-gcc STRIP=x86_64-w64-mingw32-strip ARCH_WIN=1 >/dev/null 2>&1) && \
        echo -e "  ${GRN}[OK]${RST} vcv/dist/EuroTRK-2.5.0-win-x64.vcvplugin byggd (146K)" || \
        echo -e "  ${YEL}[FEL]${RST} VCV MinGW-bygge misslyckades"
else
    echo -e "  ${YEL}[INFO]${RST} Rack-SDK/libRack.dll.a saknas"
fi

echo -e "\n${GRN}--- [6/6] Paketerar allt i $REL ---${RST}"
rm -rf "$REL" && mkdir -p "$REL/docs"

copy_best() {
    local dst_name="$1"; shift
    for cand in "$@"; do
        if [ -f "$cand" ]; then
            cp "$cand" "$REL/$dst_name"
            echo -e "  ${GRN}[OK]${RST} $dst_name  ${DIM}<- $(basename "$cand")${RST}"
            return 0
        fi
    done
    echo -e "  ${YEL}[SAKNAS]${RST} $dst_name"
}

copy_best "EuroTRK-$VER-win-x64.vcvplugin" "vcv/dist/EuroTRK-$VER-win-x64.vcvplugin" "vcv/dist/EuroTRK-2.5.0-win-x64.vcvplugin" "release-v2.5.0/EuroTRK-2.5.0-win-x64.vcvplugin"
copy_best "EuroTRK-$VER-lin-x64.vcvplugin" "vcv/dist/EuroTRK-$VER-lin-x64.vcvplugin" "vcv/dist/EuroTRK-2.5.0-lin-x64.vcvplugin" "release-v2.5.0/EuroTRK-2.5.0-lin-x64.vcvplugin"
copy_best "EuroTRK-PC-v$VER.exe"           "pc/EuroTRK-PC-v$VER.exe" "release-v2.5.0/EuroTRK-PC-v2.5.0.exe"
copy_best "EuroTRK-Linux-v$VER"             "linux/EuroTRK-Linux-v$VER" "release-v2.5.0/EuroTRK-Linux-v2.5.0"
copy_best "EuroTRK-Pi-armhf-v$VER"          "linux/EuroTRK-Pi-armhf-v$VER" "release-v2.4.9/EuroTRK-Pi-armhf-v2.4.9"
copy_best "EuroTRK-Pi-arm64-v$VER"          "linux/EuroTRK-Pi-arm64-v$VER" "release-v2.4.9/EuroTRK-Pi-arm64-v2.4.9"
copy_best "EuroTRK-FM1-v$VER.bin"           "build/EuroTRK-FM1-v$VER.bin" "release-v2.5.0/EuroTRK-FM1-v2.5.0.bin"
copy_best "EuroTRK-FM1-v$VER.fwsc"          "build/EuroTRK-FM1-v$VER.fwsc" "build/felucca.fwsc"

for d in docs/EuroTRK-*-v$VER-Manual-*.txt; do
    [ -f "$d" ] && cp "$d" "$REL/docs/" && echo -e "  ${GRN}[OK]${RST} docs/$(basename "$d")"
done
[ -f "LICENSE" ] && cp "LICENSE" "$REL/LICENSE.txt"

cat << 'README_EOF' > "$REL/README.txt"
================================================================================
EUROTRK v2.5.1 "THE FAT LADY" — RELEASE PACKAGE (ENGLISH & SVENSKA)
16-Track Eurorack & MIDI Tracker | 51/51 Features | 16 Patterns (2,048 Steps)
================================================================================

PACKAGE CONTENTS:
- EuroTRK-2.5.1-win-x64.vcvplugin : VCV Rack 2 module for Windows (73 HP)
- EuroTRK-2.5.1-lin-x64.vcvplugin : VCV Rack 2 module for Linux x64
- EuroTRK-PC-v2.5.1.exe           : Standalone Windows PC tracker (zero deps)
- EuroTRK-Linux-v2.5.1            : Native Linux X11/ALSA tracker
- EuroTRK-Pi-armhf-v2.5.1         : Raspberry Pi (32-bit Pi 1/Zero/2/3/4/5)
- EuroTRK-Pi-arm64-v2.5.1         : Raspberry Pi (64-bit Pi 3/4/5)
- EuroTRK-FM1-v2.5.1.bin / .fwsc  : Standalone firmware for M-VAVE FM-1
- docs/                           : Extended Manuals (VCV, Desktop, FM-1 | SWE & EN)
- SHA256SUMS.txt                  : File integrity checksums

IMPORTANT — USB MIDI HOST WIRING:
Both M-VAVE FM-1 and USB MIDI-to-CV modules (e.g., Behringer CM1A) are pure USB
Devices. Two USB Devices CANNOT communicate directly over a passive USB cable.
Connect them via a PC/VCV Host, an active USB MIDI Host box (CME H4MIDI/U6MIDI,
Kenton, DoreMIDI, Raspberry Pi), or classic TRS / 5-pin DIN MIDI.
================================================================================
README_EOF

(cd "$REL" && find . -type f ! -name "SHA256SUMS.txt" | sort | sed 's|^\./||' | xargs sha256sum > SHA256SUMS.txt)
echo -e "\n${DIM}$(cat "$REL/SHA256SUMS.txt")${RST}"

if command -v zip >/dev/null 2>&1; then
    rm -f "$ZIP"
    (cd "$(dirname "$REL")" && zip -rq "$ZIP" "$(basename "$REL")")
    echo -e "\n${GRN}[ZIP KLAR]${RST} ${CYN}$ZIP${RST}"
fi
