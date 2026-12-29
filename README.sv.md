# EUROTRK v2.5.2

**16-Spårs Deterministisk Eurorack- & MIDI-Tracker / Sequencer | 64 Patterns (8 192 Steg) | 6 Plattformar**

> **[Ladda ner senaste release (v2.5.2)](https://github.com)** • **[Kompletta manualer (`docs/`)](docs/)** • **[English README](README.md)**

EUROTRK är en **100 % ljudlös, deterministisk MIDI- och Eurorack-sequencer** (inspirerad av Cirklon, NerdSEQ och FastTracker II) driven av en gemensam C-motor (`firmware/src/tracker.c`) med binärkompatibla `.TRK4` streaming RLE-låtfiler över **6 hårdvaru- och mjukvaruplattformar**.

---

### Varför använda en tracker för Eurorack & MIDI?
Till skillnad från en traditionell Piano Roll i en DAW där automation, sannolikhet och timing göms i separata spår, samlar en tracker **ton, anslag (1–127), sannolikhet, ratchets, stegvillkor, micro-timing och CC/CV-modulering på en enda rad per steg**:
- **Ljudlös determinism:** Ingen intern ljudmotor eller sampler-mixer = noll ljud-lagg och bergfast MIDI- och CV-klocksynk.
- **14-bitars CVMOD (16 384 steg):** Omvandlar Auto-LFO:er, stegmodulering, accenter och AD-envelopes till 14-bitars Pitch Bend + VCV CV — vilket förvandlar enkla pitch-only MIDI-to-CV-moduler (t.ex. Behringer CM1A eller Doepfer MCV4) till stegfria analoga modulationskällor.
- **Marinelli Rhythm Split:** Separera tonhöjd (noter/ackord) på Spår 1 och filter-/VCA-rytm (CVMOD + Euclidean/Groove) på Spår 2 för omedelbar polyrytmisk rörelse.
- **Hybridstudiokraft:** Styr 2–4 Eurorack-röster via MIDI-to-CV samtidigt som du sekvenserar upp till 12–14 hårdvarusyntar, trummaskiner eller DAW-instrument över MIDI-kanal 1–16.

---

### Plattformar som stöds (100 % `.TRK4`-filkompatibla)

| Plattform | Binär / Paket | Höjdpunkter |
| :--- | :--- | :--- |
| **M-VAVE FM-1 Hårdvara** | `EuroTRK-FM1-v2.5.2.bin` / `.fwsc` | Fristående firmware, 47 SEQ-verktyg, 32 Flash-låtplatser, USB Mass Storage (`Boot + REC`) |
| **VCV Rack 2 (Win & Linux)** | `EuroTRK-2.5.2-win-x64.vcvplugin` | `EuroTRK16` (73 HP, 48 Mono + Poly CV) + `EuroTRKExp` (12 HP Expander) |
| **Windows PC Desktop** | `EuroTRK-PC-v2.5.2.exe` | Fristående `.exe` utan beroenden (~107 KB) + inbyggd `F10`-manual |
| **Linux Desktop (X11/ALSA)** | `EuroTRK-Linux-v2.5.2` | Native X11/ALSA-binär (~83 KB) med `--fullscreen` & `--embedded` kioskläge |
| **Raspberry Pi (1–5 / Zero)** | `EuroTRK-Pi-armhf` / `arm64-v2.5.2` | Förkompilerade 32/64-bitars ARM-binärer + 1-minuts autostart-kiosk (`install_pi_kiosk.sh`) |
| **Anbernic Handheld** | `EuroTRK-Handheld-v2.5.2-PortMaster.zip` | RG35XX H / RG40XX H 640x480 SDL2 + ALSA USB-MIDI Host (`handheld/`) |

---

### Nyckelfunktioner i v2.5.2 (60/60 verifierade)
- **64 Patterns (8 192 steg) & 64-stegs Order List** med förlustfri `.TRK4` streaming RLE-komprimering.
- **4x4 Live Performance-vy** (`FM-1 LIVE PERF`, `Desktop/VCV F9`, `Handheld [2:PERF]`) för snabb track-muting, pattern-byte, scen-slumpning och macro-svep.
- **Booleska Logic Tracks (`AND` / `OR` / `XOR` / `NOT`)** som skapar rytmiska triggers och gates utifrån kombinationer av andra spår.
- **Scale-Aware Turing Mutation** (`+/-1` eller `+/-2` skalsteg låsta inom 7 musikaliska skalor) + **Euclidean, Smart Arp, Auto-LFO, Chord Engine & Round-Robin röstfördelning**.
- **4-kanals Macro-ratt** (`CC74 Cutoff`, `CC71 Reso`, `CC73 Attack`, `CC72 Decay`), **Live Scene Randomizer** och **Mute Scenes Morphing** (`2 spår/takt`-övergång mellan `S1–S8`).
- **Riktig anslagskänslighet per steg (1–127)** med MIDI-In Step Record & **Channel Aftertouch (`0xD0`)**.

---

### Dokumentation (`docs/`)
Kompletta manualer på engelska och svenska för samtliga plattformar finns i mappen [`docs/`](docs/):
- **Desktop (Windows / Linux / Pi):** `EuroTRK-Desktop-v2.5.2-Manual-SWE.txt` / `EN.txt`
- **M-VAVE FM-1 Hårdvara:** `EuroTRK-FM1-v2.5.2-Manual-SWE.txt` / `EN.txt`
- **VCV Rack 2 (`EuroTRK16` + `EuroTRKExp`):** `EuroTRK-VCV-v2.5.2-Manual-SWE.txt` / `EN.txt`
- **Anbernic Handheld:** `EuroTRK-Handheld-v2.5.2-Manual-SWE.txt` / `EN.txt`
- **Komplett utökad manual:** `EuroTRK-v2.5.2-Extended-Manual-SWE.txt` / `EN.txt`
