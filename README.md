# FM1-Eurorack (MIDI-Tracker v2.0)
> **Language:** [English](README.md) | [Svenska](README.sv.md)  
> **Status:** Public Beta – Testers Wanted! (Verified in PC emulator; hardware testing open – **always back up your stock FM-1 dump before flashing!**)  
> **License:** GNU GPL v3.0 (based on [andrixb/OPQuencer](https://github.com)).

> **USB-MIDI Host vs. Device:** The M-VAVE FM-1 acts as a **USB-MIDI Device**. To connect it directly to Eurorack, your MIDI-to-CV module must support **USB Host mode** (such as **Befaco MIDI Thing V2**, Expert Sleepers FH-2, or Hexinverter Mutant Brain) – otherwise place a USB MIDI Host box or computer in between.

> **Hardware & Newer Chips:** Built on OPQuencer's safe OTA loader (`fm1_install.py`), preserving the device key and working safely on newer FM-1 batches (always back up your factory dump first).

```text
[ 01 // WHAT IS FM1-EURORACK? ]
Transforms the M-VAVE FM-1 into a 100% silent, standalone Eurorack USB-MIDI tracker.
All internal audio engines and USB audio are stripped out for tight MIDI timing,
polymeters, probability, ratchets, CC 65 glide, and odd clock dividers.

[ 02 // SCREEN & FX MARKERS (240x240 HIGH-CONTRAST) ]
Neutral dark-gray/white palette (colorblind-friendly):
  C-4 = Clean note | C-4? = Probability | C-43 = Ratchet | C-4~ = Glide | C-4* = Multi-FX

[ 03 // CONTROLS & NAVIGATION ]
  KNOB 1: Move track (1..16) | FX+Knob1: Active tracks (1..16) | Menus: Value/Slot
  KNOB 2: Scroll rows (1..128) | FX+Knob2: Jump 16 rows | Menus: Select item
  KNOB 3: Track type (NOTE/TRIG/CLK) | FX+Knob3: Clock Div (/1..32 incl. /3,/5,/7)
  KNOB 4: BPM (1 BPM/step) | FX+Knob4: Fast BPM (5 BPM/step)

  16 Keys         : Enter notes + live preview
  OCT- / OCT+     : Octave (-2..+4) | In menus: Browse / Execute item
  FX + OCT-/OCT+  : Pattern length -1 / +1 step (1..128 for odd polymeters)
  SEQ / FX + SEQ  : SEQ = 11 Tools | FX + SEQ = File & Load menu (32 slots)
  SAVE / FX+SAVE  : SAVE = Toggle RAM SLOT A/B | FX + SAVE = Save As (free slot)
  PLAY / REC      : PLAY = Start/Stop | 2x REC (< 450 ms) = FULL MIDI PANIC

[ 04 // FILE SYSTEM & LOAD MENU (FX/SHIFT + SEQ) ]
Stores up to 32 songs in 512 KB SPI Flash using 8.3 names (AAA001.TRK).
SAVE AS auto-scans Flash for the first free slot without overwriting.
Hold REC on boot for USB Mass Storage (rename to e.g. KITARO01.TRK).
  1. LOAD SONG FROM FLASH   | 2. SAVE TO SELECTED SLOT | 3. SAVE AS NEW (NO OVERWR)
  4. SWITCH RAM SLOT A / B  | 5. COPY ACTIVE TRACK     | 6. PASTE TRACK TO ACTIVE

[ 05 // ALL 11 EDITING TOOLS (SEQ MENU) ]
  1. TRANSPOSE (-24..+24 ST) | 2. ROTATE (Left/Right) | 3. EUCLIDEAN (1..16)
  4. FILL (Every 1..16) | 5. PROBABILITY (0..100%, ?) | 6. SCALE LOCK (7 scales)
  7. RATCHET (X1..X4, 2..4) | 8. SWING (50..75%, 50%=OFF) | 9. ORDER (Rev/Inv)
  10. UNDO (1-step RAM snapshot) | 11. GLIDE (Portamento ON/OFF via MIDI CC 65, ~)

[ 06 // POWER & PC EMULATOR ]
  * Battery: Keep stock LiPo for couch use, or remove for pure 5V rack power.
  * Emulator: gcc -O2 -Ifirmware/src tests/tracker_gui_emu.c firmware/src/tracker.c firmware/src/tracker_ui.c \$(sdl2-config --cflags --libs) -o build/fm1_tracker_emu

[ 06B // HARDWARE TEST CHECKLIST (PUBLIC BETA) ]
Please back up your stock FM-1 dump before flashing, then report results in GitHub Issues:
  1. BOOT & UI       : 240x240 grid renders cleanly; all 4 knobs & buttons respond.
  2. USB-MIDI OUT    : Notes, gates, odd clock dividers, ratchets & CC 65 glide work.
  3. SPI FLASH SAVE  : Test SAVE, SAVE VARIANT (AAA002) & SAVE AS NEW (AAB001) + 2x OCT+, reboot & reload.
  4. MASS STORAGE    : Hold REC on boot -> 512 KB USB drive appears with .TRK files.
  5. MIDI PANIC      : Double-tap REC (< 450 ms) sends all notes off.

[ 07 // CREDITS & LICENSE (GNU GPL v3.0) ]
  * Leo Kuroshita (@kurogedelic / Felucca) | JieLi/PI32V2 Community | Urban | Google AI | GNU GPL v3.0
```
