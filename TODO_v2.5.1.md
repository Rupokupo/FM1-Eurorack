# EUROTRK v2.5.1 "The Fat Lady" — Status & Next Steps TODO
**Last Updated:** 2026-12-25

---

## Completed in v2.5.1
- [x] **6 Extended Manuals (SWE & EN):** Created dedicated manuals for VCV Rack 2, Desktop/Pi, and M-VAVE FM-1 in `docs/` + `README.txt`.
- [x] **Right-Click VCV Manual Launchers:** Added `"Open Full VCV Manual (English)..."` and `"Open Full VCV Manual (Svenska)..."` directly to the VCV module context menu + updated panel banner to `EUROTRK 2.5.1`.
- [x] **In-App `F10` Desktop Manual:** Synced `linux/help_lines.h` from the clean Desktop manual and shared it between `pc/eurotrk_pc.c` and `linux/eurotrk_linux.c`.
- [x] **Lean `.bss` Desktop Builds & macOS Fix:** Guarded `__attribute__((section(".pool")))` with `#if defined(__PI32V2__)` in `tracker.c` — fixing macOS Mach-O compilation and shrinking standalone binaries (`104 KB` Windows `.exe`, `80 KB` Linux).
- [x] **WSL 1-Click Master Build & Release Packager:** Verified `tools/build_all_v2.5.1.sh` (builds Linux x64, Pi `armhf`/`arm64`, Windows `.exe`, FM-1 `.bin`/`.fwsc`, and Windows `.vcvplugin` via MinGW in WSL, plus `SHA256SUMS.txt` & ZIP).
- [x] **VCV Library Submission Updated (`#1093`):** Fixed module name (`16-Track Eurorack Tracker`) and pushed commit `ad80a29c1ce19ac294cbd8cf06c23387a868f167` to `EuroTRK-VCV` (issue reopened in `Backlog`).

---

## Pending Release Actions (v2.5.1)
- [ ] **VCV Library Build Approval:** Wait for `VCVRack/library#1093` automated build & review to complete.
- [ ] **GitHub Release `v2.5.1`:** Bump `README.md` to `v2.5.1`, upload `Desktop/release-v2.5.1` + `EuroTRK-v2.5.1-The-Fat-Lady.zip` to `Rupokupo/FM1-Eurorack` Releases, and fill in GitHub **About** description + topics (`eurorack`, `midi-tracker`, `vcv-rack`, `sequencer`, `synthesizer`, `raspberry-pi`, `chiptune`).
- [ ] **Community Launch Post:** Share screenshot/short demo video on **VCV Community Forum**, **ModWiggler**, and **Reddit** (`r/vcvrack`, `r/modular`).

---

## Next Hardware Port: Anbernic Handheld (No New Engine Features!)
- **Target Hardware:** **Anbernic RG35XX H** or **RG40XX H** (`640x480` IPS, Allwinner H700 `aarch64`, USB-C OTG MIDI).
- **Target OS / CFW:** **muOS** (fast boot, SSH/SFTP over Wi-Fi, native ALSA `snd-rawmidi` / `snd-seq` USB-MIDI, SDL2).
- **Scope:** Strict 1:1 port of the existing 51-feature `tracker.c` engine and `.TRK3` RLE file format (zero feature creep).
- **Tasks:**
  - [ ] Create `anbernic/eurotrk_anbernic.c` (~250 lines C) using **SDL2** (`640x480` framebuffer, `8x8`/`8x16` bitmap font) + **ALSA MIDI** (`snd-rawmidi` / `snd-seq` OTG out/in).
  - [ ] Map handheld controls (**D-Pad**, **A/B/X/Y**, **L1/R1/L2/R2**, **Start/Select/Menu**) to the M-VAVE FM-1 / Tracker workflow.
  - [ ] Add `anbernic/build_anbernic.sh` using existing `aarch64-linux-gnu-gcc` cross-compiler in WSL + PortMaster/muOS launcher script.
