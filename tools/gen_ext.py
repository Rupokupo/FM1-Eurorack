# -*- coding: utf-8 -*-
import os, shutil

# (Title_SWE, Title_EN, Controls_VCV_PC_FM1, Signals_SWE, Signals_EN, Result_SWE, Result_EN, Patch_SWE, Patch_EN)
ITEMS = [
("01. Play / Stop & MIDI Clock Sync", "01. Play / Stop & MIDI Clock Sync",
 "VCV: PLAY, STOP | PC/Lin: Space, Esc (Panic) | FM-1: PLAY, 2x REC (Panic)",
 "Alla 16 spår (CH 1-16), CLK OUT (24 PPQN, 0-10V)", "All 16 tracks (CH 1-16), CLK OUT (24 PPQN, 0-10V)",
 "Startar/stoppar och synkar automatiskt till inkommande USB-MIDI Clock eller CLK IN.", "Starts/stops playback and auto-locks to incoming USB-MIDI Clock or CLK IN.",
 "Koppla CLK OUT -> extern modul och tryck PLAY.", "Patch CLK OUT -> external module and press PLAY."),

("02. Step Record (MIDI & CV/Gate)", "02. Step Record (MIDI & CV/Gate)",
 "VCV: REC + REC V/O & REC GT | PC/Lin: Alt+F11 | FM-1: SEQ #37",
 "REC V/O (1V/Oct) + REC GT (0-10V) eller MIDI IN", "REC V/O (1V/Oct) + REC GT (0-10V) or MIDI IN",
 "Spelar in toner direkt på valt spår, kvantiserat till spårets skala med auto-framstegning.", "Records notes directly onto active track, quantized to track scale with auto-advance.",
 "Patcha klaviatur V/O -> REC V/O, Gate -> REC GT, slå på REC och spela.", "Patch keyboard V/O -> REC V/O, Gate -> REC GT, enable REC and play."),

("03. Pattern Select & Bar-Synced Queue (P01-P16)", "03. Pattern Select & Bar-Synced Queue (P01-P16)",
 "VCV: PAT (P01-P16) | PC/Lin: Tab, Shift+Tab / Alt+Q (Queue) | FM-1: FX+SEQ #10",
 "16 patterns x 128 steg = 2 048 steg per låt", "16 patterns x 128 steps = 2,048 steps per song",
 "Byter pattern direkt eller köar (*) byte exakt på slag 1 i nästa takt.", "Switches patterns immediately or queues (*) bar-synced switch on beat 1.",
 "Programmera P01 och P02 och klicka PAT för att växla live.", "Program P01 and P02 and click PAT to switch live."),

("04. Dual RAM Slot A / B", "04. Dual RAM Slot A / B",
 "VCV: SLOT | PC/Lin: Ctrl+Tab | FM-1: SAVE (kort tryck)",
 "2 kompletta 2 048-stegs låtar samtidigt i RAM", "2 complete 2,048-step songs simultaneously in RAM",
 "Växlar sömlöst mellan två kompletta låtar i minnet utan att stoppa musiken.", "Seamlessly toggles between two full songs in memory without stopping playback.",
 "Ladda låt A, byt till Slot B, ladda låt B och växla live med SLOT.", "Load song A, switch to Slot B, load song B, and toggle live with SLOT."),

("05. Tempo BPM & External Clock Offset", "05. Tempo BPM & External Clock Offset",
 "VCV: BPM-ratt | PC/Lin: + / - (BPM), Alt+- / Alt++ (Offset) | FM-1: K4, SEQ #32",
 "40-240 BPM, extern synkjustering -50 ms till +50 ms", "40-240 BPM, external sync offset -50 ms to +50 ms",
 "Ställer in global hastighet och finjusterar latens mot extern hårdvara.", "Sets global tempo and aligns hardware sync latency.",
 "Vrid BPM-ratten till 132 BPM under uppspelning.", "Turn BPM knob to 132 BPM during playback."),

("06. Song Order List, Block Length & Mute Scenes", "06. Song Order List, Block Length & Mute Scenes",
 "VCV: ORDER, ORD SCN | PC/Lin: Alt+F7, Alt+W, Alt+3..6, Ctrl+1..8 | FM-1: SEQ #9, #26",
 "32 låtrader (P01-P16, 1x-8x, 1-128 steg/rad) + Mute Scenes S1-S8", "32 chain rows (P01-P16, 1x-8x, 1-128 steps/row) + Mute Scenes S1-S8",
 "Kedjar patterns med valfri blocklängd och aktiverar Mute Scenes S1-S8 automatiskt per rad.", "Chains patterns with variable block lengths and auto-triggers Mute Scenes S1-S8 per row.",
 "Spara S1/S2, öppna ORDER och koppla ORD SCN = S1 på rad 1 och S2 på rad 2.", "Save S1/S2, open ORDER, and assign ORD SCN = S1 on row 1 and S2 on row 2."),

("07. 16-Slot Live Setlist Bank", "07. 16-Slot Live Setlist Bank",
 "VCV: BANK | PC/Lin: Alt+F2 (Manager), Alt+F3..F6 | FM-1: 32 SPI Flash slots",
 "BANK01.TRK - BANK16.TRK (32 slots på FM-1)", "BANK01.TRK - BANK16.TRK (32 slots on FM-1)",
 "Laddar och sparar färdiga setlist-låtar blixtsnabbt under spelning.", "Loads and saves setlist songs on the fly during live sets.",
 "Välj bank med BANK och ladda med LOAD.", "Select bank with BANK and load with LOAD."),

("08. Genre & Clave Rhythm Presets", "08. Genre & Clave Rhythm Presets",
 "VCV: PRESET, RHYTHM | PC/Lin: Bottenraden (Techno/Amen/IDM) | FM-1: SEQ #31",
 "T01-T16 (Techno, Amen, Electro, IDM, Son/Rumba Clave)", "T01-T16 (Techno, Amen, Electro, IDM, Son/Rumba Clave)",
 "Fyller mönstret med kompletta rytmkomp eller klassiska clave-mönster med ett klick.", "Populates patterns with full genre grooves or classic clave rhythms in one click.",
 "Klicka PRESET för ett komplett komp eller RHYTHM på T03 för clave.", "Click PRESET for a full groove or RHYTHM on T03 for clave."),

("09. Save, Load (.TRK3 RLE) & Standard MIDI Export", "09. Save, Load (.TRK3 RLE) & Standard MIDI Export",
 "VCV: SAVE, LOAD | PC/Lin: Ctrl+S, Ctrl+O, Ctrl+I (.MID in), Ctrl+E (.MID ut) | FM-1: FX+SEQ",
 "96% komprimerad .TRK3 (5.4 KB/låt, 100% TRK2-kompatibel) + 96 PPQN .MID", "96% compressed .TRK3 (5.4 KB/song, 100% TRK2 compatible) + 96 PPQN .MID",
 "Sparar hela 2 048-stegs låtar på 5.4 KB och exporterar/importerar DAW-MIDI.", "Saves full 2,048-step songs in 5.4 KB and imports/exports DAW MIDI.",
 "Spara i VCV/PC och dra filen till FM-1 via Boot+REC.", "Save in VCV/PC and drag file to FM-1 via Boot+REC."),

("10. Undo, Snapshot/Reload & Clear", "10. Undo, Snapshot/Reload & Clear",
 "VCV: UNDO, CLEAR | PC/Lin: Ctrl+Z, Shift+Alt+Bksp (Snap), Alt+Bksp (Reload), Ctrl+Del | FM-1: SEQ #10, #17, #36",
 "RAM-ögonblicksbild och ångra-buffert", "RAM snapshot and undo buffer",
 "Ångrar senaste redigering eller återställer ett pattern efter live-tweaking.", "Undoes last edit or reloads a pattern snapshot after live tweaking.",
 "Ta en snapshot inför droppet och återställ på slag 1.", "Snapshot before a drop and reload on beat 1."),
]
ITEMS += [
("11. UI Themes, Zoom & Built-in Manual", "11. UI Themes, Zoom & Built-in Manual",
 "VCV: THEME, MANUAL | PC/Lin: Alt+B (Theme), Alt+Z (Zoom), F10, Ctrl+PgUp/Dn (Win) | FM-1: SEQ #38, FX+SEQ #13",
 "Amber, Green, Cyan, C64 SID + spårzoom (16/8/4/1)", "Amber, Green, Cyan, C64 SID + track zoom (16/8/4/1)",
 "Anpassar färgtema, spårzoom och öppnar den inbyggda manualen i modulen.", "Switches color theme, track zoom, and opens the built-in manual inside the app.",
 "Tryck F10 eller klicka MANUAL i VCV för snabbhjälp.", "Press F10 or click MANUAL in VCV for in-app help."),

("12. Track Mode (NOTE / TRIG / CLK / CVMD)", "12. Track Mode (NOTE / TRIG / CLK / CVMD)",
 "VCV: TRK TYP | PC/Lin: Alt+Y | FM-1: Ratt 3 (K3)",
 "CH 1-16 samt T01-T16 V/O, GT, MOD (14-bitars Pitch Bend CVMOD)", "CH 1-16 and T01-T16 V/O, GT, MOD (14-bit Pitch Bend CVMOD)",
 "Ställer in om spåret skickar toner, trumtriggers, klocka eller 14-bitars analog CV.", "Sets track output to melodic notes, drum triggers, clock pulses, or 14-bit analog CV.",
 "Sätt T02 till CVMD och patcha T02 MOD -> VCF Cutoff.", "Set T02 to CVMD and patch T02 MOD -> VCF Cutoff."),

("13. 7 Scales, Play Direction & Clock Div/Mult", "13. 7 Scales, Play Direction & Clock Div/Mult",
 "VCV: SCALE, DIR, CLK DIV | PC/Lin: Alt+K, Alt+D, Alt+7/8 | FM-1: SEQ #6, #24, FX+K3",
 "CHROM/MAJ/MIN/PENT/DOR/MIX/PHRYG | FWD/REV/PING/RND | 1/8x..8x", "CHROM/MAJ/MIN/PENT/DOR/MIX/PHRYG | FWD/REV/PING/RND | 1/8x..8x",
 "Kvantiserar toner till skala, ändrar spelriktning och kör spår i dubbel-/halvfart.", "Quantizes notes to scale, sets playback direction, and runs tracks at fractional/multiplied speeds.",
 "Sätt T04 till 1/2x och PING i Moll (MIN) för en 8-takters basslinga.", "Set T04 to 1/2x and PING in Minor (MIN) for an 8-bar bassline."),

("14. Independent Track Length (1-128 Steps)", "14. Independent Track Length (1-128 Steps)",
 "VCV: LEN | PC/Lin: F11 / F12 | FM-1: FX + OCT- / OCT+",
 "1 till 128 steg individuellt per spår (T01-T16)", "1 to 128 steps independently per track (T01-T16)",
 "Skapar äkta polymetriska rytmer där spåren fasförskjuts mot varandra.", "Creates true polymetric rhythms where tracks phase-shift against each other.",
 "Kör T01 = 16 steg, T02 = 7 steg och T03 = 5 steg samtidigt.", "Run T01 = 16 steps, T02 = 7 steps, and T03 = 5 steps simultaneously."),

("15. Chord Engine, Smart Arp & FT2 Step Arp 0xy", "15. Chord Engine, Smart Arp & FT2 Step Arp 0xy",
 "VCV: CHORD, ARP, ARP 0xy | PC/Lin: Alt+C, Alt+A | FM-1: SEQ #15, #27",
 "MAJ/MIN/SUS4/7TH/OCT + 25 Hz Amiga/SID 0xy-arpeggio på V/O & MIDI", "MAJ/MIN/SUS4/7TH/OCT + 25 Hz Amiga/SID 0xy arpeggio on V/O & MIDI",
 "Bygger ackord, skalarpeggion och klassiska 25 Hz chiptune-arpeggion per steg.", "Generates polyphonic chords, scale arpeggios, and classic 25 Hz chiptune arpeggios per step.",
 "Sätt ARP 0xy = 037 Min på T01 och håll en lång baston med TIE.", "Set ARP 0xy = 037 Min on T01 and sustain a long bass note with TIE."),

("16. Turing Machine Lock & VCV CV MOD Inputs (1-4)", "16. Turing Machine Lock & VCV CV MOD Inputs (1-4)",
 "VCV: TURING + CV TUR, CV PRB, CV TRP, CV PAT | PC/Lin: Alt+T | FM-1: SEQ #25",
 "0-100% skalbunden mutation + 0-10V / +/-5V extern CV-modulering", "0-100% scale-locked mutation + 0-10V / +/-5V external CV modulation",
 "Muterar melodier inom skalan och låter externa LFO:er styra Turing, Prob, Transpose och Pattern.", "Mutates melodies within scale and lets external LFOs modulate Turing, Prob, Transpose, and Pattern.",
 "Patcha en långsam LFO -> CV TUR och sätt SCALE = PENT.", "Patch a slow LFO -> CV TUR and set SCALE = PENT."),

("17. Auto-LFO, CVMOD Curves (CV CURV) & Polarity", "17. Auto-LFO, CVMOD Curves (CV CURV) & Polarity",
 "VCV: AUTOLFO, CV CURV, CV-POL | PC/Lin: Alt+L, Alt+F8/F9 | FM-1: SEQ #20, #34, #35",
 "STEP/LIN/EXP/LOG + Bipolar/Unipolar/Ducking + 4-stegs Slew på 14-bit MOD", "STEP/LIN/EXP/LOG + Bipolar/Unipolar/Ducking + 4-stage Slew on 14-bit MOD",
 "Formar 14-bitars CVMOD till LFO:er, analog-enveloper eller sidechain-ducking.", "Shapes 14-bit CVMOD into smooth LFOs, analog envelopes, or sidechain ducking.",
 "Välj EXP PLUCK på T01 och patcha T01 MOD -> LPG/VCF Cutoff.", "Select EXP PLUCK on T01 and patch T01 MOD -> LPG/VCF Cutoff."),

("18. Mute, Solo & Polyphonic Round-Robin Voices", "18. Mute, Solo & Polyphonic Round-Robin Voices",
 "VCV: MUTE, SOLO, RR VOIC | PC/Lin: Alt+M, Alt+S | FM-1: FX+Key, REC+Key",
 "CH 1-16 samt Round-Robin röstfördelning över 2-4 spår (T01-T04)", "CH 1-16 plus Round-Robin voice allocation across 2-4 tracks (T01-T04)",
 "Isolerar spår live eller fördelar ackord över 4 separata monofoniska analoga VCO:er.", "Solos tracks live or distributes chords across 4 separate monophonic analog VCOs.",
 "Patcha T01-T04 V/O+GT -> 4 analoga VCO:er och välj RR VOIC = 4-Voice.", "Patch T01-T04 V/O+GT -> 4 analog VCOs and select RR VOIC = 4-Voice."),

("19. Global Swing & Per-Track Groove (TRK GRV)", "19. Global Swing & Per-Track Groove (TRK GRV)",
 "VCV: GROOVE, TRK GRV | PC/Lin: Alt+, / Alt+., Alt+J | FM-1: SEQ #8, #33",
 "50% rakt upp till 72% MPC-swing per spår + Velocity Groove-kurvor", "50% straight up to 72% MPC swing per track + Velocity Groove curves",
 "Ger varje spår sitt eget oberoende swing- och velocity-sväng.", "Gives each track its own independent swing and velocity groove curve.",
 "Kör 50% rakt på T01 (Kick) och 66% heavy swing på T03 (Hi-Hat).", "Run 50% straight on T01 (Kick) and 66% heavy swing on T03 (Hi-Hat)."),

("20. Note Entry, Octave, Transpose, Tie, Slide, Gate & Accent", "20. Note Entry, Octave, Transpose, Tie, Slide, Gate & Accent",
 "VCV: OCT-, OCT+, TRSP+1/-1, TIE ===, SLIDE, GATE %, ACCENT, COPY, PASTE | PC/Lin: PgUp/Dn, Alt+Up/Dn, T, F7, F6, Ctrl+C/V/K/L",
 "1V/Oct, Gate (25-100%), Tie (===), Glide (CC 65), Accent (64/100/127)", "1V/Oct, Gate (25-100%), Tie (===), Glide (CC 65), Accent (64/100/127)",
 "Full tracker-redigering med acid-glidningar, legatobindningar och kopiering.", "Complete tracker note editing with acid slides, legato ties, and block/track copy-paste.",
 "Lägg C-3 på steg 1, TIE === på steg 2 och SLIDE + ACCENT på steg 3.", "Enter C-3 on step 1, TIE === on step 2, and SLIDE + ACCENT on step 3."),
]
ITEMS += [
("21. Probability, Ratchet, Trig Conditions & Performance Fill", "21. Probability, Ratchet, Trig Conditions & Performance Fill",
 "VCV: PROB, RATCHET, COND, P.FILL | PC/Lin: F3, F4, F5 | FM-1: SEQ #5, #7, #22, FX+PLAY",
 "0-100% Prob, 1x-4x Ratchet, 1/2-4/4/1ST/FILL/PRE villkor", "0-100% Prob, 1x-4x Ratchet, 1/2-4/4/1ST/FILL/PRE conditions",
 "Skapar generativa variationer, snabba snare-rolls och taktbundna fills.", "Creates generative variations, rapid snare rolls, and bar-locked fills.",
 "Sätt RATCHET = 4x på sista steget och håll inne P.FILL före droppet.", "Set RATCHET = 4x on last step and hold P.FILL before the drop."),

("22. Step CC74/CVMOD Level & Micro-Timing Humanize/Delay", "22. Step CC74/CVMOD Level & Micro-Timing Humanize/Delay",
 "VCV: CC MOD, HUMANIZ | PC/Lin: F9 (CC74), F8 (Delay), Alt+U | FM-1: SEQ #13, #14, #18",
 "MIDI CC 74 + 14-bitars CVMOD-nivå + 0..5/6 ticks micro-timing delay", "MIDI CC 74 + 14-bit CVMOD level + 0..5/6 ticks micro-timing delay",
 "Ställer in exakt modulationsnivå per steg och förskjuter anslag bakom taktslaget.", "Sets exact modulation level per step and shifts triggers slightly behind the beat grid.",
 "Skapa en stigande filtertrappa över 8 steg med CC MOD och lägg på HUMANIZ.", "Build a rising filter staircase across 8 steps with CC MOD and add HUMANIZ."),

("23. Euclidean Generator, Auto-Fill & Octavize", "23. Euclidean Generator, Auto-Fill & Octavize",
 "VCV: GEN, FILL, OCTVIZE | PC/Lin: Alt+E, Alt+O | FM-1: SEQ #3, #4, #19",
 "K pulser jämnt över N steg + skala-låsta +/-1 oktavhopp", "K pulses evenly across N steps + scale-locked +/-1 octave jumps",
 "Bygger omedelbara techno-/tresillo-rytmer och klassiska 80-tals acid-oktavhopp.", "Generates instant techno/tresillo rhythms and classic 80s acid octave jumps.",
 "Klicka GEN på trumspåren och OCTVIZE på en 16-dels baslinje.", "Click GEN on drum tracks and OCTVIZE on a 16th-note bassline."),

("24. Reverse, Invert, Rotate & Cross-Track Mod/Choke", "24. Reverse, Invert, Rotate & Cross-Track Mod/Choke",
 "VCV: REVERSE, INVERT, ROTATE | PC/Lin: Alt+R, Alt+I, Alt+Left/Right, Alt+N/V | FM-1: SEQ #2, #8, #29, #30",
 "Spegelvänder steg, inverterar intervall, roterar mönster & spår-till-spår mod/choke", "Mirrors steps, inverts intervals, rotates patterns & track-to-track mod/choke",
 "Skapar direkta variationer, motstämmor och hi-hat-choke (stängd/öppen hat).", "Creates instant variations, counter-melodies, and closed/open hi-hat choke.",
 "Duplicera T01 till T02 och klicka INVERT + ROTATE på T02.", "Duplicate T01 to T02 and click INVERT + ROTATE on T02."),
]

