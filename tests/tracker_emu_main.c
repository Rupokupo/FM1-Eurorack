#include "../firmware/src/tracker.h"
#include <stdio.h>
#include <string.h>

static FILE *g_log = NULL;
static uint32_t g_tick_ms = 0;

void trk_hw_midi_send(uint8_t status, uint8_t d1, uint8_t d2)
{
    if (g_log)
        fprintf(g_log, "[%05u] MIDI: %02X %02X %02X (ch=%u note=%u vel=%u)\n",
                g_tick_ms, status, d1, d2, (status & 0x0Fu) + 1u, d1, d2);
}

void trk_hw_midi_realtime(uint8_t msg)
{
    if (g_log)
        fprintf(g_log, "[%05u] RT  : %02X\n", g_tick_ms, msg);
}

int main(void)
{
    static uint8_t file_buf[sizeof(trk_song_file_t)];
    char next_name[9];
    uint32_t i;

    g_log = fopen("/mnt/c/Users/urban/Downloads/emu_midi_log.txt", "w");
    if (!g_log) return 1;

    fprintf(g_log, "=== START EMU_TEST_MODE VERIFIERING ===\n");
    fprintf(g_log, "Storlek pa trk_song_file_t: %zu bytes\n", sizeof(trk_song_file_t));
    trk_init();

    /* 1. Dynamiskt antal spar (1..16) & spartyper NOTE / TRIG / CLK */
    trk_set_active_tracks(6);
    g_trk.slot_a.patterns[0].tracks[0].type = TRK_TYPE_NOTE;
    g_trk.slot_a.patterns[0].tracks[0].midi_ch = 0;  /* Ch 1 */
    g_trk.slot_a.patterns[0].tracks[1].type = TRK_TYPE_TRIG; /* Kitaro trumma: ingen Note Off */
    g_trk.slot_a.patterns[0].tracks[1].midi_ch = 9;  /* Ch 10 */
    g_trk.slot_a.patterns[0].tracks[2].type = TRK_TYPE_CLK;  /* Analog klockpuls */
    g_trk.slot_a.patterns[0].tracks[2].midi_ch = 15; /* Ch 16 */
    g_trk.slot_a.patterns[0].tracks[2].clk_div = 2;  /* 1/2 clock divider */

    /* 2. Euclidean Rhythm + Scale Lock (Dorisk) + Ratchet x3 + Swing 62% */
    g_trk.sel_track = 0;
    g_trk.slot_a.patterns[0].tracks[0].scale = TRK_SCALE_DORIAN;
    trk_tool_euclidean(5, 8, 61);
    trk_tool_ratchet(0, 3);
    trk_tool_swing(62);

    g_trk.sel_track = 1;
    trk_tool_fill(4, 36);

    /* 3. SLOT A/B + Copy/Paste + Transpose + Undo */
    g_trk.sel_track = 0;
    trk_copy_track();
    trk_switch_slot(1);
    trk_set_active_tracks(4);
    trk_paste_track();
    trk_tool_transpose(12);
    trk_tool_undo();
    trk_switch_slot(0);

    /* 4. Kor sekvensern i 1 takt (16 steg @ 120 BPM, 44100 Hz) */
    trk_play();
    for (i = 0; i < 690; i++) {
        g_tick_ms += 128;
        trk_tick(128, 44100);
    }

    /* 5. Vanlig Stop + Dubbeltryck STOP (MIDI Panic) */
    trk_stop(1000);
    trk_stop(1200);

    /* 6. Save As (AAA001 -> AAA002) & dumpa .TRK-fil med TRK1-header */
    if (trk_next_version_name(g_trk.slot_a.name, next_name))
        strcpy(g_trk.slot_a.name, next_name);

    size_t written = trk_serialize_song(file_buf, sizeof(file_buf));
    FILE *f_trk = fopen("/mnt/c/Users/urban/Downloads/AAA002.TRK", "wb");
    if (f_trk && written > 0) {
        fwrite(file_buf, 1, written, f_trk);
        fclose(f_trk);
    }

    fprintf(g_log, "=== KLAR: Sparade %s (%zu bytes, header=%.4s) ===\n",
            g_trk.slot_a.name, written, file_buf);
    fclose(g_log);
    return 0;
}
