# EuroTRK — 16-Track Eurorack Tracker Sequencer for VCV Rack 2

**EuroTRK (`66 HP`)** is a hardware-inspired 16-track vertical tracker sequencer for **VCV Rack 2** by **Rupokupo**, powered by the exact same real-time C engine (`tracker.c`) and byte-for-byte compatible `.TRK` song format as the **M-VAVE FM-1** hardware firmware and **EuroTRK Desktop (Windows / Linux / Raspberry Pi)**.

## Key Features
- **8-Channel Wide High-Contrast Tracker Display (`T01–T08` / `T09–T16`):** Crisp 80s painted steel-panel aesthetic with live playhead, step probability, ties (`===`), trigger conditions, and inline `CLK` / `CVMOD (000–127)` / `TRG` grid indicators.
- **35 Dedicated Hardware Tactile Buttons + BPM Trimpot:** Zero keyboard-shortcut conflicts with VCV Rack 2 — direct physical controls for `PLAY`, `STOP`, `REC`, `PAT`, `SLOT A/B`, `GROOVE`, `CLK DIV` (`8x..2x`, `/1../32`), `DIR`, `OCT -/+`, `RATCHET` (`1x–4x`), `COND`, `MUTE`, `SOLO`, `GEN` (Euclidean / Smart Arp / Auto-LFO), `LEN`, `COPY`, `PASTE`, `UNDO`, `TIE ===`, `PROB`, `TRSP +/-`, `SCALE`, `BANK`, `ORDER`, `CLEAR`, `TRK TYP` (`NOTE / TRIG / CLK / CVMOD`), `BPM`, `CV-POL`, `PRESET`, `SLIDE`, `SAVE`, `LOAD`, `MANUAL`, and `THEME`.
- **Full Polyphonic & 48 Individual Mono Outputs:**
  - `POLY V/O`, `POLY GT`, and 14-bit `POLY CV` (16 channels each) + `CLK OUT`.
  - **48 dedicated mono outputs** (`T01–T16` × `V/O`, `GT`, `MOD`) for instant 1-to-1 patching into external VCOs, drum modules, VCAs, and filters.
- **100 % `.TRK` Song Compatibility & Patch Persistence:** Saves and loads `BANK01.TRK`–`BANK16.TRK` directly in your VCV user folder and embeds full song state (`Slot A` + `Slot B`) inside `.vcv` patches.
