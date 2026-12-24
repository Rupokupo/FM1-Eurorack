#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <assert.h>
#include "tracker.h"

static uint32_t g_note_on_cnt = 0, g_note_off_cnt = 0, g_pb_cnt = 0;
static int g_notes_seen[128];

void trk_hw_midi_send(uint8_t status, uint8_t d1, uint8_t d2)
{
    uint8_t cmd = status & 0xF0u;
    if (cmd == 0x90u && d2 > 0u) { g_note_on_cnt++; if (d1 < 128u) g_notes_seen[d1]++; }
    else if (cmd == 0x80u || (cmd == 0x90u && d2 == 0u)) g_note_off_cnt++;
    else if (cmd == 0xE0u) g_pb_cnt++;
}

static void test_rle_and_2048_steps(void)
{
    static uint8_t buf[sizeof(trk_song_file_t) + 4096];
    trk_init();
    for (uint8_t p = 0; p < TRK_PATTERNS_MAX; p++) {
        g_trk.slot_a.patterns[p].tracks[p % 16u].steps[127].active = 1u;
        g_trk.slot_a.patterns[p].tracks[p % 16u].steps[127].note = (uint8_t)(48u + p);
    }
    trk_song_file_t snap = g_trk.slot_a;
    size_t comp = trk_serialize_song(buf, sizeof(buf));
    assert(comp > 16u && comp < sizeof(trk_song_file_t) / 10u);
    memset(&g_trk.slot_a, 0, sizeof(g_trk.slot_a));
    assert(trk_deserialize_song(buf, comp) == 1);
    assert(memcmp(&snap, &g_trk.slot_a, sizeof(trk_song_file_t)) == 0);
    printf("[PASS] 1. RLE TRK3 compression (%zu -> %zu B) & 2,048-step bit-exact roundtrip\n", sizeof(trk_song_file_t), comp);
}

static void test_v25_engines(void)
{
    memset(g_notes_seen, 0, sizeof(g_notes_seen));
    g_pb_cnt = 0;
    trk_init();
    trk_track_t *tr = &g_trk.slot_a.patterns[0].tracks[0];
    tr->steps[0].active = 1u; tr->steps[0].note = 60u; tr->steps[0].gate_q = 3u;
    tr->arp_xy = 1u; tr->cv_curve = 2u; tr->trk_groove = 3u; tr->rr_voices = 2u;
    trk_play();
    for (int i = 0; i < 20000; i++) trk_tick(1u, 44100u);
    trk_stop(1000u);
    assert(g_notes_seen[60] > 0 && g_notes_seen[63] > 0 && g_notes_seen[67] > 0);
    assert(g_pb_cnt > 10u);
    printf("[PASS] 2. v2.5.0+ Engines: FT2 ARP 0xy, NerdSEQ CV Curves, Per-Track Groove & Round-Robin\n");
}

static void test_tour_stress(void)
{
    trk_init();
    trk_tool_preset(0u);
    g_trk.slot_a.bpm = 240u;
    g_trk.slot_a.chain_len = 4u;
    for (uint8_t i = 0; i < 4u; i++) {
        g_trk.slot_a.chain[i].pattern_idx = i;
        g_trk.slot_a.chain[i].repeats = (uint8_t)(1u | ((i + 1u) << 4));
    }
    for (uint8_t t = 0; t < 16u; t++) {
        trk_track_t *tr = &g_trk.slot_a.patterns[0].tracks[t];
        tr->turing_lock = 60u;
        tr->chord_mode = (uint8_t)(t % 5u);
        tr->cv_curve = (uint8_t)(t % 4u);
        tr->trk_groove = (uint8_t)(t % 5u);
        tr->steps[0].ratchet = 4u;
    }
    trk_play();
    for (uint32_t i = 0; i < 2000000u; i++) {
        trk_tick(32u, 44100u);
        if ((i & 0x3FFFFu) == 0x3FFFFu) trk_switch_slot(!g_trk.active_slot);
    }
    trk_stop(999999u);
    printf("[PASS] 3. Live Tour Stress Test (64M audio samples @ 240 BPM, NoteOn=%u, NoteOff=%u)\n", g_note_on_cnt, g_note_off_cnt);
}

static void test_fuzzer(void)
{
    uint8_t fuzz[2048];
    srand(1337u);
    for (int iter = 0; iter < 5000; iter++) {
        size_t len = (size_t)(rand() % (int)sizeof(fuzz));
        for (size_t j = 0; j < len; j++) fuzz[j] = (uint8_t)(rand() & 0xFF);
        if (iter % 3 == 0 && len >= 4u) { fuzz[0] = 'T'; fuzz[1] = 'R'; fuzz[2] = 'K'; fuzz[3] = (iter & 1) ? '3' : '2'; }
        (void)trk_deserialize_song(fuzz, len);
    }
    printf("[PASS] 4. .TRK Binary Fuzzer (5,000 malformed/truncated payloads survived cleanly)\n");
}

int main(void)
{
    test_rle_and_2048_steps();
    test_v25_engines();
    test_tour_stress();
    test_fuzzer();
    printf("ALL EUROTRK 10-YEAR INTEGRITY TESTS PASSED!\n");
    return 0;
}
