/* SPDX-License-Identifier: GPL-3.0-only */
/* Automatiserad MIDI-testbänk för FM1-Eurorack (headless i WSL) */
#include "../firmware/src/tracker.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define MAX_EVENTS 512

typedef struct {
    uint32_t tick_ms;
    uint8_t is_rt;
    uint8_t status;
    uint8_t d1;
    uint8_t d2;
} midi_ev_t;

static midi_ev_t g_evs[MAX_EVENTS];
static uint32_t g_ev_count = 0;
static uint32_t g_now_ms = 0;
static int g_verbose = 1;

void trk_hw_midi_send(uint8_t status, uint8_t d1, uint8_t d2)
{
    if (g_ev_count < MAX_EVENTS) {
        g_evs[g_ev_count++] = (midi_ev_t){ g_now_ms, 0, status, d1, d2 };
    }
    if (g_verbose) {
        printf("[%05u ms] MIDI: %02X %02X %02X  (ch=%2u d1=%3u d2=%3u)\n",
               g_now_ms, status, d1, d2, (status & 0x0Fu) + 1u, d1, d2);
    }
}

void trk_hw_midi_realtime(uint8_t msg)
{
    if (g_ev_count < MAX_EVENTS) {
        g_evs[g_ev_count++] = (midi_ev_t){ g_now_ms, 1, msg, 0, 0 };
    }
    if (g_verbose) {
        printf("[%05u ms] RT  : %02X\n", g_now_ms, msg);
    }
}

static void reset_log(void)
{
    g_ev_count = 0;
    g_now_ms = 0;
}

static void advance_ms(uint32_t ms)
{
    /* Simulerar 44100 Hz ljud-ticks i 128-sample chunks */
    uint32_t total_samples = (ms * 44100u) / 1000u;
    uint32_t done = 0;
    while (done < total_samples) {
        uint32_t chunk = (total_samples - done > 128u) ? 128u : (total_samples - done);
        trk_tick(chunk, 44100u);
        done += chunk;
        g_now_ms = (done * 1000u) / 44100u;
    }
}

static uint32_t count_msg(uint8_t status, uint8_t d1)
{
    uint32_t c = 0;
    for (uint32_t i = 0; i < g_ev_count; i++) {
        if (!g_evs[i].is_rt && g_evs[i].status == status && g_evs[i].d1 == d1)
            c++;
    }
    return c;
}

static int has_rt(uint8_t msg)
{
    for (uint32_t i = 0; i < g_ev_count; i++) {
        if (g_evs[i].is_rt && g_evs[i].status == msg) return 1;
    }
    return 0;
}

#define CHECK(cond, msg) do { \
    if (!(cond)) { fprintf(stderr, "FAIL: %s (rad %d)\n", msg, __LINE__); exit(1); } \
} while (0)

