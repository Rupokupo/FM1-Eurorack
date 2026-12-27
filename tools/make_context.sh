#!/usr/bin/env bash
set -euo pipefail

OUT="/mnt/c/Users/urban/Desktop/EuroTRK-AI-CONTEXT.txt"
DEV_HASH=$(git -C "$HOME/FM1-Eurorack" rev-parse HEAD 2>/dev/null || echo "N/A")
VCV_HASH=$(git -C "$HOME/EuroTRK-VCV-Library" rev-parse HEAD 2>/dev/null || echo "N/A")

cat << CTX > "$OUT"
================================================================================
EUROTRK v2.5.1 "THE FAT LADY" — COMPACT AI SESSION CONTEXT (~15 KB)
Generated : $(date)
Main Repo : /home/urban/FM1-Eurorack (commit: $DEV_HASH)
VCV Repo  : /home/urban/EuroTRK-VCV-Library (commit: $VCV_HASH)
VCV Issue : https://github.com
================================================================================

1. RULES & CONSTRAINTS
- Strict 51/51 feature parity across all platforms (no new engine features).
- Shared C engine: firmware/src/tracker.h & tracker.c (.TRK3 RLE format).
- __attribute__((section(".pool"))) MUST remain guarded with #if defined(__PI32V2__).
- Order List block transitions reset track steps; Gapless Tie (===) respects play_dir (REV/RANDOM).
- All builds run directly in WSL (Ubuntu) using native gcc, MinGW, and ARM cross-compilers.

2. EXACT PATHS & BUILD COMMANDS (WSL -> WINDOWS)
- Master 1-Click Build & Release Packager:
  ~/FM1-Eurorack/tools/build_all_v2.5.1.sh
- VCV Rack 2 Windows Plugin (MinGW in WSL, no MSYS2):
  (cd ~/FM1-Eurorack/vcv && make clean && make dist CXX=x86_64-w64-mingw32-g++ CC=x86_64-w64-mingw32-gcc STRIP=x86_64-w64-mingw32-strip ARCH_WIN=1)
- Local Rack2 Plugins Dir:
  /mnt/c/Users/urban/AppData/Local/Rack2/plugins-win-x64/
- Release Output Dir & ZIP:
  /mnt/c/Users/urban/Desktop/release-v2.5.1/
  /mnt/c/Users/urban/Desktop/EuroTRK-v2.5.1-The-Fat-Lady.zip
- Full Code Snapshots:
  /mnt/c/Users/urban/Desktop/EuroTRK-v2.5.1-UP-TO-DATE-SNAPSHOT-*.txt

3. CURRENT TODO & ROADMAP (TODO_v2.5.1.md)
--------------------------------------------------------------------------------
$(cat "$HOME/FM1-Eurorack/TODO_v2.5.1.md" 2>/dev/null)

4. SHARED ENGINE API (firmware/src/tracker.h)
--------------------------------------------------------------------------------
$(cat "$HOME/FM1-Eurorack/firmware/src/tracker.h" 2>/dev/null)
CTX

echo -e '\033[1;32m[OK] Uppdaterade ren EuroTRK AI-startfil:\033[0m '"$OUT"' ('"$(du -h "$OUT" | cut -f1)"')'
