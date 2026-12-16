#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."

cat << 'CFILE' > /tmp/eurotrk_full_test.c
#include <stdio.h>
#include <assert.h>
#include "tracker.h"

static int midi_cnt = 0, pb_cnt = 0;
void trk_hw_midi_send(uint8_t s, uint8_t d1, uint8_t d2) { (void)d1;(void)d2; midi_cnt++; if ((s & 0xF0u) == 0xE0u) pb_cnt++; }
void trk_hw_midi_realtime(uint8_t m) { (void)m; }

int main(void) {
    trk_init();
    trk_set_active_tracks(16);

    /* 1. Test RAM Slot A / B (trk_switch_slot) */
    g_trk.slot_a.patterns[0].tracks[0].steps[0].active = 1;
    g_trk.slot_a.patterns[0].tracks[0].steps[0].note = 60;
    trk_switch_slot(1);
    assert(g_trk.active_slot == 1 && g_trk.slot_b.patterns[0].tracks[0].steps[0].active == 0);
    g_trk.slot_b.patterns[0].tracks[0].steps[0].active = 1;
    g_trk.slot_b.patterns[0].tracks[0].steps[0].note = 72;
    trk_switch_slot(0);
    assert(g_trk.slot_a.patterns[0].tracks[0].steps[0].note == 60);

    /* 2. Test Block Copy / Paste (trk_copy_block / trk_paste_block) */
    g_trk.slot_a.patterns[0].tracks[0].steps[1].active = 1;
    g_trk.slot_a.patterns[0].tracks[0].steps[1].note = 64;
    trk_copy_block(0, 4);
    assert(g_trk.clip_step_count == 4);
    trk_paste_block(8);
    assert(g_trk.slot_a.patterns[0].tracks[0].steps[8].note == 60);
    assert(g_trk.slot_a.patterns[0].tracks[0].steps[9].note == 64);

    /* 3. Test Queued Pattern switch at bar boundary (trk_queue_pattern) */
    g_trk.sel_pattern = 0;
    trk_queue_pattern(1);
    assert(g_trk.queued_pattern == 1);
    trk_play();
    trk_tick(94000u, 44100u); /* 2 sekunder @ 120 BPM = 16 steg */
    assert(g_trk.sel_pattern == 1 && g_trk.queued_pattern == 0xFFu);
    trk_stop(0);

    /* 4. Test CVMOD + TRK2 Serialize/Deserialize */
    g_trk.sel_pattern = 0;
    g_trk.slot_a.patterns[0].tracks[1].type = TRK_TYPE_CVMOD;
    g_trk.slot_a.patterns[0].tracks[1].steps[0].active = 1;
    g_trk.slot_a.patterns[0].tracks[1].steps[0].cc_mod = 3;
    trk_play(); trk_tick(44100u, 44100u); trk_stop(0);
    static uint8_t buf[sizeof(trk_song_file_t) + 64];
    uint32_t sz = trk_serialize_song(buf, sizeof(buf));
    assert(sz > 0 && trk_deserialize_song(buf, sz) && midi_cnt > 0 && pb_cnt > 0);

    printf("ALL TESTS PASSED! (Slot A/B, Block Copy/Paste, Queued Pattern, CVMOD=%d PB, TRK2=%u B)\n", pb_cnt, sz);
    return 0;
}
CFILE

gcc -O1 -Wall -Ifirmware/src /tmp/eurotrk_full_test.c firmware/src/tracker.c -o /tmp/eurotrk_full_test -lm
/tmp/eurotrk_full_test
rm -f /tmp/eurotrk_full_test.c /tmp/eurotrk_full_test
