#include <stdio.h>
#include <assert.h>
#include "tracker.h"

static uint32_t cc74_cnt = 0;
static uint8_t last_cc74 = 0;
void trk_hw_midi_send(uint8_t st, uint8_t d1, uint8_t d2) {
    if ((st & 0xF0u) == 0xB0u && d1 == 74u) { cc74_cnt++; last_cc74 = d2; }
}
void trk_hw_midi_realtime(uint8_t msg) { (void)msg; }

int main(void) {
    trk_init();
    printf("[INFO] Flash Slot Size: %zu bytes\n", sizeof(trk_song_file_t));

    /* 1. Gate Length + Humanize + CC74 Mod */
    trk_tool_gate(0, 90);
    trk_tool_humanize(50);
    trk_tool_cc_mod(0, 3);
    g_trk.slot_a.patterns[0].tracks[0].steps[0].active = 1;
    g_trk.slot_a.patterns[0].tracks[0].steps[0].note = 60;
    trk_play();
    trk_tick(128, 48000);
    assert(cc74_cnt >= 1 && last_cc74 == 127);
    assert(g_trk.slot_a.patterns[0].tracks[0].steps[0].gate_pct == 90);
    assert(g_trk.slot_a.humanize == 50);
    printf("[OK] 1. Gate Length (90%%), Humanize (50%%) & CC74 Mod (%u) OK!\n", last_cc74);

    /* 2. Arpeggiator (Minor = 0,3,7,12) */
    trk_stop(100);
    g_trk.slot_a.patterns[0].tracks[0].length = 4;
    trk_tool_arp(1);
    assert(g_trk.slot_a.patterns[0].tracks[0].steps[1].note == 63);
    printf("[OK] 2. Arpeggiator (Minor: C-4, D#4, G-4, C-5) OK!\n");

    /* 3. Song Chain (P1 -> P2) */
    trk_tool_chain_preset(1);
    assert(g_trk.slot_a.chain_len == 2 && g_trk.sel_pattern == 0);
    trk_play();
    for (int i = 0; i < 600; i++) trk_tick(128, 48000);
    assert(g_trk.sel_pattern == 1);
    printf("[OK] 3. Song Chain (P1 -> P2) OK!\n");
    printf("ALLA ETAPP 3-TESTER GODKANDA!\n");
    return 0;
}
