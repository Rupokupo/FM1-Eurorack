#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."

echo "=== [1/4] Kontrollerar 100% funktionsparitet (tracker.h <-> C, Windows, Linux) ==="
python3 tests/check_parity.py

echo "=== [2/4] Kor fullstandigt funktionstest (Slot A/B, Block Copy/Paste, Pattern Queue, CVMOD) ==="
./tests/test_all_features.sh
gcc -O2 -I. -Ifirmware/src tests/test_34_runtime.c firmware/src/tracker.c firmware/src/tracker_ui.c -lm -o /tmp/test_34_runtime && /tmp/test_34_runtime

echo "=== [3/4] Bygger och testar Windows-binaren (EuroTRK-PC) ==="
./pc/test_pc.sh

echo "=== [4/4] Bygger och testar Linux-binaren (EuroTRK-Linux) ==="
./linux/build_linux.sh

echo ""
echo "========================================================================"
echo "  ALLA 4 STEG GODKANDA! C-motor, Windows och Linux ar 100% i synk."
echo "========================================================================"

echo "=== [5/5] Bygger och testar VCV Rack 2-pluginen (vcv/src/EuroTRK.cpp) ==="
gcc -O2 -c firmware/src/tracker.c -o /tmp/tracker_c.o && g++ -std=c++17 -O2 -Ivcv/test_stub -Ivcv/src -Ifirmware/src vcv/test_vcv.cpp /tmp/tracker_c.o -o /tmp/test_vcv && /tmp/test_vcv
