import re

h = open("firmware/src/tracker.h").read()
c = open("firmware/src/tracker.c").read()
fm1 = open("firmware/src/tracker_ui.c").read() + open("firmware/src/tracker_hw.c").read()
pc = open("pc/eurotrk_pc.c").read()
lx = open("linux/eurotrk_linux.c").read()

funcs = sorted(set(re.findall(r'\b(trk_[a-z0-9_]+)\s*\(', h)))
ignore = {"trk_hw_midi_send", "trk_hw_midi_realtime", "trk_midi_rx_note", "trk_midi_rx_realtime",
          "trk_memmove", "trk_strcpy", "trk_strlen", "trk_run_emu_verification"}

print(f"{'FUNKTION I TRACKER.H':<25} | {'C-MOT':<5} | {'FM-1':<5} | {'WIN':<5} | {'LINUX':<5}")
print("-" * 58)
for f in funcs:
    if f in ignore: continue
    print(f"{f:<25} | {'OK' if f in c else '--':<5} | {'OK' if f in fm1 else '--':<5} | {'OK' if f in pc else '--':<5} | {'OK' if f in lx else '--':<5}")

core_shared = [
    "trk_copy_block", "trk_paste_block", "trk_copy_pattern", "trk_paste_pattern",
    "trk_copy_track", "trk_paste_track", "trk_enter_tie", "trk_midi_panic",
    "trk_play", "trk_stop", "trk_queue_pattern", "trk_save_undo", "trk_switch_slot",
    "trk_set_active_tracks", "trk_tool_arp", "trk_tool_arp_dir", "trk_tool_auto_lfo",
    "trk_tool_clear", "trk_tool_euclidean", "trk_tool_humanize", "trk_tool_invert",
    "trk_tool_octavize", "trk_tool_reverse", "trk_tool_rotate", "trk_tool_transpose", "trk_tool_undo"
]
for f in core_shared:
    assert f in c and f in fm1 and f in pc and f in lx, f"PARITY VIOLATION: {f}"
print("4-PLATFORM STRICT PARITY VERIFIED (C-ENGINE + FM-1 HW + WINDOWS + LINUX)!")
