# EuroTRK v2.5.1 — Roadmap & TODO

- [ ] **1. Dead Code Cleanup:** Städa bort oanvänd/gammal kod, gamla UI-rester och kompilatorvarningar i `firmware/`, `vcv/`, `pc/` och `linux/`.
- [ ] **2. VCV Factory Presets (`vcv/presets/EuroTRK16/`):** Skapa 3 färdiga startpatchar (*Acid 303 & Turing*, *Marinelli Rhythm Split*, *16-Track Polymetric Ambient*).
- [ ] **3. VCV Console & LCD Indicators:** Fyll de 3 sista `2.5`-knapparna (*Pitch Follow*, *Rhythm Presets*, *Pattern Reload*) och visa aktiva `ARP 0xy` / `CV CURV` / `TRK GRV`-lägen i LCD-headern.
- [ ] **4. PC, Linux & FM-1 Hardware Parity:** Lägg till menyer och kortkommandon för `ARP 0xy`, `CV CURV` och `TRK GRV` i desktop- och FM-1-gränssnitten.
- [ ] **5. Automated Test Suite (`tests/test_v25.c`):** Lägg till automatiska enhetstester för alla 47+ funktioner i `tests/`.
- [ ] **6. Split SynthHord-12 & EuroDrums-80:** Bryt ut synt- och trummodulerna till ett eget separat VCV Rack 2-pluginrepo.
- [ ] **7. Release & Manuals Discipline:** Uppdatera alltid de 4 manualerna i `docs/` (`EN/SWE` för FM-1 & Desktop) vid varje release och bifoga dem tillsammans med binärerna (ARM byggs endast vid behov).
