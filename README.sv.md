# EuroTRK v2.5 — 16-spårs Eurorack- & MIDI-tracker (FM-1 Hårdvara + Windows PC)

**EuroTRK** är ett komplett, dedikerat 16-spårs Eurorack USB-MIDI-trackersystem bestående av:
1. **EuroTRK FM-1** (`firmware/`) — Specialbyggd firmware som förvandlar **M-VAVE FM-1** till en fristående hårdvarutracker för Eurorack & MIDI.
2. **EuroTRK PC** (`pc/`) — En ultralätt (~156 KB) fristående Windows-tracker (`EuroTRK-PC-v2.5.exe`) utan externa beroenden, med `.MID`-import, live USB-MIDI In/Ut och 100 % filkompatibilitet (`.TRK`) med FM-1-hårdvaran.

## Huvudfunktioner (v2.5)
- **16 polymetriska spår:** Individuell spårlängd (`1–128` steg), MIDI-kanal (`1–16`), uppspelningsriktning (`FWD`, `REV`, `PING`, `RND`), skalor, polyfonisk Chord Engine (`MAJ`, `MIN`, `SUS4`, `7TH`, `OCT`) och Turing Machine-låsning (`0–100%`).
- **Detaljstyrning per steg:** Sannolikhet (`0–100%`), Ratchet (`1x–4x`), Elektron-villkor (`1/2`, `2/2`, `1/4`, `4/4`, `1ST`, `!1ST`, `FILL`, `!FILL`, `PRE`, `!PRE`), Velocity Accent, Gapless Tie (`===`), Glide (`CC 65`), Micro-timing Delay och `CC 74`.
- **Arrangemang & Live:** 32-stegs Order List / Pattern Chain (`P1` / `P2`), 8 Mute Scenes, RAM Slot A/B, Euklidisk rytmgenerator, Smart Arpeggiator, Auto-LFO, Octavize, Reverse, Invert, Transpose och Rotate.
- **PC-arbetsflöde (`EuroTRK-PC-v2.5.exe`):** 100 % tangentbordsstyrt gränssnitt (tryck `F10` i programmet för inbyggd skrollbar manual), `.MID`-till-`.TRK`-import, zoomvy (`Alt+Z`) och temaväxling (`Alt+B`).

## Bygga från källkod
- **Windows PC-binär (MinGW-w64):** Kör `./pc/test_pc.sh` för att bygga `pc/EuroTRK-PC-v2.5.exe` och köra motortesterna.
- **M-VAVE FM-1 Firmware:** Se `BUILDING.md` och kör `./build.sh` med JieLi `pi32v2`-verktygskedjan.

## Manualer & Licens
- Fullständiga hårdvarumanualer: `FM1-Eurorack_MANUAL_SWE.txt` (Svenska) och `FM1-Eurorack_MANUAL_EN.txt` (Engelska).
- Licensierad under **GNU GPL v3.0** (`LICENSE`).
