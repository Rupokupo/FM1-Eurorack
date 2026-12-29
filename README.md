# EUROTRK v2.5.2

**16-Track Deterministic Eurorack & MIDI Tracker / Sequencer | 64 Patterns (8,192 Steps) | 6 Platforms**

> **[Download Latest Release (v2.5.2)](https://github.com)** • **[Full Manuals (`docs/`)](docs/)** • **[Svensk README](README.sv.md)**

EUROTRK is a **100% zero-audio, deterministic MIDI & Eurorack control sequencer** (inspired by Cirklon, NerdSEQ, and FastTracker II) powered by a single shared C engine (`firmware/src/tracker.c`) with binary-compatible `.TRK4` streaming RLE song files across **6 hardware and software platforms**.

---

### Why Use a Tracker for Eurorack & MIDI?
Unlike a traditional DAW Piano Roll where automation, probability, and timing are hidden in separate lanes, a tracker puts **note, velocity (1–127), probability, ratchets, trig conditions, micro-timing, and CC/CV modulation on a single row per step**:
- **Zero-Audio Determinism:** No internal audio engine or sample mixer = zero audio latency and rock-solid MIDI & CV clock sync.
- **14-Bit CVMOD (16,384 Steps):** Converts Auto-LFOs, step modulation, accents, and AD envelopes into 14-bit Pitch Bend + VCV CV — turning simple pitch-only MIDI-to-CV boxes (such as Behringer CM1A or Doepfer MCV4) into stair-step-free analog modulation sources.
- **Marinelli Rhythm Split:** Split pitch (notes/chords) on Track 1 and filter/VCA rhythm (CVMOD + Euclidean/Groove) on Track 2 for instant polyrhythmic motion.
- **Hybrid Studio Power:** Drive 2–4 Eurorack voices via MIDI-to-CV while simultaneously sequencing up to 12–14 hardware synths, drum machines, or DAW instruments over MIDI CH 1–16.

---

### Supported Platforms (100% `.TRK4` File Compatible)

| Platform | Binary / Package | Highlights |
| :--- | :--- | :--- |
| **M-VAVE FM-1 Hardware** | `EuroTRK-FM1-v2.5.2.bin` / `.fwsc` | Standalone firmware, 47 SEQ tools, 32 Flash song slots, USB Mass Storage (`Boot + REC`) |
| **VCV Rack 2 (Win & Linux)** | `EuroTRK-2.5.2-win-x64.vcvplugin` | `EuroTRK16` (73 HP, 48 Mono + Poly CV) + `EuroTRKExp` (12 HP Expander) |
| **Windows PC Desktop** | `EuroTRK-PC-v2.5.2.exe` | Zero-dependency standalone `.exe` (~107 KB) + built-in `F10` manual |
| **Linux Desktop (X11/ALSA)** | `EuroTRK-Linux-v2.5.2` | Native X11/ALSA binary (~83 KB) with `--fullscreen` & `--embedded` kiosk mode |
| **Raspberry Pi (1–5 / Zero)** | `EuroTRK-Pi-armhf` / `arm64-v2.5.2` | Prebuilt 32/64-bit ARM binaries + 1-minute autostart hardware kiosk (`install_pi_kiosk.sh`) |
| **Anbernic Handheld** | `EuroTRK-Handheld-v2.5.2-PortMaster.zip` | RG35XX H / RG40XX H 640x480 SDL2 + ALSA USB-MIDI Host (`handheld/`) |

---

### Key Features in v2.5.2 (60/60 Verified)
- **64 Patterns (8,192 Steps) & 64-Step Order List** with lossless `.TRK4` streaming RLE compression.
- **4x4 Live Performance View** (`FM-1 LIVE PERF`, `Desktop/VCV F9`, `Handheld [2:PERF]`) for live muting, pattern launching, scene randomization, and macro sweeps.
- **Boolean Logic Tracks (`AND` / `OR` / `XOR` / `NOT`)** deriving rhythmic triggers and gates between tracks.
- **Scale-Aware Turing Mutation** (`+/-1` or `+/-2` scale degrees locked inside 7 musical scales) + **Euclidean, Smart Arp, Auto-LFO, Chord Engine & Round-Robin Voice Allocation**.
- **4-Channel Macro Knob** (`CC74 Cutoff`, `CC71 Reso`, `CC73 Attack`, `CC72 Decay`), **Live Scene Randomizer**, and **Mute Scenes Morphing** (`2 tracks/bar` transition across `S1–S8`).
- **True Per-Step Velocity (1–127)** with MIDI-In Step Record & **Channel Aftertouch (`0xD0`)**.

---

### Documentation (`docs/`)
Full English & Swedish user manuals for every platform are available in the [`docs/`](docs/) folder:
- **Desktop (Windows / Linux / Pi):** `EuroTRK-Desktop-v2.5.2-Manual-EN.txt` / `SWE.txt`
- **M-VAVE FM-1 Hardware:** `EuroTRK-FM1-v2.5.2-Manual-EN.txt` / `SWE.txt`
- **VCV Rack 2 (`EuroTRK16` + `EuroTRKExp`):** `EuroTRK-VCV-v2.5.2-Manual-EN.txt` / `SWE.txt`
- **Anbernic Handheld:** `EuroTRK-Handheld-v2.5.2-Manual-EN.txt` / `SWE.txt`
- **Extended Complete Manual:** `EuroTRK-v2.5.2-Extended-Manual-EN.txt` / `SWE.txt`
