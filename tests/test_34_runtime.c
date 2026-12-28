#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "firmware/src/tracker.h"
#include "firmware/src/tracker_ui.h"

static uint32_t g_n_on, g_n_off, g_cc65, g_cc74, g_cc_any, g_pb, g_pc, g_at, g_rt;
static uint8_t g_last_note, g_last_vel;
uint32_t hal_millis(void) { static uint32_t ms = 0; ms += 10; return ms; }
void hal_usb_midi_send(const uint8_t *p, uint32_t n) { (void)p; (void)n; }
int hal_flash_read(uint32_t a, void *b, uint32_t l) { (void)a; memset(b, 0xFF, l); return 0; }
int hal_flash_write(uint32_t a, const void *b, uint32_t l) { (void)a; (void)b; (void)l; return 0; }
int hal_flash_erase_sector(uint32_t a) { (void)a; return 0; }

void trk_hw_midi_send(uint8_t st, uint8_t d1, uint8_t d2) {
    uint8_t cmd = st & 0xF0u;
    if (cmd == 0x90u && d2 > 0) { g_n_on++; g_last_note = d1; g_last_vel = d2; }
    else if (cmd == 0x80u || (cmd == 0x90u && d2 == 0)) g_n_off++;
    else if (cmd == 0xB0u && d1 == 65u) g_cc65++;
    else if (cmd == 0xB0u) { g_cc_any++; if (d1 == 74u) g_cc74++; }
    else if (cmd == 0xD0u) g_at++;
    else if (cmd == 0xE0u) g_pb++;
    else if (cmd == 0xC0u) g_pc++;
}
void trk_hw_midi_realtime(uint8_t m) { (void)m; g_rt++; }
static void reset_cnt(void) { g_n_on = g_n_off = g_cc65 = g_cc74 = g_cc_any = g_pb = g_pc = g_at = g_rt = 0; }
static void run_ticks(int n) { for (int i = 0; i < n; i++) trk_tick(512u, 44100u); }

