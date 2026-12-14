================================================================================
  FM1-EURORACK v2.41 BETA // COMPLETE EURORACK USB-MIDI TRACKER MANUAL (ENGLISH)
================================================================================
  Firmware: fm1_eurorack_tracker2.41-beta.fwsc  |  License: GNU GPL v3.0
  Built on Leo Kuroshita (@kurogedelic / Felucca) & JieLi/PI32V2 Community
================================================================================

[ 01 // OVERVIEW & HARDWARE CONNECTION ]
FM1-Eurorack turns the M-VAVE FM-1 into a 100% silent, dedicated 16-track
Eurorack USB-MIDI tracker. The M-VAVE FM-1 acts as a USB-MIDI Device; connect
it to a USB Host-capable MIDI-to-CV module (Befaco MIDI Thing V2, Expert
Sleepers FH-2, Hexinverter Mutant Brain) or via a USB MIDI Host box.
Always back up your factory FM-1 dump before flashing (tools/fm1_install.py).

[ 02 // TRACK TYPES & CLOCK SYNC ]
- NOTE : Full pitch + gate + tie (===) + glide (CC 65) + selectable CC lane.
- TRIG : Fixed drum/trigger note per track (default C-4; hold FX + Knob 3
         to choose any MIDI note C-1..G-9).
- CLK  : Master/polymetric clock pulses. Hold FX + Knob 3 to step through
         dividers & multipliers: /32..1 and x2, x3, x4, x8.
- EXT  : External MIDI Clock Sync. Automatically locks BPM & transport to
         incoming USB-MIDI Clock (0xF8 / 0xFA / 0xFC) and returns to INT.

[ 03 // CONTROLS & LIVE PERFORMANCE ]
- KNOB 1 / FX+K1   : Select Track (1..16) / Set Active Tracks (1..16)
- KNOB 2 / FX+K2   : Scroll Row (1..128)  / Jump 16 Rows
- KNOB 3 / FX+K3   : Track Type (NOTE/TRIG/CLK) / Div-Mult or TRIG Note
- KNOB 4 / FX+K4   : Tempo BPM (40..240)  / Fast BPM (+/- 5)
- KEYS 1-16        : Enter note + live MIDI preview (double-tap key to clear)
- OCT- + OCT+      : Hold OCT- and press OCT+ to insert gapless Tie (===)
- FX + KEYS 1-16   : Instant Track Mute / Unmute in real time ([MUT])
- PLAY / FX+PLAY   : Start-Stop / Hold FX+PLAY for Momentary Live Fill
- 2x REC (<450ms)  : Full 16-channel MIDI Panic (All Notes Off + CC 65=0)
- OCT- / OCT+      : Octave (-2..+4) | FX+OCT-/+: Pattern Length (1..128)
- SAVE / FX+SAVE   : Toggle RAM Slot A/B | FX+SAVE (+2x OCT+): Save Variant

[ 04 // ALL 32 SEQ TOOLS (PRESS SEQ) ]
1. TRANSPOSE (-24..+24 ST)   2. ROTATE (Left/Right)     3. EUCLIDEAN (1..16)
4. FILL (Every 1..16)        5. PROBABILITY (0..100%, ?) 6. SCALE LOCK (7 scales)
7. RATCHET (X1..X4, 2..4)    8. SWING (50..75%)          9. ORDER (Rev/Inv)
10. UNDO (1-step snapshot)  11. GLIDE (CC 65, ~)        12. GATE LEN (25..100%)
13. HUMANIZE (0..100%)      14. CC MOD (CC 1..119 K3)   15. ARP (Root+4 dirs K3)
16. ORDER LIST (32-step arr) 17. CLEAR (Track/Pattern)   18. DELAY (0..5/6 tick)
19. RAND/OCT (Oct+-12/Mel)  20. AUTO LFO (Tri/Rmp/Rnd)  21. PROG CHG (PC 0..127)
22. TRIG COND (1/2..4/4)    23. ACCENT (Norm/Soft/Acc/Mute)

[ 05 // ORDER LIST EDITOR & FILE SYSTEM (PRESS FX + SEQ) ]
- ORDER LIST (SEQ -> 16): Edit up to 32 steps (K1: P1/P2, K2: Row, K3: x1..16,
  K4: Chain Len 0..32). Top bar displays P1->P2 queue or C01/32 progress.
- 32 song slots in 512 KB SPI Flash (12,630 B per song). Confirm saves with
  2x OCT+ (any other button/knob cancels). Hold REC on boot for USB Drive mode.
1. LOAD SLOT   2. SAVE OVERWRITE   3. SAVE VARIANT (AAA002)   4. SAVE NEW (AAB001)
5. RAM A/B     6-7. COPY/PASTE TRK 8-9. COPY/PASTE PAT        10. QUEUE P1/P2
11. BUILT-IN MANUAL (6-page on-screen cheat sheet; 120s auto screen dimmer)
================================================================================
