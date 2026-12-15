# EuroTRK v2.5 — 16-Track Eurorack & MIDI Tracker (FM-1 Hardware + Windows PC)

**EuroTRK** is a 100% silent, dedicated 16-track Eurorack USB-MIDI tracker ecosystem consisting of:
1. **EuroTRK FM-1** (`firmware/`) — Custom firmware turning the **M-VAVE FM-1** into a standalone hardware USB-MIDI/CV tracker.
2. **EuroTRK PC** (`pc/`) — A lightweight (~156 KB) standalone Windows desktop tracker (`EuroTRK-PC-v2.5.exe`) with zero external dependencies, Standard MIDI File (`.MID`) import, live USB-MIDI I/O, and 100% binary `.TRK` compatibility with the FM-1 hardware.

## Key Features (v2.5)
- **16 Polyphonic/Polymetric Tracks:** Independent track lengths (`1–128` steps), MIDI channels (`1–16`), directions (`FWD`, `REV`, `PING`, `RND`), scales, polyphonic Chord Engine (`MAJ`, `MIN`, `SUS4`, `7TH`, `OCT`), and Turing Machine lock (`0–100%`).
- **Per-Step Modulation:** Probability (`0–100%`), Ratchet (`1x–4x`), Elektron-style Trig Conditions (`1/2`, `2/2`, `1/4`, `4/4`, `1ST`, `!1ST`, `FILL`, `!FILL`, `PRE`, `!PRE`), Velocity Accent, Gapless Tie (`===`), Glide (`CC 65`), Micro-timing Delay, and `CC 74` filter/mod lanes.
- **Arrangement & Live Performance:** 32-step Order List / Pattern Chain (`P1` / `P2`), 8 Mute Scenes, RAM Slot A/B seamless switching, Euclidean generator, Smart Arpeggiator, Auto-LFO, Octavize, Reverse, Invert, Transpose, and Rotate.
- **PC Desktop Workflow (`EuroTRK-PC-v2.5.exe`):** 100% keyboard-driven tracker interface (press `F10` inside the app for the built-in scrollable manual), `.MID` to `.TRK` auto-quantizing importer, scalable track zoom (`Alt+Z`), and theme switcher (`Alt+B`).

## Building from Source
- **PC Windows Binary (via MinGW-w64):** Run `./pc/test_pc.sh` to build `pc/EuroTRK-PC-v2.5.exe` and run the automated engine test suite.
- **M-VAVE FM-1 Firmware:** See `BUILDING.md` and run `./build.sh` with the JieLi `pi32v2` toolchain.

## Manuals & License
- Full hardware manuals: `FM1-Eurorack_MANUAL_EN.txt` (English) and `FM1-Eurorack_MANUAL_SWE.txt` (Swedish).
- Licensed under **GNU GPL v3.0** (`LICENSE`). Built on foundational work by Leo Kuroshita (`@kurogedelic` / Felucca) and the JieLi/PI32V2 community.
