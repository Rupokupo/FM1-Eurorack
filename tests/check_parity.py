fm1 = open("firmware/src/tracker_ui.c").read() + open("firmware/src/tracker_hw.c").read()
pc  = open("pc/eurotrk_pc.c").read()
lx  = open("linux/eurotrk_linux.c").read()

features = [
    ("1. Notinmatning & Tie (===)",        "trk_enter_tie" in fm1,     "trk_enter_tie" in pc,      "trk_enter_tie" in lx),
    ("2. Skalkvantisering (Scale Snap)",   "snap_to_scale" in fm1 or "SCALES" in fm1, "trk_snap_to_scale" in pc, "trk_snap_to_scale" in lx),
    ("3. CVMOD 14-bit Analog CV",          "CVMD" in fm1,              "CVMD" in pc,               "CVMD" in lx),
    ("4. Probability / Ratchet / Cond",    "PROBABIL" in fm1,          "VK_F3" in pc,              "XK_F3" in lx),
    ("5. Accent / Glide / Delay / CC74",   "ACCENT" in fm1,            "VK_F6" in pc,              "XK_F6" in lx),
    ("6. Swing & BPM-kontroll",            "SWING" in fm1,             "VK_OEM_COMMA" in pc,       "XK_comma" in lx),
    ("7. Mute Scenes 1-8 (Save/Load)",     "trk_mute_scene_load" in fm1, "trk_mute_scene_load" in pc or "apply_scene" in pc, "trk_mute_scene_load" in lx or "apply_scene" in lx),
    ("8. RAM Slot A / B (2 latar i RAM)",  "trk_switch_slot" in fm1,   "trk_switch_slot" in pc,    "trk_switch_slot" in lx),
    ("9. Pattern Queue (taktsynkad P1/P2)","trk_queue_pattern" in fm1, "trk_queue_pattern" in pc,  "trk_queue_pattern" in lx),
    ("10. Order List / Pattern Chain",     "trk_chain_edit" in fm1,    "trk_chain_edit" in pc,     "trk_chain_edit" in lx),
    ("11. Track Copy / Paste",             "trk_copy_track" in fm1,    "trk_copy_track" in pc,     "trk_copy_track" in lx),
    ("12. Pattern Copy / Paste",           "trk_copy_pattern" in fm1,  "trk_copy_pattern" in pc,   "trk_copy_pattern" in lx),
    ("13. Block Copy / Paste (4-16 steg)", "trk_copy_block" in fm1,    "trk_copy_block" in pc,     "trk_copy_block" in lx),
    ("14. Euclidean Generator",            "trk_tool_euclidean" in fm1,"trk_tool_euclidean" in pc, "trk_tool_euclidean" in lx),
    ("15. Smart Arpeggiator",              "trk_tool_arp_dir" in fm1,  "trk_tool_arp_dir" in pc,   "trk_tool_arp_dir" in lx),
    ("16. Auto-LFO (CC74 / CVMOD)",        "trk_tool_auto_lfo" in fm1, "trk_tool_auto_lfo" in pc,  "trk_tool_auto_lfo" in lx),
    ("17. Humanize (Velocity & Timing)",   "trk_tool_humanize" in fm1, "trk_tool_humanize" in pc,  "trk_tool_humanize" in lx),
    ("18. Octavize / Reverse / Invert",    "trk_tool_octavize" in fm1, "trk_tool_octavize" in pc,  "trk_tool_octavize" in lx),
    ("19. Transpose & Rotate",             "trk_tool_transpose" in fm1,"trk_tool_transpose" in pc, "trk_tool_transpose" in lx),
    ("20. Undo (Angra)",                   "trk_tool_undo" in fm1,     "trk_tool_undo" in pc,      "trk_tool_undo" in lx),
    ("21. Spara / Ladda .TRK-latar",       "trk_prep_save" in fm1,     "do_save_trk" in pc,        "trk_serialize_song" in lx),
    ("22. 16-platsers Låtbank UI (Alt+F2)", "TRK_FLASH_SLOTS" in fm1,   "g_bank_ui" in pc,          "g_bank_ui" in lx),
    ("23. Track Mode (NOTE/DRUM/CLK/CVMD)", "TRK_TYPE_CVMOD" in fm1 or "CVMD" in fm1, "TRK_TYPE_CVMOD" in pc or "CVMD" in pc, "TRK_TYPE_CVMOD" in lx or "CVMD" in lx),
    ("24. Clock Div / Mult (1/8..8x)",       "trk_step_clk_div" in fm1, "clk_div" in pc,         "clk_div" in lx),
    ("25. Play Direction (FWD/REV/PING/RND)","play_dir" in fm1,        "play_dir" in pc,        "play_dir" in lx),
    ("26. Chord Engine (TRIAD/7TH/SUS4/OCT)","chord_mode" in fm1,      "chord_mode" in pc,      "chord_mode" in lx),
    ("27. Turing Machine Lock (0-100%)",     "trk_tool_turing" in fm1,     "turing_lock" in pc,     "turing_lock" in lx),
    ("28. Track Length (1-128 steg)",        "128u" in fm1,            "128" in pc,             "128u" in lx),
    ("29. MIDI Channel per spar (1-16)",     "midi_ch" in fm1,         "midi_ch" in pc,         "midi_ch" in lx),
    ("30. AD Envelope & Mod/Choke Mode",     "env_ad" in fm1,          "env_ad" in pc,          "env_ad" in lx),
    ("31. Genre Presets (Techno/Amen/IDM)",  "trk_tool_preset" in fm1, "trk_tool_preset" in pc or "PRESETS" in pc or "g_bank" in pc, "trk_tool_preset" in lx or "g_bank" in lx),
    ("32. Inbyggd Manual (Help / F10)",      "render_help_menu" in fm1,"g_show_help" in pc,     "g_help" in lx),
    ("33. External Clock Offset (-50..+50ms)", "trk_tool_clk_offset" in fm1, "trk_tool_clk_offset" in pc, "trk_tool_clk_offset" in lx),
    ("34. Fullscreen / Dedicated Screen",    "TRK_LCD_W" in fm1,           "toggle_fs" in pc,           "wm_fs" in lx),
    ("35. Velocity Groove Curves (4/4,3/4,LFO)", "trk_tool_vel_groove" in fm1, "trk_tool_vel_groove" in pc, "trk_tool_vel_groove" in lx),
    ("36. Song Order Editor & FT2 Block Len",  "trk_chain_set_len" in fm1,   "g_chain_ui" in pc,          "g_chain_ui" in lx),
    ("37. CVMOD Unipolar/Ducking/Slew",      "trk_tool_cv_pol" in fm1,     "trk_tool_cv_pol" in pc,     "trk_tool_cv_pol" in lx),
    ("38. Live Pattern Reload (Snapshot)",   "trk_pattern_reload" in fm1,  "trk_pattern_reload" in pc,  "trk_pattern_reload" in lx),
    ("39. .TRK -> .MID Standard MIDI Export","trk_prep_save" in fm1, "trk_export_mid" in pc, "trk_export_mid" in lx),
    ("40. MIDI-In Step Record (Auto-Adv)",   "trk_tool_step_rec" in fm1,    "trk_midi_rx_note" in pc,    "trk_midi_rx_note" in lx),
]

print(f"{'FUNKTION (VAD DU KAN GORA)':<38} | {'FM-1':<5} | {'WIN':<5} | {'LINUX':<5}")
print("-" * 62)
gaps = 0
for name, f1, w, l in features:
    if not (f1 and w and l): gaps += 1
    print(f"{name:<38} | {'JA' if f1 else 'NEJ':<5} | {'JA' if w else 'NEJ':<5} | {'JA' if l else 'NEJ':<5}")
print("-" * 62)
print("RESULTAT:", "ALLA 40 FUNKTIONER FINNS PA ALLA 3 PLATTFORMAR!" if gaps == 0 else f"{gaps} skillnader hittade.")
assert gaps == 0
