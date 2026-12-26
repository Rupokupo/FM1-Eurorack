# TODO — EUROTRK v2.5.1 "The Fat Lady"

## Avklarat (2026-12-26)
- [x] Synkat 51/51 motorfunktioner över alla plattformar (`tracker.h`)
- [x] Uppdaterat `plugin.json` till brand/slug `Rupokupo` + modul `EuroTRK16`
- [x] Öppnat ny VCV Library submission: `VCVRack/library#1094` (commit `1b987680d09465c528ec88afb9b3497ed4314b03`)
- [x] Byggt om och paketerat `EuroTRK-v2.5.1-The-Fat-Lady.zip` med `Rupokupo-2.5.1-win-x64.vcvplugin`

## Att göra — Release & Lansering (v2.5.1)
- [ ] **GitHub Release (`v2.5.1`):** Klicka på *Publish release* på `Rupokupo/FM1-Eurorack` (tag `v2.5.1` -> `eurorack-tracker`)
- [ ] **VCV Library (`#1094`):** Invänta byggrobotens godkännande av `Rupokupo` (`1b987680`)
- [ ] **Community-lansering (efter att VCV Library `#1094` godkänts):**
  - [ ] Posta release-tråd på VCV Community (`https://vcvrack.com`)
  - [ ] Posta på Reddit (`r/vcvrack`, `r/modular`, `r/synthesizers`)
  - [ ] Posta på Lines (`llllllll.co`)

## Nästa hårdvaruport
- [ ] **Anbernic RG35XX H / RG40XX H (muOS):**
  - [ ] Skapa fristående SDL2-frontend i `640x480` + ALSA USB-MIDI utan att ändra kärnmotorn (`tracker.h`)
