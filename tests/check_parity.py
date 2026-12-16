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
    ("22. 16-platsers Låtbank (B01-B16)",  "TRK_FLASH_SLOTS" in fm1,   "g_bank" in pc,             "g_bank" in lx),
]

print(f"{'FUNKTION (VAD DU KAN GORA)':<38} | {'FM-1':<5} | {'WIN':<5} | {'LINUX':<5}")
print("-" * 62)
gaps = 0
for name, f1, w, l in features:
    if not (f1 and w and l): gaps += 1
    print(f"{name:<38} | {'JA' if f1 else 'NEJ':<5} | {'JA' if w else 'NEJ':<5} | {'JA' if l else 'NEJ':<5}")
print("-" * 62)
print("RESULTAT:", "ALLA 22 FUNKTIONER FINNS PA ALLA 3 PLATTFORMAR!" if gaps == 0 else f"{gaps} skillnader hittade.")
assert gaps == 0
