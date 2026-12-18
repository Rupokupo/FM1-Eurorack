> **[DOWNLOAD LATEST STABLE RELEASE: EuroTRK v2.4.7](https://github.com)** — *Recommended for all users (FM-1, Windows, Linux & Raspberry Pi). Older versions are deprecated.*

# EuroTRK v2.4.6 — 16-Track Eurorack & MIDI Tracker (FM-1 Hardware + Windows PC)

**EuroTRK** is a 100% silent, dedicated 16-track Eurorack USB-MIDI tracker ecosystem consisting of:
1. **EuroTRK FM-1** (`firmware/`) — Custom firmware turning the **M-VAVE FM-1** into a standalone hardware USB-MIDI/CV tracker.
2. **EuroTRK PC** (`pc/`) — A lightweight (~156 KB) standalone Windows desktop tracker (`EuroTRK-PC-v2.4.6.exe`) with zero external dependencies, Standard MIDI File (`.MID`) import, live USB-MIDI I/O, and 100% binary `.TRK` compatibility with the FM-1 hardware.

## Key Features (v2.4.6)
- **16 Polyphonic/Polymetric Tracks:** Independent track lengths (`1–128` steps), MIDI channels (`1–16`), directions (`FWD`, `REV`, `PING`, `RND`), scales, polyphonic Chord Engine (`MAJ`, `MIN`, `SUS4`, `7TH`, `OCT`), and Turing Machine lock (`0–100%`).
- **Per-Step Modulation:** Probability (`0–100%`), Ratchet (`1x–4x`), Elektron-style Trig Conditions (`1/2`, `2/2`, `1/4`, `4/4`, `1ST`, `!1ST`, `FILL`, `!FILL`, `PRE`, `!PRE`), Velocity Accent, Gapless Tie (`===`), Glide (`CC 65`), Micro-timing Delay, and `CC 74` filter/mod lanes.
- **Arrangement & Live Performance:** 32-step Order List / Pattern Chain (`P1` / `P2`), 8 Mute Scenes, RAM Slot A/B (`Ctrl+Tab`), Bar-Synced Pattern Queue (`Shift+Tab`/`Alt+Q`), Block Copy/Paste (`Ctrl+K/L`), Order List Editor (`Alt+W`, `Alt+3..6`), Track Clock Div/Mult (`Alt+7/8`), optional 16-Slot Live Setlist Bank (`Alt+F3..F6`), Euclidean generator, Smart Arpeggiator, Auto-LFO, Octavize, Reverse, Invert, Transpose, and Rotate.
- **PC Desktop Workflow (`EuroTRK-PC-v2.4.6.exe`):** 100% keyboard-driven tracker interface (press `F10` inside the app for the built-in scrollable manual), `.MID` to `.TRK` auto-quantizing importer, scalable track zoom (`Alt+Z`), and theme switcher (`Alt+B`).


## Exclusive Feature: `CVMOD` — 14-Bit Analog CV Modulation on Any Basic MIDI-to-CV (e.g. Behringer CM1A)
Unlike standard trackers that require expensive multi-channel CV interfaces for LFOs, envelopes, and accents, **EuroTRK introduces `CVMOD` (`CVMD`)** — a dedicated track mode that turns any standard pitch-only MIDI-to-CV converter (such as the **Behringer CM1A**, **Doepfer MCV4**, or **Kenton Pro-Solo**) into a **14-bit high-resolution analog CV modulator**:
- **How it works:** When a track is set to `CVMD` (`Alt+Y` on PC / `Knob 3` on FM-1), EuroTRK holds a silent reference gate (`C-3`) and converts the track's **CC 74 / Auto-LFO (`Alt+L`)**, **Velocity Accents (`ACC!`)**, and **AD Envelope (`ENV`)** into smooth **14-bit MIDI Pitch Bend (`0–16383`)**.
- **Setup tip (Behringer CM1A):** Set Pitch Bend range to **`±12 semitones`** in Behringer SynthTribe (or run CM1A in Duophonic Mode: Track 1 = Pitch/Gate on `CV1/TRIG1`, Track 2 set to `CVMD` = smooth `-1V` to `+1V` Filter Cutoff / VCA CV on `CV2`).

## Building from Source

### Linux Desktop (`EuroTRK-Linux-v2.4.6`, ~112 KB)
Native X11 + Xft TrueType + ALSA MIDI sequencer port with 100% keyboard control, `.TRK` binary compatibility, and exclusive `CVMOD` support:
```bash
sudo apt-get install -y libx11-dev libxft-dev libasound2-dev fonts-dejavu-core
./linux/build_linux.sh
./linux/EuroTRK-Linux-v2.4.6
```

- **PC Windows Binary (via MinGW-w64):** Run `./pc/test_pc.sh` to build `pc/EuroTRK-PC-v2.4.6.exe` and run the automated engine test suite.
- **M-VAVE FM-1 Firmware:** See `BUILDING.md` and run `./build.sh` with the JieLi `pi32v2` toolchain.

## Manuals & License
- Full hardware manuals: `FM1-Eurorack_MANUAL_EN.txt` (English) and `FM1-Eurorack_MANUAL_SWE.txt` (Swedish).
- Licensed under **GNU GPL v3.0** (`LICENSE`). Built on foundational work by Leo Kuroshita (`@kurogedelic` / Felucca) and the JieLi/PI32V2 community.

> **Windows SmartScreen Note:** Because `EuroTRK-PC-v2.4.6.exe` is an independent open-source binary without a commercial code-signing certificate, Windows SmartScreen may show a warning on first launch. Click **"More info" -> "Run anyway"** (you can verify the file hash against `SHA256SUMS.txt` in the release).

## Feedback, Tracks & Community
Tested EuroTRK on your FM-1 or Eurorack rig? Share your `.TRK` patterns, setup photos, bug reports, or feature ideas in **GitHub Issues** or **Discussions**!
