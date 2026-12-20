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

## Creative Eurorack & VCV Patch Recipes


================================================================================
  CREATIVE EURORACK & VCV PATCH RECIPES (UNIQUE EUROTRK TECHNIQUES)
================================================================================
1. THE MARINELLI RHYTHM SPLIT (Separate Pitch & Filter Rhythm)
   - Track 1 (Pitch): Patch T01 V/O -> VCO 1V/Oct. Program slow bass notes or
     chords using '-' (Tie ===) across steps.
   - Track 2 (Rhythm & Filter): Patch T02 GT -> ADSR Gate -> VCA, and T02 MOD
     -> Filter Cutoff CV. Apply Velocity Groove (Alt+J / GROOVE) or Euclidean
     rhythms (Alt+E) on Track 2. Track 2 now chops and sculpts the rhythm of
     Track 1's pitches in real time!

2. 14-BIT CVMOD ANALOG SCULPTOR (Zero-Stepping Filter & Wavefolder CV)
   - Set any track to CVMD mode (Alt+T / FM-1 Knob 3) and select Unipolar
     (0..+5V) or Invert/Ducking polarity (Alt+F8 / CV-POL).
   - Run Auto-LFO (Alt+L) and patch MOD / Pitch-Bend CV into VCF Cutoff or a
     Wavefolder for ultra-smooth 14-bit analog modulation.

3. POLYMETRIC TURING + RATCHET CHAOS
   - Run Track 1 at 16 steps (1x clock) and Track 2 at 7 or 11 steps with
     Turing Lock (50-80%), step Probability, and Ratchets for evolving patterns.
