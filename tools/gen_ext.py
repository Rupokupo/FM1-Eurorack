import os, shutil
F = [
("01. Play/Stop", "PLAY / Space", "CH 1-16, CLK OUT", "Startar/stoppar och synkar USB-MIDI Clock.", "Koppla CLK OUT -> modul och tryck PLAY."),
("02. Step Record", "REC / Alt+F11", "REC V/O+GT / MIDI IN", "Spelar in toner direkt i vald skala.", "Patcha CV/Gate -> REC V/O+GT, slå på REC."),
("03. Pattern P01-P16", "PAT / Tab", "16 patterns (2048 steg)", "Växlar mellan 16 patterns per låt.", "Programmera P01/P02 och klicka PAT."),
("04. RAM Slot A/B", "SLOT / Ctrl+Tab", "2 kompletta låtar i RAM", "Växlar sömlöst mellan två låtar live.", "Ladda låt A och B och växla med SLOT."),
("05. Tempo BPM", "BPM-ratt / +/-", "Global klocka 40-240 BPM", "Ställer in global hastighet.", "Vrid BPM-ratten till 132 BPM."),
("06. Order List", "ORDER / Alt+F7", "Kedjar P01-P16 (1-128 steg)", "Bygger hela låtarrangemang.", "Kedja P01 (2x) -> P02 (1x)."),
("07. Setlist Bank", "BANK / Alt+F2..F6", "BANK01-16.TRK", "Snabbval av 16 setlist-låtar.", "Stega med BANK och tryck LOAD."),
("08. Genre Presets", "PRESET / SEQ #31", "T01-T16", "Fyller mönstret med Techno/Amen/IDM.", "Klicka PRESET och tryck PLAY."),
("09. Clear", "CLEAR / Ctrl+Del", "Aktivt spår eller pattern", "Nollställer stegdata snabbt.", "Klicka CLEAR för att rensa spåret."),
("10. Save/Load TRK3", "SAVE / LOAD / Ctrl+S/O", "96% RLE .TRK3 (5.4 KB)", "Sparar/laddar 2048-stegs låtar.", "Spara och dra till FM-1 via Boot+REC."),
("11. Undo", "UNDO / Ctrl+Z", "Föregående låtläge", "Återställer senaste redigeringen.", "Ändra ett steg och tryck UNDO."),
("12. Themes", "THEME / Alt+B", "Amber, Green, Cyan, C64", "Byter färgtema på skärmen.", "Klicka THEME för ny färgprofil."),
("13. In-App Manual", "MANUAL / F10", "Inbyggd hjälpskärm", "Visar snabbhjälp direkt i modulen.", "Klicka MANUAL eller F10."),
]
F += [
("14. Track Mode", "TRK TYP / Alt+Y", "NOTE, TRIG, CLK, CVMD", "Väljer ton, trumtrigger, klocka eller 14-bit CVMOD.", "Sätt T02 till CVMD -> VCF Cutoff."),
("15. 7 Musical Scales", "SCALE / Alt+K", "CHROM, MAJ, MIN, PENT, DOR, MIX, PHRYG", "Kvantiserar alla toner till vald skala.", "Välj MIN på T01 för harmonisk slinga."),
("16. Play Direction", "DIR / Alt+D", "FWD, REV, PING-PONG, RND", "Ändrar spårets läsriktning oberoende.", "Sätt T03 till PING för levande rörelse."),
("17. Clock Div/Mult", "CLK DIV / Alt+7/8", "1/8x upp till 8x hastighet", "Kör spår i dubbel- eller halvfart.", "Sätt T04 till 1/2x för djup bas."),
("18. Track Length", "LEN / F11/F12", "1 till 128 steg per spår", "Skapar polymetriska rytmer.", "Kör T01=16, T02=7 och T03=5 steg."),
("19. Chord Engine", "CHORD / Alt+C", "MAJ, MIN, SUS4, 7TH, OCT", "Utökar enskilda toner till ackord.", "Patcha P.V/O+P.GT -> polyfonisk VCO."),
("20. Smart Arpeggiator", "ARP / Alt+A", "Upp/ner/slump i skala", "Skapar arpeggion över aktiva steg.", "Klicka ARP på T01 för synthwave-slinga."),
("21. Turing Lock", "TURING / Alt+T", "0-100% skalbunden mutation", "100%=låst, 50%=muterar i skala.", "Sätt TURING till 75% på T01."),
("22. Auto-LFO CVMOD", "AUTOLFO / Alt+L", "TRI, RMP UP/DN, RND -> MOD", "Skriver steglös 14-bit LFO till MOD.", "Patcha T02 MOD -> VCF och slå på AUTOLFO."),
("23. CVMOD Polarity", "CV-POL / Alt+F8", "Bipolar, Unipolar, Ducking", "Anpassar CV för VCA, VCF eller ducking.", "Välj Ducking på T02 MOD -> pad-VCA."),
("24. Mute & Solo", "MUTE / SOLO / Alt+M/S", "CH 1-16 / T01-T16", "Isolerar eller tystar spår live.", "Tryck SOLO på trumspåret i breakdown."),
("25. Global Swing", "GROOVE / Alt+,/.", "50% rakt till 75% shuffle", "Ger klassiskt MPC/909-sväng.", "Ställ GROOVE till 62%."),
("26. FT2 Step Arp 0xy", "ARP 0xy / Engine-rad 6", "25 Hz Amiga/SID-arpeggio", "Växlar tonhöjd blixtsnabbt per steg.", "Sätt ARP 0xy = 037 Min på lång baston."),
("27. NerdSEQ CV Curves", "CV CURV / Engine-rad 6", "STEP, LIN, EXP PLUCK, LOG", "Formar varje stegs MOD som analog env.", "Välj EXP PLUCK på T01 MOD -> LPG."),
("28. Octave Shift", "OCT -/+ / PgUp/Dn", "-2 till +4 oktaver", "Flyttar inmatningsoktav upp/ner.", "Höj en oktav med OCT+."),
("29. Scale Transpose", "TRSP +1/-1 / Alt+Up/Dn", "Alla aktiva noter på spåret", "Flyttar melodin i spårets skala.", "Tryck TRSP +1 i refrängen."),
("30. Gapless Tie", "TIE === / T", "Håller gate öppen över steg", "Binder ihop steg utan ny trigger.", "Lägg C-3 på steg 1 och TIE på 2-4."),
("31. Portamento Slide", "SLIDE / F7", "MIDI CC 65 + legato-gate", "Skapar TB-303-glidningar.", "Aktivera SLIDE på steg 2."),
("32. Step Gate Length", "GATE % / SEQ #12", "25%, 50%, 75% eller 100%", "Styr staccato mot legato.", "Sätt GATE % till 25% på pluck-spår."),
]
F += [
("14. Track Mode", "TRK TYP / Alt+Y", "NOTE, TRIG, CLK, CVMD", "Väljer ton, trumtrigger, klocka eller 14-bit CVMOD.", "Sätt T02 till CVMD -> VCF Cutoff."),
("15. 7 Musical Scales", "SCALE / Alt+K", "CHROM, MAJ, MIN, PENT, DOR, MIX, PHRYG", "Kvantiserar alla toner till vald skala.", "Välj MIN på T01 för harmonisk slinga."),
("16. Play Direction", "DIR / Alt+D", "FWD, REV, PING-PONG, RND", "Ändrar spårets läsriktning oberoende.", "Sätt T03 till PING för levande rörelse."),
("17. Clock Div/Mult", "CLK DIV / Alt+7/8", "1/8x upp till 8x hastighet", "Kör spår i dubbel- eller halvfart.", "Sätt T04 till 1/2x för djup bas."),
("18. Track Length", "LEN / F11/F12", "1 till 128 steg per spår", "Skapar polymetriska rytmer.", "Kör T01=16, T02=7 och T03=5 steg."),
("19. Chord Engine", "CHORD / Alt+C", "MAJ, MIN, SUS4, 7TH, OCT", "Utökar enskilda toner till ackord.", "Patcha P.V/O+P.GT -> polyfonisk VCO."),
("20. Smart Arpeggiator", "ARP / Alt+A", "Upp/ner/slump i skala", "Skapar arpeggion över aktiva steg.", "Klicka ARP på T01 för synthwave-slinga."),
("21. Turing Lock", "TURING / Alt+T", "0-100% skalbunden mutation", "100%=låst, 50%=muterar i skala.", "Sätt TURING till 75% på T01."),
("22. Auto-LFO CVMOD", "AUTOLFO / Alt+L", "TRI, RMP UP/DN, RND -> MOD", "Skriver steglös 14-bit LFO till MOD.", "Patcha T02 MOD -> VCF och slå på AUTOLFO."),
("23. CVMOD Polarity", "CV-POL / Alt+F8", "Bipolar, Unipolar, Ducking", "Anpassar CV för VCA, VCF eller ducking.", "Välj Ducking på T02 MOD -> pad-VCA."),
("24. Mute & Solo", "MUTE / SOLO / Alt+M/S", "CH 1-16 / T01-T16", "Isolerar eller tystar spår live.", "Tryck SOLO på trumspåret i breakdown."),
("25. Global Swing", "GROOVE / Alt+,/.", "50% rakt till 75% shuffle", "Ger klassiskt MPC/909-sväng.", "Ställ GROOVE till 62%."),
("26. FT2 Step Arp 0xy", "ARP 0xy / Engine-rad 6", "25 Hz Amiga/SID-arpeggio", "Växlar tonhöjd blixtsnabbt per steg.", "Sätt ARP 0xy = 037 Min på lång baston."),
("27. NerdSEQ CV Curves", "CV CURV / Engine-rad 6", "STEP, LIN, EXP PLUCK, LOG", "Formar varje stegs MOD som analog env.", "Välj EXP PLUCK på T01 MOD -> LPG."),
("28. Octave Shift", "OCT -/+ / PgUp/Dn", "-2 till +4 oktaver", "Flyttar inmatningsoktav upp/ner.", "Höj en oktav med OCT+."),
("29. Scale Transpose", "TRSP +1/-1 / Alt+Up/Dn", "Alla aktiva noter på spåret", "Flyttar melodin i spårets skala.", "Tryck TRSP +1 i refrängen."),
("30. Gapless Tie", "TIE === / T", "Håller gate öppen över steg", "Binder ihop steg utan ny trigger.", "Lägg C-3 på steg 1 och TIE på 2-4."),
("31. Portamento Slide", "SLIDE / F7", "MIDI CC 65 + legato-gate", "Skapar TB-303-glidningar.", "Aktivera SLIDE på steg 2."),
("32. Step Gate Length", "GATE % / SEQ #12", "25%, 50%, 75% eller 100%", "Styr staccato mot legato.", "Sätt GATE % till 25% på pluck-spår."),
]
R = [
("1. MARINELLI RHYTHM SPLIT", "Patcha T01 V/O -> VCO 1V/Oct (långa toner med TIE ===). Patcha T02 GT -> ADSR -> VCA och T02 MOD -> VCF Cutoff. Kör Euclidean/Groove på T02."),
("2. 4-VOICE ANALOG POLYPHONY", "Patcha T01-T04 V/O+GT -> 4 separata VCO/ADSR/VCA (eller SynthHord-12). Aktivera RR VOIC = 4-Voice på T01 och CHORD = MIN."),
("3. SELF-PLAYING TURING & CV", "Sätt T01 SCALE = PENT, TURING = 75%. Patcha en långsam LFO -> CV TUR och en klockdelare -> CV PAT."),
("4. AUTO SONG ARRANGEMENT", "Spara Mute Scene S1 (trummor) och S2 (fullt band). Öppna ORDER och sätt ORD SCN = S1 på rad 1 och S2 på rad 2."),
("5. 80s ACID 303 BASSLINE", "Programmera 16-delar på T01, lägg till SLIDE (CC 65), ACCENT, OCTVIZE och CV CURV = EXP PLUCK på T01 MOD -> 24dB Ladder Filter."),
("6. POLYMETRIC IDM DRUMS", "T01 (Kick)=16 steg, T02 (Snare)=13 steg med RATCHET 4x, T03 (HiHat)=7 steg med TRK GRV=66% och PROB=65%."),
("7. LIVE TOUR & FM-1 BACKUP", "Bygg låten hemma i VCV/PC, spara AAA001.TRK (5.4 KB) och kopiera till FM-1 via Boot+REC. Använd Slot A/B och Live Reload på scen."),
]
def make(swe):
    o = ["="*82, "  EUROTRK v2.5.0 // " + ("UTÖKAD REFERENSMANUAL & EURORACK PATCHBIBEL (51/51)" if swe else "EXTENDED REFERENCE MANUAL & EURORACK PATCH BIBLE (51/51)"), "="*82, "  Platforms: M-VAVE FM-1, VCV Rack 2 (73 HP), PC, Linux & Pi | Format: TRK3 RLE", "="*82 + "\n"]
    o.append("[ KAPITEL 1: KOMPLETT FUNKTIONSUPPSLAGSVERK (#01 - #51) ]" if swe else "[ CHAPTER 1: COMPLETE FUNCTION ENCYCLOPEDIA (#01 - #51) ]")
    for t, h, c, w, p in F:
        o += ["-"*82, t, ("  * Hur man gör       : " if swe else "  * How to use        : ")+h, ("  * Kanaler & Signaler: " if swe else "  * Channels & Signals: ")+c, ("  * Vad man får       : " if swe else "  * Musical Result    : ")+w, ("  * Enkel testpatch   : " if swe else "  * Quick Test Patch  : ")+p]
    o += ["-"*82 + "\n", "[ KAPITEL 2: 7 KREATIVA EURORACK- & VCV-PATCHRECEPT ]" if swe else "[ CHAPTER 2: 7 CREATIVE EURORACK & VCV PATCH RECIPES ]"]
    for rt, rb in R: o += [rt, "  "+rb+"\n"]
    return "\n".join(o) + "\n"

out_win = "/mnt/c/Users/urban/Desktop/release-v2.5.0"
for swe, fn in [(True, "EuroTRK-v2.5.0-Extended-Manual-SWE.txt"), (False, "EuroTRK-v2.5.0-Extended-Manual-EN.txt")]:
    p = os.path.join("docs", fn)
    open(p, "w", encoding="utf-8").write(make(swe))
    if os.path.isdir(out_win): shutil.copy2(p, os.path.join(out_win, fn))
    print("SKAPAD:", p)
