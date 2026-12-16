# EuroTRK v2.4.6 — 16-spårs Eurorack- & MIDI-tracker (FM-1 Hårdvara + Windows PC)

**EuroTRK** är ett komplett, dedikerat 16-spårs Eurorack USB-MIDI-trackersystem bestående av:
1. **EuroTRK FM-1** (`firmware/`) — Specialbyggd firmware som förvandlar **M-VAVE FM-1** till en fristående hårdvarutracker för Eurorack & MIDI.
2. **EuroTRK PC** (`pc/`) — En ultralätt (~156 KB) fristående Windows-tracker (`EuroTRK-PC-v2.4.6.exe`) utan externa beroenden, med `.MID`-import, live USB-MIDI In/Ut och 100 % filkompatibilitet (`.TRK`) med FM-1-hårdvaran.

## Huvudfunktioner (v2.4.6)
- **16 polymetriska spår:** Individuell spårlängd (`1–128` steg), MIDI-kanal (`1–16`), uppspelningsriktning (`FWD`, `REV`, `PING`, `RND`), skalor, polyfonisk Chord Engine (`MAJ`, `MIN`, `SUS4`, `7TH`, `OCT`) och Turing Machine-låsning (`0–100%`).
- **Detaljstyrning per steg:** Sannolikhet (`0–100%`), Ratchet (`1x–4x`), Elektron-villkor (`1/2`, `2/2`, `1/4`, `4/4`, `1ST`, `!1ST`, `FILL`, `!FILL`, `PRE`, `!PRE`), Velocity Accent, Gapless Tie (`===`), Glide (`CC 65`), Micro-timing Delay och `CC 74`.
- **Arrangemang & Live:** 32-stegs Order List / Pattern Chain (`P1` / `P2`), 8 Mute Scenes, RAM Slot A/B, Euklidisk rytmgenerator, Smart Arpeggiator, Auto-LFO, Octavize, Reverse, Invert, Transpose och Rotate.
- **PC-arbetsflöde (`EuroTRK-PC-v2.4.6.exe`):** 100 % tangentbordsstyrt gränssnitt (tryck `F10` i programmet för inbyggd skrollbar manual), `.MID`-till-`.TRK`-import, zoomvy (`Alt+Z`) och temaväxling (`Alt+B`).


## Unik funktion: `CVMOD` — 14-bitars analog CV-modulering via vanliga MIDI-to-CV-moduler (t.ex. Behringer CM1A)
Till skillnad från vanliga trackers som kräver dyra flerkanals-CV-moduler för att skicka LFO, envelope och accent till filtret har **EuroTRK det unika spårläget `CVMOD` (`CVMD`)** — som förvandlar vilken enkel MIDI-to-CV-omvandlare som helst (t.ex. **Behringer CM1A**, **Doepfer MCV4** eller **Kenton Pro-Solo**) till en **14-bitars steglös analog CV-modulator**:
- **Så fungerar det:** När ett spår ställs i läget `CVMD` (`Alt+Y` på PC / `Knob 3` på FM-1) håller EuroTRK en tyst referensnot (`C-3`) och översätter spårets **CC 74 / Auto-LFO (`Alt+L`)**, **Velocity Accents (`ACC!`)** och **AD-Envelope (`ENV`)** till högupplöst **14-bitars MIDI Pitch Bend (`0–16383`)**.
- **Tips för Behringer CM1A:** Ställ Pitch Bend-omfånget på **`±12 halvtoner`** i Behringer SynthTribe (eller kör CM1A i Duophonic Mode: Track 1 = Melodi på `CV1/TRIG1`, Track 2 i läge `CVMD` = steglös `-1V` till `+1V` Filter Cutoff / VCA CV på `CV2`).

## Bygga från källkod

### Linux Desktop (`EuroTRK-Linux-v2.4.6`, ~112 KB)
Ren X11 + Xft TrueType + ALSA MIDI-version med 100 % tangentbordsstyrning, `.TRK`-filkompatibilitet och exklusivt `CVMOD`-stöd:
```bash
sudo apt-get install -y libx11-dev libxft-dev libasound2-dev fonts-dejavu-core
./linux/build_linux.sh
./linux/EuroTRK-Linux-v2.4.6
```

- **Windows PC-binär (MinGW-w64):** Kör `./pc/test_pc.sh` för att bygga `pc/EuroTRK-PC-v2.4.6.exe` och köra motortesterna.
- **M-VAVE FM-1 Firmware:** Se `BUILDING.md` och kör `./build.sh` med JieLi `pi32v2`-verktygskedjan.

## Manualer & Licens
- Fullständiga hårdvarumanualer: `FM1-Eurorack_MANUAL_SWE.txt` (Svenska) och `FM1-Eurorack_MANUAL_EN.txt` (Engelska).
- Licensierad under **GNU GPL v3.0** (`LICENSE`).

> **Windows SmartScreen-notis:** Eftersom `EuroTRK-PC-v2.4.6.exe` är en fristående open source-fil utan kommersiellt kodsigneringscertifikat kan Windows SmartScreen visa en varning första gången. Klicka på **"Mer information" -> "Kör ändå"** (kontrollsumman kan verifieras mot `SHA256SUMS.txt`).

## Feedback, spår & community
Har du testat EuroTRK på din FM-1 eller Eurorack-rigg? Dela gärna dina `.TRK`-låtar, bilder på din setup, buggrapporter eller idéer under **GitHub Issues** eller **Discussions**!
