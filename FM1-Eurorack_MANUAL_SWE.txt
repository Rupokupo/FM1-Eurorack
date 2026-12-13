================================================================================
  FM1-EURORACK v2.2 // KOMPLETT EURORACK USB-MIDI TRACKER-MANUAL (SVENSKA)
================================================================================
  Firmware: fm1_eurorack_tracker_v2_2.fwsc  |  Licens: GNU GPL v3.0
  Byggd på Leo Kuroshita (@kurogedelic / Felucca) & JieLi/PI32V2 Community
================================================================================

[ 01 // ÖVERSIKT & HÅRDVARUKOPPLING ]
FM1-Eurorack förvandlar M-VAVE FM-1 till en 100 % tyst, dedikerad 16-spårs
USB-MIDI-tracker för Eurorack. M-VAVE FM-1 fungerar som en USB-MIDI Device;
koppla den till en MIDI-to-CV-modul med USB Host-läge (Befaco MIDI Thing V2,
Expert Sleepers FH-2, Hexinverter Mutant Brain) eller via en USB MIDI Host-box.
Gör alltid backup av din original-dump innan du flashar (tools/fm1_install.py).

[ 02 // SPÅRTYPER & KLOCKSYNK ]
- NOTE : Full pitch + gate + glide (CC 65) + CC 74 filter/modulations-lane.
- TRIG : Fast trum-/triggernot per spår (standard C-4; håll FX + Ratt 3 för
         att välja valfri MIDI-not C-1..G-9).
- CLK  : Klockpulser. Håll FX + Ratt 3 för att stega genom delare och
         multipliers: /32..1 samt x2, x3, x4, x8.
- EXT  : Extern MIDI-klocksynk. Låser automatiskt BPM & start/stopp mot
         inkommande USB-MIDI Clock (0xF8 / 0xFA / 0xFC) och återgår till INT.

[ 03 // KONTROLLER & LIVE-PERFORMANCE ]
- RATT 1 / FX+R1   : Välj spår (1..16) / Antal aktiva spår (1..16)
- RATT 2 / FX+R2   : Bläddra rad (1..128) / Hoppa 16 rader
- RATT 3 / FX+R3   : Spårtyp (NOTE/TRIG/CLK) / Div-Mult eller TRIG-not
- RATT 4 / FX+R4   : Tempo BPM (40..240) / Snabb BPM (+/- 5)
- TANGENT 1-16     : Lägg in not + live-förhandslyssning via MIDI
- FX + TANGENT 1-16: Direkt Track Mute / Unmute i realtid ([MUT])
- PLAY / FX+PLAY   : Start-Stopp / Håll FX+PLAY för Momentary Live Fill
- 2x REC (<450ms)  : Full 16-kanals MIDI Panic (All Notes Off + CC 65=0)
- OCT- / OCT+      : Oktav (-2..+4) | FX+OCT-/+: Mönsterlängd (1..128)
- SAVE / FX+SAVE   : Växla RAM Slot A/B | FX+SAVE (+2x OCT+): Spara Variant

[ 04 // ALLA 16 SEQ-VERKTYG (TRYCK SEQ) ]
1. TRANSPOSE (-24..+24 ST)   2. ROTATE (Vänster/Höger)    3. EUCLIDEAN (1..16)
4. FILL (Var 1..16:e steg)   5. PROBABILITY (0..100%, ?)  6. SCALE LOCK (7 skalor)
7. RATCHET (X1..X4, 2..4)    8. SWING (50..75%)           9. ORDER (Rev/Inv)
10. UNDO (1-stegs ångra)    11. GLIDE (CC 65, ~)         12. GATE LEN (25..100%)
13. HUMANIZE (0..100%)      14. CC74 MOD (Nivå 0..3, ^)  15. ARP CHORD (5 typer)
16. SONG CHAIN (Av / P1->P2 / 2xP1->P2)

[ 05 // FILSYSTEM & INBYGGD MANUAL (TRYCK FX + SEQ) ]
32 låtplatser i 512 KB SPI Flash (12 630 B per låt). Bekräfta sparning med
2x OCT+ (övriga knappar/rattar avbryter). Håll REC vid start för USB-disk.
1. LOAD SLOT   2. SAVE OVERWRITE   3. SAVE VARIANT (AAA002)   4. SAVE NEW (AAB001)
5. RAM A/B     6-7. COPY/PASTE TRK 8-9. COPY/PASTE PAT        10. QUEUE P1/P2
11. BUILT-IN MANUAL (6-sidors inbyggd handbok på skärmen; 120s auto-dimmer)
================================================================================