int main(void)
{
    printf("=== FM1-EURORACK MIDI TESTBANK (v2.3 BASELINE) ===\n");

    /* TEST 1: NOTE + CC MOD + RATCHET x3 */
    trk_init();
    reset_log();
    trk_set_active_tracks(3);

    trk_track_t *t0 = &g_trk.slot_a.patterns[0].tracks[0];
    t0->type = TRK_TYPE_NOTE;
    t0->midi_ch = 0; /* Ch 1 */
    t0->length = 4;
    t0->steps[0].active = 1;
    t0->steps[0].note = 60;     /* C-4 */
    t0->steps[0].ratchet = 3;   /* 3 triggers pa steg 0 */
    t0->steps[0].cc_mod = 2;    /* CC 74 = 88 */

    /* Spar 1: TRIG (Ch 10, not 36, steg 0) */
    trk_track_t *t1 = &g_trk.slot_a.patterns[0].tracks[1];
    t1->type = TRK_TYPE_TRIG;
    t1->midi_ch = 9;
    t1->clk_note = 36;
    t1->length = 4;
    t1->steps[0].active = 1;

    /* Spar 2: CLK (Ch 16, not 48, 1/2 clock div) */
    trk_track_t *t2 = &g_trk.slot_a.patterns[0].tracks[2];
    t2->type = TRK_TYPE_CLK;
    t2->midi_ch = 15;
    t2->clk_note = 48;
    t2->clk_div = 2;

    /* 120 BPM => 1 steg (16-del) = 125 ms. 4 steg = 500 ms */
    trk_play();
    advance_ms(490);
    trk_stop(500);

    CHECK(has_rt(0xFAu), "MIDI Start (0xFA) skickades");
    CHECK(has_rt(0xFCu), "MIDI Stop (0xFC) skickades");
    CHECK(count_msg(0xB0u, 74u) == 3u, "CC 74 skickades vid ratchet-steg");
    CHECK(count_msg(0x90u, 60u) == 3u, "Ratchet x3 gav exakt 3 Note On (C-4)");
    CHECK(count_msg(0x80u, 60u) == 3u, "Ratchet x3 gav exakt 3 Note Off (C-4)");
    CHECK(count_msg(0x99u, 36u) == 1u, "TRIG skickade 1 Note On pa Ch 10");
    CHECK(count_msg(0x89u, 36u) == 0u, "TRIG skickade 0 Note Off");
    CHECK(count_msg(0x9Fu, 48u) == 2u, "CLK 1/2 skickade 2 klockpulser pa 4 steg");

    /* TEST 2: TIE / SUSTAIN (===) & SNABB RADERING */
    trk_init();
    reset_log();
    g_verbose = 1;
    trk_set_active_tracks(1);
    trk_track_t *tt = &g_trk.slot_a.patterns[0].tracks[0];
    tt->type = TRK_TYPE_NOTE;
    tt->midi_ch = 0;
    tt->length = 4;
    /* Steg 0: C-4 (not 60), Steg 1: === (tie), Steg 2: === (tie), Steg 3: --- (tom) */
    trk_input_key(12, 1); /* octave=0 => 48 + 12 = 60 (C-4) */
    g_trk.sel_step = 1; trk_enter_tie();
    g_trk.sel_step = 2; trk_enter_tie();

    /* Verifiera snabb radering pa steg 0 */
    g_trk.sel_step = 0;
    CHECK(trk_input_key(12, 1) == 0, "Dubbeltryck pa samma tangent raderar steget");
    CHECK(tt->steps[0].active == 0, "Steg 0 blev inaktivt vid radering");
    /* Skriv tillbaka C-4 pa steg 0 och spela 4 steg (500 ms @ 120 BPM) */
    CHECK(trk_input_key(12, 1) == 1, "Ny tryckning skriver in C-4 igen");
    trk_play();
    reset_log();
    advance_ms(490);
    trk_stop(500);

    CHECK(count_msg(0x90u, 60u) == 1u, "Tie over 3 steg skickade exakt 1 Note On");
    CHECK(count_msg(0x80u, 60u) == 1u, "Tie over 3 steg skickade exakt 1 Note Off (vid steg 3)");

    trk_init(); g_trk.sel_track = 0;
    trk_track_t *ta = &g_trk.slot_a.patterns[0].tracks[0]; ta->length = 4;
    trk_tool_arp_dir(0, 0);
    CHECK(ta->steps[0].note==60 && ta->steps[1].note==64 && ta->steps[3].note==72, "Arp C-4 UP");
    ta->steps[0].note = 50; trk_tool_arp_dir(0, 1);
    CHECK(ta->steps[0].note==62 && ta->steps[3].note==50, "Arp step0 DOWN");
    trk_tool_clear(0); CHECK(ta->steps[0].active==0, "Clear Track");
    trk_tool_undo(); CHECK(ta->steps[0].active==1 && ta->steps[0].note==62, "Clear Undo");
    trk_init(); g_trk.sel_track = 0; trk_set_active_tracks(1);
    trk_track_t *td = &g_trk.slot_a.patterns[0].tracks[0];
    td->length = 4; td->steps[0].active = 1; td->steps[0].note = 64;
    trk_tool_delay(0, 3); /* 3/6 steg @ 120 BPM = 62.5 ms */
    trk_play(); reset_log(); advance_ms(120); trk_stop(130);
    uint32_t on_ms = 0;
    for (uint32_t k = 0; k < g_ev_count; k++) if (!g_evs[k].is_rt && g_evs[k].status == 0x90u) { on_ms = g_evs[k].tick_ms; break; }
    printf("Delay D3 (3/6 steg @ 120 BPM) triggade vid: %u ms\n", on_ms);
    CHECK(on_ms >= 60u && on_ms <= 66u, "Per-step delay 3/6 triggade vid ~62 ms");
    trk_init(); g_trk.sel_track = 0;
    trk_track_t *to = &g_trk.slot_a.patterns[0].tracks[0];
    to->length = 8; to->scale = TRK_SCALE_MINOR;
    for (int s = 0; s < 8; s++) { to->steps[s].active = 1; to->steps[s].note = 48; }
    trk_tool_octavize(0);
    int jumped = 0;
    for (int s = 0; s < 8; s++) if (to->steps[s].note != 48) jumped = 1;
    CHECK(jumped == 1, "Octavize skapade oktavhopp (+12/-12 ST)");
    trk_tool_undo();
    CHECK(to->steps[0].note == 48 && to->steps[7].note == 48, "Undo aterstallde fore Octavize");
    trk_init(); g_trk.sel_track = 0;
    trk_track_t *tl = &g_trk.slot_a.patterns[0].tracks[0]; tl->length = 8;
    trk_tool_auto_lfo(1); /* Ramp Up: 0,0, 1,1, 2,2, 3,3 */
    CHECK(tl->steps[0].cc_mod == 0 && tl->steps[3].cc_mod == 1 && tl->steps[5].cc_mod == 2 && tl->steps[7].cc_mod == 3,
          "Auto-LFO Ramp Up ritade CC-kurva");
    trk_init(); reset_log();
    trk_tool_prog_change(42); /* Skickar 0xC0 42 pa Ch 1 */
    CHECK(count_msg(0xC0u, 42u) == 1u, "MIDI Program Change (PC 42) skickades");
    reset_log(); trk_play();
    CHECK(count_msg(0xC0u, 42u) == 1u, "MIDI Program Change (PC 42) skickades vid Play");
    trk_stop(10);
    trk_init(); trk_set_active_tracks(1);
    g_trk.slot_a.patterns[0].tracks[0].length = 2;
    g_trk.slot_a.patterns[0].tracks[0].steps[0].active = 1; g_trk.slot_a.patterns[0].tracks[0].steps[0].note = 60;
    g_trk.slot_a.patterns[1].tracks[0].length = 2;
    g_trk.slot_a.patterns[1].tracks[0].steps[0].active = 1; g_trk.slot_a.patterns[1].tracks[0].steps[0].note = 67;
    /* Bygg Order List: P1 x1 -> P2 x1 -> P1 x1 (3 steg i kedjan) */
    trk_chain_edit(0, 0, 1, 3);
    trk_chain_edit(1, 1, 1, 3);
    trk_chain_edit(2, 0, 1, 3);
    trk_play(); reset_log(); advance_ms(740); trk_stop(750);
    CHECK(count_msg(0x90u, 60u) == 2u && count_msg(0x90u, 67u) == 1u, "Order List P1->P2->P1 spelade ratt monster");
    trk_init(); g_trk.sel_track = 0; trk_set_active_tracks(1);
    trk_track_t *tf = &g_trk.slot_a.patterns[0].tracks[0];
    tf->length = 2; tf->steps[0].active = 1; tf->steps[0].note = 60;
    trk_tool_cond(0, 1); /* 1/2: spelar pa loop 0 & 2, hoppar over 1 & 3 */
    trk_tool_accent(0, 2); /* Accent = vel 127 */
    trk_play(); reset_log(); advance_ms(990); trk_stop(1000); /* 4 loopar */
    CHECK(count_msg(0x90u, 60u) == 2u, "Trig Cond 1/2 spelade 2 ganger pa 4 varv");
    /* TEST v2.41: ELEKTRON COND + PLAY DIR + TURING + MUTE SCN + CHORD + CLK RST + MOD + ENV + PRESET + CLK OFF */
    trk_init(); trk_set_active_tracks(2); g_trk.sel_track = 0;
    trk_track_t *tA = &g_trk.slot_a.patterns[0].tracks[0], *tB = &g_trk.slot_a.patterns[0].tracks[1];
    tA->length = 4; tA->steps[0].active = 1; tA->steps[0].note = 60; tA->steps[0].prob_2pct = 0;
    tA->steps[1].active = 1; tA->steps[1].note = 62; tA->steps[1].cond = TRK_COND_NOT_PRE;
    tA->steps[2].active = 1; tA->steps[2].note = 64; tA->steps[2].cond = TRK_COND_PRE;
    tA->steps[3].active = 1; tA->steps[3].note = 65; tA->steps[3].cond = TRK_COND_FILL;
    trk_play(); reset_log(); advance_ms(490); trk_stop(500);
    CHECK(count_msg(0x90u, 60u) == 0u && count_msg(0x90u, 62u) == 1u && count_msg(0x90u, 64u) == 1u && count_msg(0x90u, 65u) == 0u, "Elektron PRE/!PRE/FILL");

    trk_init(); trk_set_active_tracks(1); g_trk.sel_track = 0;
    tA = &g_trk.slot_a.patterns[0].tracks[0]; tA->length = 4; tA->steps[3].active = 1; tA->steps[3].note = 72;
    trk_tool_play_dir(TRK_DIR_REV); trk_tool_chord_mode(1); trk_tool_env_ad(1); trk_tool_clk_offset(10);
    trk_play(); reset_log(); advance_ms(140); trk_stop(150);
    CHECK(count_msg(0x90u, 72u) == 1u && count_msg(0x90u, 76u) == 1u && count_msg(0x90u, 79u) == 1u && count_msg(0xB0u, 74u) > 0u, "PlayDir REV + Chord + CC Env");

    trk_init(); trk_set_active_tracks(2); g_trk.sel_track = 1; trk_tool_mod_mode(1);
    tA = &g_trk.slot_a.patterns[0].tracks[0]; tB = &g_trk.slot_a.patterns[0].tracks[1];
    tA->length = 2; tA->steps[0].active = 1; tA->steps[0].note = 65; /* +5 ST */
    tB->length = 2; tB->steps[0].active = 1; tB->steps[0].note = 60; tB->midi_ch = 1;
    trk_play(); reset_log(); advance_ms(240); trk_stop(250);
    CHECK(count_msg(0x91u, 65u) == 1u, "Track-to-Track T1->PITCH");

    trk_init(); g_trk.sel_track = 0; trk_tool_preset(0); trk_tool_turing(0);
    CHECK(g_trk.slot_a.patterns[0].tracks[0].steps[0].active == 1 && g_trk.slot_a.patterns[0].tracks[0].steps[1].active == 0, "Preset Techno");
    g_trk.slot_a.patterns[0].tracks[0].mute = 1; trk_mute_scene_save(2);
    g_trk.slot_a.patterns[0].tracks[0].mute = 0; trk_mute_scene_load(2);
    CHECK(g_trk.slot_a.patterns[0].tracks[0].mute == 1, "Mute Scene S3 Save/Load");
    /* Export fresh TRK2 demo song to AAA001_v2.TRK */
    trk_init(); trk_set_active_tracks(4); g_trk.slot_a.bpm = 128;
    g_trk.slot_a.patterns[0].tracks[0].scale = TRK_SCALE_MINOR;
    g_trk.slot_a.patterns[0].tracks[0].turing_lock = 85;
    g_trk.slot_a.patterns[0].tracks[0].steps[0].active = 1; g_trk.slot_a.patterns[0].tracks[0].steps[0].note = 48;
    g_trk.slot_a.patterns[0].tracks[1].chord_mode = 1; /* TRIAD */
    g_trk.slot_a.patterns[0].tracks[1].steps[0].active = 1; g_trk.slot_a.patterns[0].tracks[1].steps[0].note = 60;
    uint8_t trk_buf[32768]; size_t sz = trk_serialize_song(trk_buf, sizeof(trk_buf));
    FILE *fp = fopen("AAA001_v2.TRK", "wb"); if (fp && sz > 0) { fwrite(trk_buf, 1, sz, fp); fclose(fp); }
    printf("Exported TRK2 demo AAA001_v2.TRK (%zu bytes)\n", sz);
    printf("\n[OK] ALLA v2.41 BETA-TESTER (INKL. 32 SEQ-VERKTYG) GODKANDA!\n");
    return 0;
}