RECIPES = [
("1. MARINELLI RHYTHM SPLIT", "1. MARINELLI RHYTHM SPLIT",
 "Patcha T01 V/O -> VCO 1V/Oct (långa toner med TIE ===). Patcha T02 GT -> ADSR -> VCA och T02 MOD -> VCF Cutoff. Kör Euclidean/Groove på T02 så skulpterar T02 rytmen över T01!",
 "Patch T01 V/O -> VCO 1V/Oct (long notes with TIE ===). Patch T02 GT -> ADSR -> VCA and T02 MOD -> VCF Cutoff. Run Euclidean/Groove on T02 to sculpt rhythm over T01!"),
("2. 4-VOICE ANALOG POLYPHONY (RR VOIC)", "2. 4-VOICE ANALOG POLYPHONY (RR VOIC)",
 "Patcha T01-T04 V/O+GT -> 4 separata VCO/ADSR/VCA (eller SynthHord-12). Aktivera RR VOIC = 4-Voice på T01 och CHORD = MIN.",
 "Patch T01-T04 V/O+GT -> 4 separate VCO/ADSR/VCA chains (or SynthHord-12). Enable RR VOIC = 4-Voice on T01 and CHORD = MIN."),
("3. SELF-PLAYING TURING & CV MODULATION", "3. SELF-PLAYING TURING & CV MODULATION",
 "Sätt T01 SCALE = PENT, TURING = 75%. Patcha en långsam LFO -> CV TUR och en klockdelare -> CV PAT för oändligt generativ musik.",
 "Set T01 SCALE = PENT, TURING = 75%. Patch a slow LFO -> CV TUR and a clock divider -> CV PAT for endlessly evolving generative music."),
("4. AUTOMATISKT LÅTARRANGEMANG (ORD SCN)", "4. AUTOMATIC SONG ARRANGEMENT (ORD SCN)",
 "Spara Mute Scene S1 (trummor) och S2 (fullt band). Öppna ORDER och sätt ORD SCN = S1 på rad 1 och S2 på rad 2.",
 "Save Mute Scene S1 (drums) and S2 (full band). Open ORDER and set ORD SCN = S1 on row 1 and S2 on row 2."),
("5. CLASSIC 80s ACID 303 BASSLINE", "5. CLASSIC 80s ACID 303 BASSLINE",
 "Programmera 16-delar på T01, lägg till SLIDE (CC 65), ACCENT, OCTVIZE och CV CURV = EXP PLUCK på T01 MOD -> 24dB Ladder Filter.",
 "Program 16th notes on T01, add SLIDE (CC 65), ACCENT, OCTVIZE, and CV CURV = EXP PLUCK on T01 MOD -> 24dB Ladder Filter."),
("6. POLYMETRIC IDM PERCUSSION", "6. POLYMETRIC IDM PERCUSSION",
 "T01 (Kick)=16 steg, T02 (Snare)=13 steg med RATCHET 4x, T03 (HiHat)=7 steg med TRK GRV=66% och PROB=65%.",
 "T01 (Kick)=16 steps, T02 (Snare)=13 steps with RATCHET 4x, T03 (HiHat)=7 steps with TRK GRV=66% and PROB=65%."),
("7. LIVE TOUR & M-VAVE FM-1 BACKUP", "7. LIVE TOUR & M-VAVE FM-1 BACKUP",
 "Bygg låten hemma i VCV/PC, spara AAA001.TRK (5.4 KB) och kopiera till FM-1 via Boot+REC. Använd Slot A/B och Live Reload på scen.",
 "Build songs at home in VCV/PC, save AAA001.TRK (5.4 KB), and copy to FM-1 via Boot+REC. Use Slot A/B and Live Reload on stage."),
]

