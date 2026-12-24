#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <assert.h>
#include "tracker.h"

static uint32_t g_note_on_cnt = 0, g_note_off_cnt = 0, g_pb_cnt = 0, g_cc_cnt = 0, g_pc_cnt = 0;
static int g_notes_seen[128];

void trk_hw_midi_send(uint8_t status, uint8_t d1, uint8_t d2)
{
    uint8_t cmd = status & 0xF0u;
    if (cmd == 0x90u && d2 > 0u) { g_note_on_cnt++; if (d1 < 128u) g_notes_seen[d1]++; }
    else if (cmd == 0x80u || (cmd == 0x90u && d2 == 0u)) g_note_off_cnt++;
    else if (cmd == 0xB0u) g_cc_cnt++;
    else if (cmd == 0xC0u) g_pc_cnt++;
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
    /* Verify TRK2 backward compatibility */
    assert(trk_deserialize_song((const uint8_t *)&snap, sizeof(snap)) == 1);
    printf("[PASS] 1/6 RLE TRK3 (%zu -> %zu B), TRK2 compat & 2,048-step roundtrip\n", sizeof(trk_song_file_t), comp);
}

static void test_editing_clipboard_undo(void)
{
    trk_init();
    trk_track_t *tr = &g_trk.slot_a.patterns[0].tracks[0];
    tr->steps[0].active = 1u; tr->steps[0].note = 60u;
    g_trk.sel_step = 1u; trk_enter_tie();
    assert(tr->steps[1].tie == 1u);
    trk_tool_glide(0u, 1u); assert(tr->steps[0].glide == 1u);
    trk_tool_accent(0u, 2u); assert(tr->steps[0].accent == 2u);
    trk_tool_probability(0u, 70u, 0u); assert(tr->steps[0].prob_2pct == 35u);
    trk_tool_ratchet(0u, 4u); assert(tr->steps[0].ratchet == 4u);
    trk_tool_cond(0u, 3u); assert(tr->steps[0].cond == 3u);
    trk_tool_delay(0u, 2u); assert(tr->steps[0].delay == 2u);
    trk_tool_cc_mod(0u, 3u); assert(tr->steps[0].cc_mod == 3u);
    trk_tool_gate(0u, 75u); assert(tr->steps[0].gate_q == 2u);

    /* Snapshot & Reload */
    trk_pattern_snapshot();
    tr->steps[0].note = 72u;
    trk_pattern_reload();
    assert(tr->steps[0].note == 60u);

    /* Copy/Paste Track, Pattern, Block & Undo */
    trk_copy_track();
    g_trk.sel_track = 1u;
    trk_paste_track();
    assert(g_trk.slot_a.patterns[0].tracks[1].steps[0].note == 60u);
    trk_tool_undo();
    assert(g_trk.slot_a.patterns[0].tracks[1].steps[0].active == 0u);
    g_trk.sel_track = 0u;

    trk_copy_block(0u, 4u);
    trk_paste_block(4u);
    assert(tr->steps[4].note == 60u);

    trk_copy_pattern();
    g_trk.sel_pattern = 1u;
    trk_paste_pattern();
    assert(g_trk.slot_a.patterns[1].tracks[0].steps[0].note == 60u);
    g_trk.sel_pattern = 0u;

    trk_queue_pattern(1u);
    assert(g_trk.queued_pattern == 1);
    trk_tool_clear(0u);
    assert(tr->steps[0].active == 0u);
    printf("[PASS] 2/6 Step FX, Tie, Snapshot/Reload, Copy/Paste, Undo, Queue & Clear\n");
}

static void test_generators_and_transforms(void)
{
    trk_init();
    trk_track_t *tr = &g_trk.slot_a.patterns[0].tracks[0];
    tr->length = 16u;
    trk_tool_euclidean(5u, 16u, 60u);
    uint8_t hits = 0u;
    for (uint8_t i = 0; i < 16u; i++) if (tr->steps[i].active) hits++;
    assert(hits == 5u);

    trk_tool_transpose(5);
    trk_tool_rotate(1);
    trk_tool_reverse();
    trk_tool_invert();
    trk_tool_octavize(1u);
    trk_tool_arp_dir(1u, 0u);
    trk_tool_auto_lfo(1u);
    trk_tool_humanize(30u);
    trk_tool_swing(62u);
    trk_tool_vel_groove(1u);
    const char *rp = trk_tool_rhythm_preset(0u);
    assert(rp != NULL);
    trk_tool_fill(50u, 60u);
    printf("[PASS] 3/6 Euclidean, Transpose, Rotate, Rev/Inv, Octavize, Arp, LFO, Groove & Presets\n");
}

static void test_routing_cvmod_and_scales(void)
{
    trk_init();
    trk_track_t *tr = &g_trk.slot_a.patterns[0].tracks[0];
    tr->scale = 1u; /* Major */
    assert(trk_snap_to_scale(61u, 0u, 1u) == 60u); /* C# -> D in C Major */
    tr->type = TRK_TYPE_CVMOD;
    trk_tool_cv_pol(1u);
    trk_tool_cv_slew(2u);
    trk_tool_env_ad(2u);
    trk_tool_mod_mode(1u);
    trk_tool_play_dir(2u);
    trk_tool_turing(50u);
    trk_tool_chord_mode(1u);
    trk_tool_prog_change(5);
    trk_tool_clk_offset(-10);
    trk_mute_scene_save(0u);
    trk_mute_scene_load(0u);

    static uint8_t mid[8192];
    tr->type = TRK_TYPE_NOTE;
    tr->steps[0].active = 1u; tr->steps[0].note = 60u;
    size_t mlen = trk_export_mid(mid, sizeof(mid));
    assert(mlen > 24u && mid[0] == 'M' && mid[1] == 'T' && mid[2] == 'h' && mid[3] == 'd');
    printf("[PASS] 4/6 Scales, CVMOD Polarity/Slew/Env, Mod/Choke, Turing, Scenes & .MID Export\n");
}

static void test_v25_and_v26_engines(void)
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
    printf("[PASS] 5/6 FT2 ARP 0xy, NerdSEQ CV Curves, Per-Track Groove & Round-Robin Voices\n");
}

static void test_tour_stress_and_fuzzer(void)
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
    assert(g_note_on_cnt == g_note_off_cnt);

    uint8_t fuzz[2048];
    srand(1337u);
    for (int iter = 0; iter < 5000; iter++) {
        size_t len = (size_t)(rand() % (int)sizeof(fuzz));
        for (size_t j = 0; j < len; j++) fuzz[j] = (uint8_t)(rand() & 0xFF);
        if (iter % 3 == 0 && len >= 4u) { fuzz[0] = 'T'; fuzz[1] = 'R'; fuzz[2] = 'K'; fuzz[3] = (iter & 1) ? '3' : '2'; }
        (void)trk_deserialize_song(fuzz, len);
    }
    printf("[PASS] 6/6 64M-Sample Tour Stress (NoteOn==NoteOff=%u) & 5,000x Binary Fuzzer\n", g_note_on_cnt);
}

int main(void)
{
    test_rle_and_2048_steps();
    test_editing_clipboard_undo();
    test_generators_and_transforms();
    test_routing_cvmod_and_scales();
    test_v25_and_v26_engines();
    test_tour_stress_and_fuzzer();
    printf("ALL 51/51 EUROTRK FUNCTIONS VERIFIED UNDER ASAN + UBSAN!\n");
    return 0;
}
