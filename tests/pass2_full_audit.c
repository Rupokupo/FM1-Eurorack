#include "../firmware/src/tracker.h"
#include <stdio.h>
#include <string.h>
#include <assert.h>

static int cnt_note_on = 0, cnt_note_off = 0, cnt_cc65_on = 0, cnt_cc65_off = 0;

void trk_hw_midi_send(uint8_t status, uint8_t d1, uint8_t d2) {
    uint8_t st = status & 0xF0u;
    if (st == 0x90u) cnt_note_on++;
    else if (st == 0x80u) cnt_note_off++;
    else if (st == 0xB0u && d1 == 65u) { if (d2 >= 64u) cnt_cc65_on++; else cnt_cc65_off++; }
}

int main(int argc, char **argv) {
    const char *dl_dir = (argc > 1) ? argv[1] : ".";
    char path_trk[512], path_log[512];
    snprintf(path_trk, sizeof(path_trk), "%s/AAA001_v2.TRK", dl_dir);
    snprintf(path_log, sizeof(path_log), "%s/song_audit_v8.txt", dl_dir);

    FILE *log = fopen(path_log, "w");
    fprintf(log, "=== M-VAVE FM-1 PASS 2 FULL REVISION ===\n");

    /* 1. Skapa en 4-spårs låt med udda längder, dividers, Glide, Ratchet, Prob & Swing */
    trk_init();
    trk_song_file_t *s = &g_trk.slot_a;
    s->bpm = 135u;
    trk_set_active_tracks(4u);

    /* Spår 1: NOTE-melodi med Glide (CC 65) + Ratchet + Probability + Scale Lock Minor */
    s->patterns[0].tracks[0].type = TRK_TYPE_NOTE;
    s->patterns[0].tracks[0].length = 7u; /* Udda 7-stegs takt! */
    s->patterns[0].tracks[0].scale = TRK_SCALE_MINOR;
    g_trk.sel_track = 0; g_trk.sel_step = 0; trk_input_key(0, 1); /* C4 */
    g_trk.sel_step = 2; trk_input_key(7, 1); trk_tool_glide(2, 1); /* G4 med Glide~ */
    g_trk.sel_step = 4; trk_input_key(10, 1); trk_tool_ratchet(4, 3); /* A#4 med Ratchet x3 */
    g_trk.sel_step = 6; trk_input_key(12, 1); trk_tool_probability(6, 75, 0); /* C5 med 75% prob */

    /* Spår 2: TRIG Kitaro-trummor med 5 steg & Euclidean */
    g_trk.sel_track = 1;
    s->patterns[0].tracks[1].type = TRK_TYPE_TRIG;
    trk_tool_euclidean(3, 5, 36);

    /* Spår 3: CLK med udda Clock Divider (/3 triol) */
    g_trk.sel_track = 2;
    s->patterns[0].tracks[2].type = TRK_TYPE_CLK;
    s->patterns[0].tracks[2].clk_div = trk_step_clk_div(2, 1); /* 2 -> 3 */
    assert(s->patterns[0].tracks[2].clk_div == 3u);

    /* Spår 4: CLK med udda Clock Divider (/5) + Global Swing 60% */
    s->patterns[0].tracks[3].type = TRK_TYPE_CLK;
    s->patterns[0].tracks[3].clk_div = trk_step_clk_div(4, 1); /* 4 -> 5 */
    assert(s->patterns[0].tracks[3].clk_div == 5u);
    trk_tool_swing(60u);
    fprintf(log, "[OK] 1. Låt byggd: BPM=%u, Swing=%u%%, Trk1 Len=%u, Divs=/%u & /%u\n",
            s->bpm, s->swing, s->patterns[0].tracks[0].length,
            s->patterns[0].tracks[2].clk_div, s->patterns[0].tracks[3].clk_div);

    /* 2. Spara till disk & testa kollisionsskydd AAA001 -> AAA002 -> AAA003 */
    static uint8_t buf[sizeof(trk_song_file_t)];
    size_t sz = trk_serialize_song(buf, sizeof(buf));
    assert(sz == sizeof(trk_song_file_t));
    FILE *f = fopen(path_trk, "wb"); fwrite(buf, 1, sz, f); fclose(f);

    char n1[9], n2[9];
    assert(trk_next_version_name("AAA001", n1) && strcmp(n1, "AAA002") == 0);
    assert(trk_next_version_name("AAA999", n2) && strcmp(n2, "AAB001") == 0);
    char n3[9]; assert(trk_next_song_name("AAA001", n3) && strcmp(n3, "AAB001") == 0);
    fprintf(log, "[OK] 2. Sparad (%zu B) + Kollisionsskydd verifierat (AAA001->%s, AAA999->%s)\n", sz, n1, n2);

    /* 3. Ladda tillbaka till SLOT B (som omdöpt fil KITARO01), ändra Transpose & lägg till Glide */
    trk_switch_slot(1u);
    assert(trk_deserialize_song(buf, sz) == 1);
    strcpy(g_trk.slot_b.name, "KITARO01");
    g_trk.sel_track = 0;
    trk_tool_transpose(5);
    trk_tool_glide(6, 1);
    assert(g_trk.slot_b.patterns[0].tracks[0].steps[2].glide == 1u);
    assert(g_trk.slot_b.patterns[0].tracks[0].steps[6].glide == 1u);
    assert(g_trk.slot_b.patterns[0].tracks[0].steps[4].ratchet == 3u);
    fprintf(log, "[OK] 3. Laddad till SLOT B (%s), transponerad +5 ST & uppdaterad\n", g_trk.slot_b.name);

    /* 4. Kör 4 sekunders realtids-MIDI-uppspelning + MIDI Panic */
    trk_play();
    for (int ms = 0; ms < 4000; ms += 10) trk_tick(441u, 44100u);
    trk_midi_panic();
    assert(g_trk.playing == 0u);
    assert(cnt_note_on > 10 && cnt_cc65_on > 0 && cnt_cc65_off > 0);
    fprintf(log, "[OK] 4. Realtids-MIDI: NoteOn=%d, NoteOff=%d, GlideCC65_ON=%d, GlideCC65_OFF=%d, PanicStop=OK\n",
            cnt_note_on, cnt_note_off, cnt_cc65_on, cnt_cc65_off);
    fclose(log);

    printf("ALLT GODKÄNT! NoteOn=%d, NoteOff=%d, CC65_ON=%d, CC65_OFF=%d\n",
           cnt_note_on, cnt_note_off, cnt_cc65_on, cnt_cc65_off);
    return 0;
}