def build(swe):
    o = ["="*84, "  EUROTRK v2.5.0 // " + ("UTÖKAD REFERENSMANUAL & EURORACK PATCHBIBEL (51/51)" if swe else "EXTENDED REFERENCE MANUAL & EURORACK PATCH BIBLE (51/51)"), "="*84, "  Platforms: M-VAVE FM-1, VCV Rack 2 (73 HP), PC, Linux & Pi | Format: TRK3 RLE", "="*84 + "\n"]
    o.append("[ KAPITEL 1: ALLA 51 FUNKTIONER — KONTROLLER, SIGNALER & TESTPATCHAR ]" if swe else "[ CHAPTER 1: ALL 51 FUNCTIONS — CONTROLS, SIGNALS & TEST PATCHES ]")
    for ts, te, ctrl, ss, se, rs, re, ps, pe in ITEMS:
        o += ["-"*84, ts if swe else te,
              ("  * Kontroller (VCV / PC / FM-1): " if swe else "  * Controls (VCV / PC / FM-1)  : ") + ctrl,
              ("  * Kanaler & Signaler          : " if swe else "  * Channels & Signals          : ") + (ss if swe else se),
              ("  * Vad man får                 : " if swe else "  * Musical Result              : ") + (rs if swe else re),
              ("  * Enkel testpatch             : " if swe else "  * Quick Test Patch            : ") + (ps if swe else pe)]
    o += ["-"*84 + "\n", "[ KAPITEL 2: 7 KREATIVA EURORACK- & VCV-PATCHRECEPT ]" if swe else "[ CHAPTER 2: 7 CREATIVE EURORACK & VCV PATCH RECIPES ]"]
    for rts, rte, rbs, rbe in RECIPES:
        o += [rts if swe else rte, "  " + (rbs if swe else rbe) + "\n"]
    return "\n".join(o) + "\n"

out_win = "/mnt/c/Users/urban/Desktop/release-v2.5.0"
for swe, fn in [(True, "EuroTRK-v2.5.0-Extended-Manual-SWE.txt"), (False, "EuroTRK-v2.5.0-Extended-Manual-EN.txt")]:
    p = os.path.join("docs", fn)
    open(p, "w", encoding="utf-8").write(build(swe))
    if os.path.isdir(out_win): shutil.copy2(p, os.path.join(out_win, fn))
    print("KLAR:", p)