int main(void) {
    trk_init(); trk_ui_init();
    trk_song_file_t *s = &g_trk.slot_a;

    /* 1-2. Note Entry, Tie & Scale Snap */
    assert(trk_snap_to_scale(61, 0, 1) == 60); /* C#4 -> C4 in C Major */
    trk_input_key(0, 1); trk_input_key(0, 0);
    g_trk.sel_step = 1; trk_enter_tie(); g_trk.sel_step = 0;
    assert(s->patterns[0].tracks[0].steps[1].tie == 1u);

    /* 3. Ratchet 4x + Glide + CC74 + Accent + Delay */
    trk_tool_clear(0);
    s->patterns[0].tracks[0].steps[0].active = 1;
    s->patterns[0].tracks[0].steps[0].note = 60;
    trk_tool_ratchet(0, 4);
    trk_tool_glide(0, 1);
    trk_tool_cc_mod(0, 3);
    trk_tool_accent(0, 2);
    trk_tool_delay(0, 0);
    reset_cnt(); trk_play(); run_ticks(60); trk_stop(100);
    assert(g_n_on >= 4u && g_cc65 >= 1u && g_cc74 >= 1u && g_last_vel == 127u);

    /* 4. Probability 0% & Trig Conditions */
    trk_tool_probability(0, 0, 0);
    reset_cnt(); trk_play(); run_ticks(30); trk_stop(200);
    assert(g_n_on == 0u);
    trk_tool_probability(0, 100, 0);
    trk_tool_cond(0, 5); /* 1ST */

    /* 5. Polyphonic Chord Engine (TRIAD = 3 notes) */
    trk_tool_clear(0);
    s->patterns[0].tracks[0].steps[0].active = 1;
    s->patterns[0].tracks[0].steps[0].note = 60;
    trk_tool_chord_mode(1); /* TRIAD */
    reset_cnt(); trk_play(); run_ticks(20); trk_stop(300);
    assert(g_n_on == 3u);
    trk_tool_chord_mode(0);

    /* 6. Euclidean, Arp, Transpose, Rotate, Reverse, Invert, Octavize, Humanize, Undo */
    trk_save_undo();
    trk_tool_euclidean(4, 16, 48);
    assert(s->patterns[0].tracks[0].steps[3].active == 1u);
    trk_tool_transpose(12);
    assert(s->patterns[0].tracks[0].steps[3].note == 60u);
    trk_tool_rotate(1);
    assert(s->patterns[0].tracks[0].steps[4].active == 1u);
    trk_tool_reverse(); trk_tool_invert(); trk_tool_octavize(1); trk_tool_humanize(20);
    trk_tool_arp_dir(3, 0);
    uint8_t before_undo = s->patterns[0].tracks[0].steps[3].note;
    trk_tool_transpose(12);
    trk_tool_undo();
    assert(s->patterns[0].tracks[0].steps[3].note == before_undo);

    /* 7. CVMOD 14-bit Pitch Bend + Auto-LFO + AD Envelope */
    trk_tool_clear(0);
    s->patterns[0].tracks[0].type = 3u; /* CVMD */
    s->patterns[0].tracks[0].steps[0].active = 1;
    s->patterns[0].tracks[0].steps[0].note = 60;
    trk_tool_auto_lfo(1);
    trk_tool_env_ad(1);
    reset_cnt(); trk_play(); run_ticks(40); trk_stop(400);
    assert(g_pb >= 1u);
    s->patterns[0].tracks[0].type = 0u;

    /* 8. Mute Scenes, RAM Slot A/B, Pattern Queue, Order List, Clock Div/Mult, Turing, Presets */
    s->patterns[0].tracks[1].mute = 1u;
    trk_mute_scene_save(2);
    s->patterns[0].tracks[1].mute = 0u;
    trk_mute_scene_load(2);
    assert(s->patterns[0].tracks[1].mute == 1u);

    trk_switch_slot(1); assert(g_trk.active_slot == 1u);
    trk_switch_slot(0); assert(g_trk.active_slot == 0u);
    trk_copy_track(); trk_paste_track();
    trk_copy_pattern(); trk_paste_pattern();
    trk_copy_block(0, 4); trk_paste_block(4);
    trk_queue_pattern(1); assert(g_trk.queued_pattern == 1u);
    trk_chain_edit(0, 0, 2, 2);
    trk_tool_chain_preset(1);
    trk_tool_swing(64);
    trk_tool_gate(0, 50);
    trk_tool_play_dir(2); /* PING */
    trk_tool_turing(50);
    trk_tool_clk_reset(1);
    trk_tool_mod_mode(1);
    trk_tool_clk_offset(-10);
    assert(s->clk_offset_ms == -10);
    trk_tool_prog_change(5);
    assert(trk_step_clk_div(5, 1) == 6u);
    trk_set_active_tracks(8);
    assert(s->active_tracks == 8u);
    trk_init(); trk_tool_preset(0); /* TECHNO */
    reset_cnt(); trk_play(); run_ticks(220); trk_stop(500);
    assert(g_n_on >= 4u && g_rt >= 1u);

    /* 9. 12-Page Built-in LCD Manual & Song Naming */
    char nxt[9];
    assert(trk_next_version_name("AAA001", nxt) && strcmp(nxt, "AAA002") == 0);
    assert(trk_next_song_name("AAA001", nxt) && strcmp(nxt, "AAB001") == 0);
    static uint16_t fb[TRK_LCD_H][TRK_LCD_W];
    g_trk_ui.view = VIEW_HELP;
    for (uint8_t p = 0; p < 12; p++) { g_trk_ui.help_page = p; trk_ui_render(fb); }
    trk_midi_panic();

    /* 10. Velocity Groove Curves (4/4 Off-Beat, 3/4 Waltz, Triangle LFO, Polyrhythm 5) */
    trk_init();
    for (int i = 0; i < 4; i++) { s->patterns[0].tracks[0].steps[i].active = 1u; s->patterns[0].tracks[0].steps[i].note = 42u; s->patterns[0].tracks[0].steps[i].prob_2pct = 50u; }
    trk_tool_vel_groove(0); /* 4/4 Off-Beat: step 0=100, step 1=1, step 2=127, step 3=64 */
    assert(s->patterns[0].tracks[0].steps[0].accent == 0u && s->patterns[0].tracks[0].steps[1].accent == 3u && s->patterns[0].tracks[0].steps[2].accent == 2u);
    trk_tool_vel_groove(1); /* 3/4 Waltz */
    assert(s->patterns[0].tracks[0].steps[0].accent == 2u && s->patterns[0].tracks[0].steps[1].accent == 1u && s->patterns[0].tracks[0].steps[2].accent == 3u);
    trk_tool_vel_groove(2); /* Triangle LFO */
    trk_tool_vel_groove(3); /* Polyrhythm 5 */
    reset_cnt(); trk_play(); run_ticks(5); trk_stop(600);
    assert(g_n_on >= 1u && g_last_vel == 127u);

    /* 11. FastTracker II Variable Block Length Order List (4-step P1 -> 8-step P2) */
    trk_init();
    trk_chain_edit(0, 0, 1, 2); trk_chain_set_len(0, 4);
    trk_chain_edit(1, 1, 1, 2); trk_chain_set_len(1, 8);
    trk_play(); assert(g_trk.sel_pattern == 0u);
    run_ticks(65);
    assert(g_trk.chain_pos == 1u && g_trk.sel_pattern == 1u);
    trk_stop(700);

    /* 12. CVMOD Unipolar 0..+2V, Invert/Ducking, Slew Limiter & Deadband */
    trk_init();
    s->patterns[0].tracks[0].type = TRK_TYPE_CVMOD;
    s->patterns[0].tracks[0].steps[0].active = 1u; s->patterns[0].tracks[0].steps[0].prob_2pct = 50u;
    s->patterns[0].tracks[0].steps[0].cc_mod = 4u; s->patterns[0].tracks[0].steps[0].accent = 2u;
    trk_tool_cv_pol(1);
    trk_play(); run_ticks(5); trk_stop(800);
    assert(g_trk.cv_last_tx[0] >= 12288u && g_trk.cv_last_tx[0] <= 16383u);
    trk_tool_cv_pol(2);
    trk_tool_cv_slew(2);
    trk_play(); run_ticks(20); trk_stop(850);
    assert(g_trk.cv_last_tx[0] < 8192u);

    /* 13-15. Live Pattern Reload, .MID Export & MIDI-In Step Record */
    trk_init();
    s->patterns[0].tracks[0].steps[0].active = 1u; s->patterns[0].tracks[0].steps[0].note = 60u;
    trk_pattern_snapshot();
    trk_tool_transpose(12); assert(s->patterns[0].tracks[0].steps[0].note == 72u);
    trk_pattern_reload(); assert(s->patterns[0].tracks[0].steps[0].note == 60u);
    static uint8_t mid_buf[4096];
    uint32_t mid_len = trk_export_mid(mid_buf, sizeof(mid_buf));
    assert(mid_len > 30u && mid_buf[0] == 'M' && mid_buf[1] == 'T' && mid_buf[2] == 'h' && mid_buf[3] == 'd');
    g_trk.sel_step = 0u; s->patterns[0].tracks[0].scale = 1u; trk_tool_step_rec(1);
    trk_midi_rx_note(61u, 100u); /* C#4 snapped to C4 in C Major, advances sel_step to 1 */
    assert(s->patterns[0].tracks[0].steps[0].active == 1u && s->patterns[0].tracks[0].steps[0].note == 60u && g_trk.sel_step == 1u);
    trk_tool_step_rec(0);

    /* 16. Secret C64 / CHIPTRK Easter Egg (Name + Konami Code) */
    trk_init(); assert(g_trk.c64_unlocked == 0u);
    assert(trk_easter_egg_name("CHIPTRK.TRK") == 1u && g_trk.c64_unlocked == 1u && g_trk.ui_theme == 3u);
    g_trk.c64_unlocked = 0u; g_trk.ui_theme = 1u;
    uint8_t kseq[8] = {0,0,1,1,2,3,2,3};
    for (int i = 0; i < 8; i++) trk_easter_egg_konami(kseq[i]);
    assert(g_trk.c64_unlocked == 1u && g_trk.ui_theme == 3u);

    /* 17. Stress Tests: Note-Off Balance, Corrupt File Guard, Ext Clock Slave & Endurance */
    trk_init();
    s->patterns[0].tracks[0].steps[0].active = 1u; s->patterns[0].tracks[0].steps[0].note = 60u; s->patterns[0].tracks[0].steps[0].prob_2pct = 50u;
    s->patterns[0].tracks[0].steps[1].active = 1u; s->patterns[0].tracks[0].steps[1].tie = 1u;
    reset_cnt(); trk_play(); run_ticks(40); trk_stop(900);
    assert(g_n_on == g_n_off && g_n_on >= 1u);
    uint8_t bad[8] = {0xFF, 0x00, 0x13, 0x37, 0, 0, 0, 0};
    assert(trk_deserialize_song(bad, sizeof(bad)) == 0 && trk_deserialize_song(NULL, 0) == 0);
    trk_init(); trk_play();
    for (uint32_t p = 0; p < 24u; p++) trk_midi_rx_realtime(0xF8u, 1000u + p * 20u);
    assert(g_trk.ext_clk_active == 1u && g_trk.ext_clk_pulses == 24u);
    for (uint32_t tk = 0; tk < 2000u; tk++) trk_tick(512u, 44100u);
    trk_stop(50000); assert(g_trk.playing == 0u);

    /* 18. v2.5.2 Suite: 64-Pat TRK4, Logic Tracks, Scale Turing, 4-CC Macro, Scene Rnd, Vel & Aftertouch */
    assert(TRK_PATTERNS_MAX == 64u && TRK_CHAIN_MAX == 64u);
    trk_init();
    s->patterns[63].tracks[0].steps[0].active = 1u; s->patterns[63].tracks[0].steps[0].note = 79u; s->patterns[63].tracks[0].steps[0].prob_2pct = 50u;
    static uint8_t trk4_buf[32768];
    uint32_t trk4_len = trk_serialize_song(trk4_buf, sizeof(trk4_buf));
    assert(trk4_len > 20u && trk4_buf[0] == 'T' && trk4_buf[1] == 'R' && trk4_buf[2] == 'K' && trk4_buf[3] == '4');
    trk_init();
    assert(trk_deserialize_song(trk4_buf, trk4_len) == 1 && s->patterns[63].tracks[0].steps[0].note == 79u);

    /* Logic Tracks: T03 = XOR(T01, T02) triggers when T01=1 & T02=0, muted when AND(T01, T02) */
    trk_init();
    s->active_tracks = 3u;
    s->patterns[0].tracks[0].steps[0].active = 1u; s->patterns[0].tracks[0].steps[0].note = 36u; s->patterns[0].tracks[0].steps[0].prob_2pct = 50u;
    s->patterns[0].tracks[1].steps[0].active = 0u;
    s->patterns[0].tracks[2].root_note = 67u;
    trk_tool_logic(3u, 0u, 1u); /* sel_track=0 först, byt till track 2 */
    g_trk.sel_track = 2u; trk_tool_logic(3u, 0u, 1u); /* XOR(T01, T02) */
    reset_cnt(); trk_play(); trk_tick(1u, 44100u); trk_stop(100);
    assert(g_n_on == 2u); /* T01 + T03(XOR) */
    trk_tool_logic(1u, 0u, 1u); /* AND(T01, T02) -> T03 ska tystas */
    reset_cnt(); trk_play(); trk_tick(1u, 44100u); trk_stop(200);
    assert(g_n_on == 1u); /* Endast T01 */

    /* Scale-Aware Turing Mutation (C Major) */
    trk_init(); g_trk.turing_scale_step = 1u;
    s->patterns[0].tracks[0].scale = 1u; s->patterns[0].tracks[0].root_note = 60u; s->patterns[0].tracks[0].turing_lock = 0u;
    s->patterns[0].tracks[0].steps[0].active = 1u; s->patterns[0].tracks[0].steps[0].note = 60u; s->patterns[0].tracks[0].steps[0].prob_2pct = 50u;
    trk_play(); run_ticks(80); trk_stop(300);
    uint8_t mn = s->patterns[0].tracks[0].steps[0].note;
    assert(mn == trk_snap_to_scale(mn, 60u, 1u));

    /* 4-CC Macro Knob & Live Scene Randomizer */
    trk_init(); s->active_tracks = 4u;
    reset_cnt(); trk_tool_macro(127u);
    assert(g_trk.macro_val == 127u && g_cc_any == 16u && g_cc74 == 4u);
    for (int r = 0; r < 25; r++) {
        trk_scene_randomize();
        uint8_t act = 0u;
        for (uint8_t t = 0u; t < 4u; t++) if (!s->patterns[0].tracks[t].mute) act++;
        assert(act >= 3u && (!s->patterns[0].tracks[0].mute || !s->patterns[0].tracks[1].mute));
    }

    /* True Per-Step Velocity (MIDI-In Rec) & Channel Aftertouch (0xD0) */
    trk_init(); g_trk.sel_track = 0u; g_trk.sel_step = 0u;
    trk_tool_step_rec(1); trk_midi_rx_note(64u, 77u); trk_tool_step_rec(0);
    assert(g_trk.step_vel[0][0] == 77u);
    reset_cnt(); trk_play(); trk_tick(1u, 44100u); trk_stop(400);
    assert(g_last_vel == 77u);

    trk_init(); s->patterns[0].tracks[0].type = TRK_TYPE_CVMOD; g_trk.aftertouch_out[0] = 1u;
    s->patterns[0].tracks[0].steps[0].active = 1u; s->patterns[0].tracks[0].steps[0].cc_mod = 3u; s->patterns[0].tracks[0].steps[0].prob_2pct = 50u;
    reset_cnt(); trk_play(); trk_tick(1u, 44100u); trk_stop(500);
    assert(g_at >= 1u);

    /* Note-Preview Toggle (ON vs OFF) */
    trk_init(); s->patterns[0].tracks[0].steps[0].active = 1u; s->patterns[0].tracks[0].steps[0].note = 65u;
    g_trk.note_preview = 1u; reset_cnt(); trk_preview_cursor(); assert(g_n_on == 1u && g_last_note == 65u);
    g_trk.note_preview = 0u; reset_cnt(); trk_preview_cursor(); assert(g_n_on == 0u);

    /* Mute Scenes Morphing (gradual 2 tracks/bar transition) */
    trk_init();
    s->mute_scenes[0] = 0x000Fu; /* Scene 1: mute T01..T04 */
    for (uint8_t k = 0u; k < 4u; k++) s->patterns[0].tracks[k].mute = 0u;
    trk_scene_morph_start(0u);
    assert(g_trk.morph_target_scene == 1u);
    trk_play();
    for (uint32_t tk = 0u; tk < 400u && g_trk.morph_target_scene != 0u; tk++) trk_tick(512u, 44100u);
    trk_stop(600);
    assert(g_trk.morph_target_scene == 0u);
    for (uint8_t k = 0u; k < 4u; k++) assert(s->patterns[0].tracks[k].mute == 1u);

    printf("ALL 49/49 RUNTIME ENGINE, v2.5.2 EURORACK & STRESS TESTS PASSED!\n");
    return 0;
}
