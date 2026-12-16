#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
echo "[1/3] Kompilerar Linux-binaren (EuroTRK-Linux-v2.4.7)..."
gcc -Os -s -Wall -Wno-misleading-indentation -Wno-unused-variable -Wno-format-truncation -Ifirmware/src -I/usr/include/freetype2 linux/eurotrk_linux.c firmware/src/tracker.c -o linux/EuroTRK-Linux-v2.4.7 -lX11 -lXft -lasound -lm

echo "[2/3] Kor automatiskt motortest (CVMOD, TRK2 & MIDI-logik)..."
cat << 'TEST' > /tmp/eurotrk_linux_test.c
#include <stdio.h>
#include <assert.h>
#include "tracker.h"
static int midi_cnt = 0, pb_cnt = 0;
void trk_hw_midi_send(uint8_t s, uint8_t d1, uint8_t d2) { (void)d1;(void)d2; midi_cnt++; if ((s & 0xF0u) == 0xE0u) pb_cnt++; }
void trk_hw_midi_realtime(uint8_t m) { (void)m; }
int main(void) {
    trk_init();
    trk_song_file_t *s = &g_trk.slot_a;
    s->patterns[0].tracks[0].steps[0].active = 1; s->patterns[0].tracks[0].steps[0].note = 60;
    s->patterns[0].tracks[1].type = TRK_TYPE_CVMOD;
    s->patterns[0].tracks[1].steps[0].active = 1; s->patterns[0].tracks[1].steps[0].cc_mod = 3;
    trk_play(); trk_tick(44100u, 44100u); trk_stop(0);
    static uint8_t buf[sizeof(trk_song_file_t) + 64];
    uint32_t sz = trk_serialize_song(buf, sizeof(buf));
    assert(sz > 0 && trk_deserialize_song(buf, sz) && midi_cnt > 0 && pb_cnt > 0);
    printf("OK: Linux Engine & CVMOD test passed (%d MIDI msgs, %d PitchBend CV, TRK2=%u B)\n", midi_cnt, pb_cnt, sz);
    return 0;
}
TEST
gcc -O1 -Ifirmware/src /tmp/eurotrk_linux_test.c firmware/src/tracker.c -o /tmp/eurotrk_linux_test -lm && /tmp/eurotrk_linux_test
rm -f /tmp/eurotrk_linux_test.c /tmp/eurotrk_linux_test

echo "[3/3] Kontrollerar lankade bibliotek (X11, Xft, ALSA)..."
ldd linux/EuroTRK-Linux-v2.4.7 | grep -E "libX11|libXft|libasound"
echo "Klart! Linux-binar storlek: $(du -h linux/EuroTRK-Linux-v2.4.7 | cut -f1)"
