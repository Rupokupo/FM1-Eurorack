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
