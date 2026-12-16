#!/usr/bin/env bash
set -e

echo "[1/3] Kompilerar Windows-binaren (EuroTRK-PC-v2.4.7.exe)..."
x86_64-w64-mingw32-gcc -Os -s -Wall -Wno-misleading-indentation -Wno-format-truncation \
  pc/eurotrk_pc.c firmware/src/tracker.c \
  -o pc/EuroTRK-PC-v2.4.7.exe \
  -mwindows -lwinmm -lcomdlg32 -lgdi32 

echo "[2/3] Bygger och kor automatiskt motortest (.TRK & MIDI-logik)..."
cat << 'CEOF' > /tmp/eurotrk_test.c
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "firmware/src/tracker.h"

static int g_midi_msgs = 0;
void trk_hw_midi_send(uint8_t s, uint8_t d1, uint8_t d2) { (void)s;(void)d1;(void)d2; g_midi_msgs++; }
void trk_hw_midi_realtime(uint8_t m) { (void)m; }

int main(void) {
    trk_init();
    trk_set_active_tracks(16);
    trk_tool_euclidean(5, 16, 60);
    trk_play();
    trk_tick(44100, 44100); /* 1 sekunds uppspelning */
    assert(g_midi_msgs > 0);

    static uint8_t buf[sizeof(trk_song_file_t) + 64];
    size_t sz = trk_serialize_song(buf, sizeof(buf));
    assert(sz > 0);

    trk_init();
    assert(trk_deserialize_song(buf, sz) == 1);
    printf("OK: Engine test passed (%d MIDI msgs, TRK2 size %zu bytes)\n", g_midi_msgs, sz);
    return 0;
}
CEOF
gcc -O2 -I. /tmp/eurotrk_test.c firmware/src/tracker.c -o /tmp/eurotrk_test
/tmp/eurotrk_test

echo "[3/3] Klart! Windows-exe storlek: $(du -h pc/EuroTRK-PC-v2.4.7.exe | cut -f1)"
