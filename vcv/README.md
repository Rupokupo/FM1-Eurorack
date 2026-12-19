# EuroTRK-16 for VCV Rack 2 (v2.4.8)

**16-Track Eurorack & MIDI Tracker Module** powered by the exact same pure-C engine (`firmware/src/tracker.c`) as M-VAVE FM-1, Windows, Linux & Raspberry Pi.

## Inputs, Outputs & Controls
- **PLAY / STOP / PAT (P1/P2):** Transport & bar-synced pattern queue.
- **GROOVE:** Cycles Velocity Groove Curves (`4/4 Off-Beat`, `3/4 Waltz`, `Triangle LFO`, `Polyrhythm 5`).
- **BPM (40–240):** Internal master tempo (automatically bypassed when **CLK IN** is patched).
- **CV-POL:** Switches 14-bit CVMOD polarity (`Bipolar -5..+5V`, `Unipolar 0..+5V`, `Invert / Ducking`).
- **PRESET:** Cycles built-in Genre Presets (`Techno`, `Amen Break`, `IDM`, `Bassline`).
- **CLK IN / RST IN:** External 24 PPQN clock sync & bar/song reset.
- **V/OCT 16 (Polyphonic 16 ch):** `1V/Oct` pitch output for all 16 tracker channels (`C4 = 0.0V`).
- **GATE 16 (Polyphonic 16 ch):** `+10V` gate/trigger/ratchet output for all 16 tracker channels.
- **CVMOD 16 (Polyphonic 16 ch):** Smooth 14-bit analog CV modulation (`CC74`, Accents, AD Envelope, Auto-LFO & Ducking).
