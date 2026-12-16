import re

h = open("firmware/src/tracker.h").read()
c = open("firmware/src/tracker.c").read()
pc = open("pc/eurotrk_pc.c").read()
lx = open("linux/eurotrk_linux.c").read()

funcs = sorted(set(re.findall(r'\b(trk_[a-z0-9_]+)\s*\(', h)))
fm1_hw_only = {
    "trk_hw_midi_send", "trk_hw_midi_realtime", "trk_midi_rx_note", "trk_midi_rx_realtime",
    "trk_input_key", "trk_memmove", "trk_strcpy", "trk_strlen", "trk_run_emu_verification",
    "trk_validate_header", "trk_next_song_name", "trk_next_version_name", "trk_chain_edit",
    "trk_step_clk_div", "trk_mute_scene_load", "trk_mute_scene_save",
    "trk_tool_accent", "trk_tool_cc_mod", "trk_tool_chord_mode", "trk_tool_clk_offset",
    "trk_tool_clk_reset", "trk_tool_cond", "trk_tool_delay", "trk_tool_env_ad",
    "trk_tool_fill", "trk_tool_gate", "trk_tool_glide", "trk_tool_mod_mode",
    "trk_tool_play_dir", "trk_tool_preset", "trk_tool_probability", "trk_tool_prog_change",
    "trk_tool_ratchet", "trk_tool_swing", "trk_tool_turing", "trk_tool_arp", "trk_tool_chain_preset"
}

missing = 0
for f in funcs:
    if f in fm1_hw_only: continue
    if f not in c or f not in pc or f not in lx:
        print(f"PARITY GAP: {f} -> C:{f in c} WIN:{f in pc} LIN:{f in lx}")
        missing += 1

print("PARITY CHECK:", "100% SYNCED ACROSS C-ENGINE, WINDOWS & LINUX!" if missing == 0 else f"{missing} gaps found")
assert missing == 0
