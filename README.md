# EUROTRK v2.5.1 "The Fat Lady"
**16-Track Eurorack & MIDI Tracker | 51/51 Features | 16 Patterns (2,048 Steps) | Cross-Platform**

[Download Latest Release (v2.5.1)](https://github.com)

**EuroTRK** turns Windows PC, Linux, Raspberry Pi, VCV Rack 2, and the **M-VAVE FM-1** hardware synthesizer into a unified 16-track Eurorack & MIDI tracker. All 5 platforms run the exact same C sequencer engine and share **100% binary-compatible `.TRK3` files** (lossless 4-byte RLE compression, 96% smaller than raw).

---

### Two Signature Inventions
* **14-Bit CVMOD (`16,384` steps):** Converts Auto-LFO, per-step CC 74, Velocity Accents, and AD Envelopes into high-resolution 14-bit Pitch Bend (and `-5V..+5V` / `0..+5V` CV in VCV Rack 2) — turning basic pitch-only MIDI-to-CV boxes (such as Behringer CM1A or Doepfer MCV4) into smooth, stair-step-free analog modulators.
* **Marinelli Rhythm Split:** Separate pitch and rhythm across two tracks — let Track 1 play slow melodies/chords (`NOTE` + `===` Tie) while Track 2 sculpts the filter and VCA rhythm (`CVMD` + `RHYTHM` / `PTCH FLW`).

---

### 5 Platforms — One Unified Song Format (`.TRK3`)

| Platform | File in Release | Highlights |
| :--- | :--- | :--- |
| **VCV Rack 2 (Win & Linux)** | `EuroTRK-2.5.1-win-x64.vcvplugin`<br>`EuroTRK-2.5.1-lin-x64.vcvplugin` | 73 HP console, 48 Mono + 3 Poly 16-ch CV outs, 4 CV mod inputs, right-click manuals |
| **Windows PC Desktop** | `EuroTRK-PC-v2.5.1.exe` | Standalone `.exe` (~104 KB), zero dependencies, live font scaling, built-in `F10` manual |
| **Linux Desktop (X11/ALSA)** | `EuroTRK-Linux-v2.5.1` | Native X11/ALSA standalone (~80 KB), zero bloat, `--fullscreen` & `--embedded` |
| **Raspberry Pi (1–5 / Zero)** | `EuroTRK-Pi-armhf-v2.5.1`<br>`EuroTRK-Pi-arm64-v2.5.1` | Dedicated headless/touchscreen hardware kiosk mode (`./linux/install_pi_kiosk.sh`) |
| **M-VAVE FM-1 Hardware** | `EuroTRK-FM1-v2.5.1.bin` / `.fwsc` | Custom standalone firmware, 32 Flash slots, USB Mass Storage mode (`Boot + REC`) |

---

### Important: USB MIDI Host Wiring (Standalone FM-1 -> CM1A)
Both the **M-VAVE FM-1** and USB MIDI-to-CV modules (e.g., **Behringer CM1A**) are pure **USB Devices**. Two USB Devices **cannot** communicate over a passive USB cable. Connect them via:
1. **Computer (PC / Linux / VCV Rack 2):** Acts as USB MIDI Host automatically.
2. **Standalone USB MIDI Host Box:** CME H4MIDI WC / U6MIDI Pro, Kenton MIDI USB Host, DoreMIDI, or a Raspberry Pi running EuroTRK.
3. **Classic TRS / 5-Pin DIN MIDI:** Direct connection without a USB Host.

---

### 60-Second Quick Start
* **VCV Rack 2:** Patch `[T01 V/O]` -> VCO, `[T01 GT]` -> ADSR/VCA, `[T01 MOD]` -> VCF Cutoff. Press **PLAY** (right-click module for external MIDI Out & full EN/SWE manuals).
* **Windows & Linux:** Press **Alt+F1** (select MIDI Out), **Ctrl+P** (load demo preset), **Space** (Play), **F10** (in-app manual).
* **Documentation:** Full extended manuals for **VCV Rack 2**, **Desktop/Pi**, and **M-VAVE FM-1** (English & Swedish) are included in [`docs/`](docs/).

---

### License
Licensed under **GPL-3.0-only** (`LICENSE`).
