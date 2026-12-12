#include "../firmware/src/tracker.h"
#include <stdio.h>
#include <string.h>

static FILE *g_log = NULL;
static uint32_t g_sample_time = 0;

void trk_hw_midi_send(uint8_t status, uint8_t d1, uint8_t d2)
{
    if (g_log)
        fprintf(g_log, "[t=%06u] MIDI: %02X %02X %02X (Ch=%02u Note=%03u Vel=%03u)\n",
                g_sample_time, status, d1, d2, (status & 0x0Fu) + 1u, d1, d2);
}

void trk_hw_midi_realtime(uint8_t msg)
{
    if (g_log)
        fprintf(g_log, "[t=%06u] RT  : %02X\n", g_sample_time, msg);
}

static void dump_pattern_grid(FILE *f)
{
    trk_pattern_t *pat = &g_trk.slot_a.patterns[0];
    fprintf(f, "\n--- RUTNAT EFTER ALLA 10 VERKTYG (16 STEG) ---\n");
    fprintf(f, "ROW | T1(NOTE)   | T2(TRIG/50%%)| T3(FILL/UNDO)| T4(CLK /4)\n");
    for (int r = 0; r < 16; r++) {
        fprintf(f, "%03d | ", r + 1);
        for (int t = 0; t < 4; t++) {
            trk_step_t *st = &pat->tracks[t].steps[r];
            if (t == 3) fprintf(f, "CLK/4      | ");
            else if (st->active) fprintf(f, "N:%03d R%u P%03u| ", st->note, st->ratchet, st->probability);
            else fprintf(f, "---        | ");
        }
        fprintf(f, "\n");
    }
    fprintf(f, "---------------------------------------------\n\n");
}

int main(void)
{
    g_log = fopen("/mnt/c/Users/urban/Downloads/song_audit_log.txt", "w");
    if (!g_log) return 1;

    fprintf(g_log, "=== KOMPLETT LAT- & VERKTYGSREVISION (FM-1 TRACKER) ===\n");
    trk_init();
    trk_set_active_tracks(4);

    /* SPAR 1: Melodi -> Scale Lock (Dorisk) + Transpose(+12) + Reverse + Ratchet(x3) */
    g_trk.sel_track = 0;
    g_trk.slot_a.patterns[0].tracks[0].type = TRK_TYPE_NOTE;
    g_trk.slot_a.patterns[0].tracks[0].midi_ch = 0;
    g_trk.slot_a.patterns[0].tracks[0].scale = TRK_SCALE_DORIAN;
    g_trk.slot_a.patterns[0].tracks[0].steps[0].note = 48; /* C3 */
    g_trk.slot_a.patterns[0].tracks[0].steps[0].active = 1;
    g_trk.slot_a.patterns[0].tracks[0].steps[4].note = 55; /* G3 */
    g_trk.slot_a.patterns[0].tracks[0].steps[4].active = 1;
    trk_tool_transpose(12);      /* Verktyg 1: Transpose -> C4 & G4 */
    trk_tool_reverse();          /* Verktyg 9: Reverse -> flyttar till slutet */
    trk_tool_ratchet(15, 3);     /* Verktyg 7: Ratchet x3 pa sista steget */

    /* SPAR 2: Kitaro Trummor (TRIG) -> Euclidean(5/16) + Rotate(+1) + Probability(50%) */
    g_trk.sel_track = 1;
    g_trk.slot_a.patterns[0].tracks[1].type = TRK_TYPE_TRIG;
    g_trk.slot_a.patterns[0].tracks[1].midi_ch = 9; /* Ch 10 */
    trk_tool_euclidean(5, 16, 36); /* Verktyg 3: Euclidean */
    trk_tool_rotate(1);            /* Verktyg 2: Rotate */
    trk_tool_probability(0, 50, 1);/* Verktyg 5: Probability 50% pa alla steg */

    /* SPAR 3: Fill(/4) + Invert + Undo */
    g_trk.sel_track = 2;
    g_trk.slot_a.patterns[0].tracks[2].type = TRK_TYPE_NOTE;
    g_trk.slot_a.patterns[0].tracks[2].midi_ch = 1; /* Ch 2 */
    trk_tool_fill(4, 62);          /* Verktyg 4: Fill var 4:e med D4 (62) */
    trk_tool_invert();             /* Testar Invert */
    trk_tool_undo();               /* Verktyg 10: Undo -> aterstaller Fill! */

    /* SPAR 4: Analog Klocka (CLK) /4 + Global Swing 65% */
    g_trk.slot_a.patterns[0].tracks[3].type = TRK_TYPE_CLK;
    g_trk.slot_a.patterns[0].tracks[3].midi_ch = 15; /* Ch 16 */
    g_trk.slot_a.patterns[0].tracks[3].clk_div = 4;
    trk_tool_swing(65);            /* Verktyg 8: Swing 65% */

    /* Skriv ut rutnatet fore uppspelning */
    dump_pattern_grid(g_log);

    /* Spela upp 2 takter (32 steg @ 120 BPM, 44100 Hz) */
    fprintf(g_log, "=== MIDI-UTGANG UNDER 2 TAKTER ===\n");
    trk_play();
    for (int i = 0; i < 1380; i++) {
        g_sample_time += 128;
        trk_tick(128, 44100);
    }
    trk_stop(1000);

    fprintf(g_log, "=== REVISION SLUT ===\n");
    fclose(g_log);
    printf("Klart! Bifoga song_audit_log.txt fran din Windows Downloads-mapp.\n");
    return 0;
}
