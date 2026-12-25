# EuroTRK v2.5.0 "The Fat Lady" (Feature Complete 51/51) — Final Sprint TODO

## 1. "The Fat Lady" Extended Reference Manual (SWE & EN)
- [ ] **Sales Intro & Package Overview:** File table for all 5 platforms + highlight EuroTRK's 2 unique inventions:
      (a) 14-bit CVMOD (16,384 steps) turning cheap pitch-only MIDI-to-CV (e.g. Behringer CM1A) into a smooth CV modulator
      (b) Marinelli Rhythm Split (separating pitch and filter/VCA rhythm across two tracks).
- [ ] **60-Second Quick Start:** Step-by-step to first sound on VCV Rack 2, Windows/Linux Desktop, and M-VAVE FM-1.
- [ ] **Visual ASCII Panel Map:** Diagram of the 73 HP VCV console (4 color-coded hardware frames, CV MOD inputs, 48 Mono Outputs) & FM-1 knobs/buttons.
- [ ] **USB MIDI Host Guide:** Explain why standalone FM-1 -> USB MIDI-to-CV (e.g. Behringer CM1A) requires a USB MIDI Host (CME H4MIDI/U6MIDI, Kenton, DoreMIDI, or Raspberry Pi) vs. direct TRS/DIN MIDI or PC/VCV host.
- [ ] **MIDI Channel & CV Mapping Table:** Full T01-T16 -> MIDI Ch 1-16 -> VCV 48 Mono Jacks & Poly Jacks + 14-bit CVMOD voltage table.
- [ ] **FM-1 Flashing & Pi Kiosk Guide:** Step-by-step `tools/fm1_install.py` firmware install + Raspberry Pi fullscreen kiosk startup.
- [ ] **USB MIDI Host Guide:** Standalone FM-1 -> USB MIDI-to-CV (CM1A) requires a USB MIDI Host (CME/Kenton/DoreMIDI/Pi) vs. direct TRS/DIN MIDI or PC/VCV host.
- [ ] **MIDI Channel & CV Mapping Table:** T01-T16 -> MIDI Ch 1-16 -> VCV 48 Mono Jacks & Poly Jacks + 14-bit CVMOD voltage table.
- [ ] **FM-1 Flashing & Pi Kiosk Guide:** `tools/fm1_install.py` firmware install + Raspberry Pi fullscreen kiosk startup.
- [ ] **Workflow & Troubleshooting:** "Studio on PC/VCV, pocket player/backup on FM-1", MIDI Panic, CM1A +/-12 Pitch Bend, SHA256SUMS.txt.
- [ ] **Update Controls in Encyclopedia (#01-#51):** Reflect the 5 new VCV live buttons (`PANIC`, `QUEUE P`, `SNAP`, `RELOAD`, `PTCH FLW`) and right-click setup menu.

## 2. Embed Extended Manual & Rebuild Final Release Package
- [ ] **Embed Manual in Binaries:** Compile the full "The Fat Lady" manual into `pc/eurotrk_pc.c` (`F10`), `linux/eurotrk_linux.c` (`F10`), and bundle in `vcv/` (`MANUAL` menu item).
- [ ] **Rebuild All 5 Release Binaries:** `EuroTRK-2.5.0-win-x64.vcvplugin`, `EuroTRK-2.5.0-lin-x64.vcvplugin`, `EuroTRK-FM1-v2.5.0.bin`, `EuroTRK-PC-v2.5.0.exe`, `EuroTRK-Linux-v2.5.0`, all 6 manuals + `SHA256SUMS.txt` in `Desktop\release-v2.5.0`.

## 3. VCV Rack Library Submission & SynthHord Repo
- [ ] **Prepare VCV Library Repo Layout:** Ensure `plugin.json` is at the root of the VCV submission repo/branch (`EuroTRK` v2.5.0, GPL-3.0-or-later, clean build).
- [ ] **Publish GitHub Release:** Upload final "The Fat Lady" v2.5.0 binaries & manuals to GitHub Releases.
- [ ] **Separate `SynthHord-Eurorack` Repo:** Add custom features & publish `SynthHord-12` + `EuroDrums-80` independently.

## 4. Future v3.0 Architecture Ideas
- [ ] **Sparse Bitmask File Format (`TRK4`, `.XM`/`.IT`-style):** Skip empty/unused patterns and pack active steps with a 1-byte bitmask (empty step = 1 byte, active note = 2-5 bytes) + 0-RAM Flash streaming so even dense 16-track imported `.MID` symphonies fit inside a single 20 KB FM-1 Flash slot.

## Dev Workflow & Quality-of-Life
- [ ] **WSL `cliprun` Clipboard Helper:** Add `alias cliprun="powershell.exe -NoProfile -Command Get-Clipboard | tr -d '\r' | bash"` to `~/.bashrc` to bypass Windows Terminal paste truncation and link/email rewriting.
- [ ] **VibeBrowser (Lightweight Dev Shell):** Minimal WebView2/WebKitGTK browser shell with raw-UTF8 Smart Paste & direct WSL runner.
- [ ] **Full VCV Rack 2 Manual Chapter (SWE & EN):** Add complete VCV 73 HP panel guide (48 Mono + 3 Poly outs, 4 color-coded control frames, CV MOD inputs, LCD keyboard shortcuts, and right-click context menu) to Extended Manuals & F10.

## Final Pre-Release Manual Split (3 Dedicated Extended Manuals - SWE & EN)
- [ ] **1. Extended VCV Rack 2 Manual (SWE & EN):** Dedicated, exhaustive VCV manual (73 HP panel, 48 Mono + 3 Poly outs, 4 control frames, CV MOD inputs, USB MIDI Host, LCD keys, right-click menu & patch recipes).
- [ ] **2. Extended Windows & Linux Desktop/Pi Manual (SWE & EN):** Dedicated, exhaustive desktop & Raspberry Pi kiosk manual (all 51 functions, F1-F12, Alt/Ctrl shortcuts, USB MIDI Host, .TRK3/.MID & embedded workflow).
- [ ] **3. Extended M-VAVE FM-1 Hardware Manual (SWE & EN):** Dedicated, exhaustive hardware manual (knobs K1-K4, Shift combos, all 32 SEQ tools, 13-item FILES menu, USB Mass Storage, Behringer CM1A 14-bit CVMOD & USB MIDI Host).
