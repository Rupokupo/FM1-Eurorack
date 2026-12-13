# FM1-Eurorack (MIDI-Tracker v2.0)
> **Språk:** [English](README.md) | [Svenska](README.sv.md)  
**Status:** Public Beta – Testare sökes! (Verifierad i PC-emulator; redo för hårdvarutest – **ta alltid en backup av original-firmwaren innan du flashar!**)
> **Licens:** GNU GPL v3.0 (baserad på [andrixb/OPQuencer](https://github.com)).

> **Viktigt om USB-MIDI (Host vs. Device):** M-VAVE FM-1 agerar **USB-MIDI Device**. För att koppla den direkt till din Eurorack-rigg måste din MIDI-to-CV-modul ha **USB Host-stöd** (vilket t.ex. **Befaco MIDI Thing V2**, Expert Sleepers FH-2 och Hexinverter Mutant Brain har) – annars behövs en USB MIDI Host-box eller dator emellan.

> **Hårdvara & Nya Chip:** Bygger på OPQuencers säkra OTA-loader (`fm1_install.py`) som bevarar enhetens original-nyckel och fungerar säkert även på nyare FM-1-batcher (ta alltid backup på original-dumpen innan flash).

```text
================================================================================
  ███████╗███╗   ███╗ ██╗      ███████╗██╗   ██╗██████╗  ██████╗ 
  ██╔════╝████╗ ████║███║      ██╔════╝██║   ██║██╔══██╗██╔═══██╗
  █████╗  ██╔████╔██║╚██║█████╗█████╗  ██║   ██║██████╔╝██║   ██║
  ██╔══╝  ██║╚██╔╝██║ ██║╚════╝██╔══╝  ██║   ██║██╔══██╗██║   ██║
  ██║     ██║ ╚═╝ ██║ ██║      ███████╗╚██████╔╝██║  ██║╚██████╔╝
  ╚═╝     ╚═╝     ╚═╝ ╚═╝      ╚══════╝ ╚═════╝ ╚═╝  ╚═╝ ╚═════╝ 
            --- [ FM1-EURORACK // MIDI-TRACKER v2.0 ] ---
================================================================================
  RELEASE DATE : 2026-12-12             HARDWARE : M-VAVE FM-1 (AC791N / WL82)
  SYSTEM       : EURORACK / USB-MIDI    DISPLAY  : 240x240 HIGH-CONTRAST LCD
  INSPIRED BY  : XOR NerdSEQ            LICENSE  : GNU GPL v3.0 (FREE & OPEN)
================================================================================

[ 01 // VAD ÄR FM1-EURORACK? ]
--------------------------------------------------------------------------------
FM1-Eurorack förvandlar den lilla bärbara synten M-VAVE FM-1 till en renodlad,
100 % tyst och blixtsnabb MIDI-tracker byggd för modulärsyntar (Eurorack).
All intern ljudsyntes och USB-audio är bortplockad - all kraft går istället
till tight timing, polymetri, sannolikhet, ratchets, glide och udda klockor.

VIKTIGT OM KOPPLING (MIDI-TO-CV):
FM1-Eurorack skickar inga analoga spänningar direkt ur hörlursuttaget.
Istället skickar den ren Class Compliant USB-MIDI (toner, gate, triggers,
klocka och CC 65 Glide). För att styra din Eurorack-rigg behöver du därför en
USB-MIDI-to-CV-omvandlare med USB Host-stöd (FM-1 agerar USB-MIDI Device,
vilket fungerar direkt med t.ex. Befaco MIDI Thing V2, FH-2 eller Mutant Brain).


[ 02 // SKÄRMEN & IKONERNA (240x240 HÖGKONTRAST) ]
--------------------------------------------------------------------------------
Gränssnittet är byggt i neutral mörkgrått och kritvitt utan röd/grön-färger
för maximal läsbarhet i mörka studios och vid färgblindhet.

  +----------------------------------------+

  | [A] AAA001       135BPM PLAY           | <-- Topprad: RAM-slot, Namn, BPM
  | T01/04 NOTE CH01 L:016 /1 SW:60%       | <-- Spårinfo, Längd, Div, Swing
  | ROW  T01:NOT T02:TRG T03:CLK T04:CLK   | <-- 4 synliga spår (scrollar 1-16)
  | 001  C-4~    C-4     CLK/3   CLK/5     | <-- Rutnät (1..128 rader)
  | FX: P:75% R:X3 GLIDE~                  | <-- Statusrad / Exakt FX-info
  +----------------------------------------+

BOKSTÄVERNA EFTER TONEN (FX-MARKÖRER):
  C-4 = Ren not | C-4? = Probability | C-43 = Ratchet | C-4~ = Glide | C-4* = Multi-FX

[ 03 // KNAPPAR & RATTAR (NAVIGERING) ]
--------------------------------------------------------------------------------
  RATT 1: Flytta spår (1..16) | FX+Ratt1: Antal spår (1..16) | Menyer: Värde/Slot
  RATT 2: Bläddra rader (1..128) | FX+Ratt2: Hoppa 16 rader | Menyer: Välj rad
  RATT 3: Spårtyp (NOTE/TRIG/CLK) | FX+Ratt3: Clock Div (/1..32 inkl. /3,/5,/7)
  RATT 4: BPM (1 BPM/klick) | FX+Ratt4: Snabb-BPM (5 BPM/klick)

  16 Tangenter    : Mata in toner + live-preview
  OCT- / OCT+     : Oktav (-2..+4) | I menyer: Bläddra / Kör valt val
  FX + OCT-/OCT+  : Mönsterlängd -1 / +1 steg (1..128 för udda taktarter)
  SEQ / FX + SEQ  : SEQ = 11 Verktyg | FX + SEQ = Fil- & Load-meny (32 slots)
  SAVE / FX+SAVE  : SAVE = Växla SLOT A/B | FX + SAVE = Save As (ledig slot)
  PLAY / REC      : PLAY = Start/Stopp | 2x REC (< 450 ms) = FULL MIDI PANIC

[ 04 // FILSYSTEMET & FIL-MENYN (FX/SHIFT + SEQ) ]
--------------------------------------------------------------------------------
FM-1 lagrar upp till 32 låtar i 512 KB SPI Flash med 8.3-namn (AAA001.TRK).
Vid SAVE AS skannas Flash efter första lediga nummer utan överskrivning.
Håll inne REC vid uppstart för USB Mass Storage (döp om till t.ex. KITARO01.TRK).

  1. LOAD SONG FROM FLASH   : Laddar vald låt till aktiv RAM-slot (A/B).
  2. SAVE TO SELECTED SLOT  : Vanlig SAVE - sparar över vald Flash-plats.
  3. SAVE AS NEW (NO OVERWR): Sparar ny version (AAA001 -> AAA002 -> ...).
  4. SWITCH RAM SLOT A / B  : Växlar arbetsminne mellan SLOT A och SLOT B.
  5. COPY ACTIVE TRACK      : Kopierar markerat spår till urklipp.
  6. PASTE TRACK TO ACTIVE  : Klistrar in spåret (även mellan SLOT A och B).


[ 05 // ALLA 11 VERKTYGEN FÖRKLARADE (SEQ-MENYN) ]
--------------------------------------------------------------------------------
  1. TRANSPOSE   : Höj/sänk aktiva toner (-24..+24 ST, följer Scale Lock).
  2. ROTATE      : Skifta hela mönstret vänster/höger.
  3. EUCLIDEAN   : Fördela 1..16 slag jämnt över spårets längd.
  4. FILL        : Kopiera vald ton på var N:e steg (1..16).
  5. PROBABILITY : Sannolikhet 0..100 % på markerat steg (visar ?).
  6. SCALE LOCK  : CHROM, MAJOR, MINOR, PENTA, DORIAN, MIXOL, PHRYG.
  7. RATCHET     : Dela steg i 2..4 snabba sub-anslag (visar 2..4).
  8. SWING       : Global groove 50..75 % (50 % = AV/rak takt, >50 % = PÅ).
  9. ORDER       : REVERSE (baklänges) / INVERT (spegelvänd).
  10. UNDO       : Ångra senaste redigering (1-stegs RAM-snapshot).
  11. GLIDE      : Portamento ON/OFF per steg via MIDI CC 65 (visar ~).

[ 06 // STRÖMFÖRSÖRJNING & BATTERI-MODD (FÖR- & NACKDELAR) ]
--------------------------------------------------------------------------------
  BEHÅLLA BATTERIET (ORÖRD HÅRDVARA - REKOMMENDERAS):
  + Kan användas bärbart i soffan utan sladd & ingen risk för jordloopar.
  - USB-C-kabeln sticker ut en bit och batteriet toppladdas vid inkoppling.

  TA BORT BATTERIET & KÖRA EXTERN 5V EURORACK-MATNING:
  + Startar/stängs av med Eurorack-lådan & ingen risk för svällande LiPo.
  - Tappar bärbarheten & kräver en ren 5V-rail eller USB-power-modul i racket.

[ 06B // BYGGA & TESTKÖRA I PC-EMULATORN (SDL2) ]
--------------------------------------------------------------------------------
  gcc -O2 -Ifirmware/src tests/tracker_gui_emu.c firmware/src/tracker.c \
      firmware/src/tracker_ui.c $(sdl2-config --cflags --libs) \
      -o build/fm1_tracker_emu && ./build/fm1_tracker_emu

[ 06C // CHECKLISTA FÖR HÅRDVARUTEST (PUBLIC BETA) ]
--------------------------------------------------------------------------------
Ta alltid backup av original-firmwaren först och rapportera gärna under GitHub Issues:
  1. BOOT & SKÄRM    : 240x240-rutnätet visas skarpt; alla 4 rattar & knappar svarar.
  2. USB-MIDI UT     : Toner, gate, udda klockdelare, ratchets & CC 65 glide fungerar.
  3. SPI FLASH SPARA : Testa SAVE, SAVE VARIANT (AAA002) & SAVE AS NEW (AAB001) + 2x OCT+, starta om & ladda.
  4. MASS STORAGE    : Håll inne REC vid uppstart -> 512 KB USB-enhet dyker upp med .TRK-filer.
  5. MIDI PANIC      : Dubbeltryck REC (< 450 ms) stänger av alla toner.

[ 07 // CREDITS & LICENS (GNU GPL v3.0) ]
--------------------------------------------------------------------------------
  * Leo Kuroshita (@kurogedelic / Felucca) : Open-source HAL, display & USB-stack för M-VAVE FM-1.
  * JieLi AC791N / PI32V2 Community : Verktygskedja & flash-dokumentation.
  * Urban : Projektledare, Eurorack-arbetsflöde, NerdSEQ-idéer & testning.
  * AI-kodassistent (Google) : Arkitektur, C-implementation & testsviter.

  LICENS: GNU General Public License v3.0 (fri & öppen källkod).
================================================================================
  EOF // FM1-EURORACK // HAPPY PATCHING!
================================================================================

```
