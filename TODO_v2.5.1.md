# EuroTRK v2.5.1 — Roadmap & TODO

- [ ] **0. FM-1 SRAM # EuroTRK v2.5.1 — Roadmap & TODO Flash Memory Hunt:** Mät och krymp `.data` + `.bss` och stackanvändningen i `firmware/` så att FM-1 har maximal RAM-marginal som live- och backupspelare.

- [ ] **1. Dead Code Cleanup:** Städa bort oanvänd/gammal kod, gamla UI-rester och kompilatorvarningar i `firmware/`, `vcv/`, `pc/` och `linux/`.
- [ ] **2. VCV Factory Presets (`vcv/presets/EuroTRK16/`):** Skapa 3 färdiga startpatchar (*Acid 303 & Turing*, *Marinelli Rhythm Split*, *16-Track Polymetric Ambient*).
- [ ] **3. VCV Console & LCD Indicators:** Fyll de 3 sista `2.5`-knapparna (*Pitch Follow*, *Rhythm Presets*, *Pattern Reload*) och visa aktiva `ARP 0xy` / `CV CURV` / `TRK GRV`-lägen i LCD-headern.
- [ ] **4. PC, Linux & FM-1 Hardware Parity:** Lägg till menyer och kortkommandon för `ARP 0xy`, `CV CURV` och `TRK GRV` i desktop- och FM-1-gränssnitten.
- [ ] **5. Deep Automated Test Suite (`tests/test_suite.c`):** 24h turné-stresstest (100M ticks + stuck-note check), `.TRK`/`.MID`-fuzzing (10 000 trasiga filer), GCC `ASan+UBSan` minneskontroll och binär `golden.trk` kompatibilitet.
- [ ] **6. Split SynthHord-12 & EuroDrums-80:** Bryt ut synt- och trummodulerna till ett eget separat VCV Rack 2-pluginrepo.
- [ ] **7. Release & Manuals Discipline:** Uppdatera alltid de 4 manualerna i `docs/` (`EN/SWE` för FM-1 & Desktop) vid varje release och bifoga dem tillsammans med binärerna (ARM byggs endast vid behov).

## Final Feature-Complete Milestone (v2.6.0 — 51/51 Functions, Feature Freeze)
- [ ] **#48 VCV CV Modulation Inputs (`CV IN 1–4`):** Extern CV-modulering av Turing Lock, Probability, Transpose och Pattern Select i VCV Rack 2.
- [ ] **#49 Order List Mute Scenes (`S1–S8` per Chain Step):** Koppla valfri Mute Scene till varje rad i Song Order List för automatiska arrangemang.
- [ ] **#50 Polyphonic Round-Robin Voice Allocation:** Fördela polyfoni och ackord över 2–4 analoga Eurorack-spår.
- [ ] **#51 Built-in Demo Songs & VCV Factory Presets:** Färdiga `.TRK`-låtar och VCV-patchar som demonstrerar hela ekosystemet.

## Final Feature-Complete Milestone (v2.6.0 — 51/51 Functions, Feature Freeze)
- [ ] **#48 VCV CV Modulation Inputs (`CV IN 1–4`):** Extern CV-modulering av Turing Lock, Probability, Transpose och Pattern Select i VCV Rack 2.
- [ ] **#49 Order List Mute Scenes (`S1–S8` per Chain Step):** Koppla valfri Mute Scene till varje rad i Song Order List för automatiska arrangemang.
- [ ] **#50 Polyphonic Round-Robin Voice Allocation:** Fördela polyfoni och ackord över 2–4 analoga Eurorack-spår.
- [ ] **#51 Built-in Demo Songs & VCV Factory Presets:** Färdiga `.TRK`-låtar och VCV-patchar som demonstrerar hela ekosystemet.
