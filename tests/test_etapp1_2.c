#include <stdio.h>
#include <assert.h>
#include "tracker.h"
#include "tracker_ui.h"

static uint32_t note_on_cnt = 0;
static uint8_t saw_trig_38 = 0;
void trk_hw_midi_send(uint8_t st, uint8_t d1, uint8_t d2) {
    (void)d2;
    if ((st & 0xF0u) == 0x90u) { note_on_cnt++; if (d1 == 38) saw_trig_38 = 1; }
}
void trk_hw_midi_realtime(uint8_t msg) { (void)msg; }

int main(void) {
    trk_init(); trk_ui_init();
    trk_song_file_t *s = &g_trk.slot_a;

    /* 1. Clock Multiplier x4 (132) + Custom TRIG Note (38) */
    s->active_tracks = 2;
    s->patterns[0].tracks[0].type = TRK_TYPE_CLK;
    s->patterns[0].tracks[0].clk_div = 132;
    s->patterns[0].tracks[1].type = TRK_TYPE_TRIG;
    s->patterns[0].tracks[1].clk_note = 38;
    s->patterns[0].tracks[1].steps[0].active = 1;
    s->patterns[0].tracks[1].steps[0].note = 72;
    trk_play(); for (int b = 0; b < 94; b++) trk_tick(128, 48000);
    assert(note_on_cnt >= 4 && saw_trig_38 == 1);
    printf("[OK] 1-2: Clock Mult x4 + Custom TRIG Note (%u) OK!\n", 38);

    /* 3. Track Mute + 4. Momentary Fill */
    trk_stop(100); note_on_cnt = 0;
    s->patterns[0].tracks[0].mute = 1; s->patterns[0].tracks[1].mute = 1;
    trk_play(); for (int b = 0; b < 94; b++) trk_tick(128, 48000);
    assert(note_on_cnt == 0);
    s->patterns[0].tracks[1].mute = 0; s->patterns[0].tracks[1].steps[0].active = 0;
    g_trk.momentary_fill = 1; trk_tick(12000, 48000);
    assert(note_on_cnt > 0); g_trk.momentary_fill = 0;
    printf("[OK] 3-4: Track Mute + Momentary Fill OK!\n");

    /* 5. Copy/Paste Pattern + Live Pattern Queue */
    trk_stop(200); g_trk.sel_pattern = 0; trk_copy_pattern();
    g_trk.sel_pattern = 1; trk_paste_pattern();
    assert(s->patterns[1].tracks[1].clk_note == 38);
    g_trk.sel_pattern = 0; s->patterns[0].tracks[0].length = 4;
    trk_queue_pattern(1); trk_play();
    for (int i = 0; i < 6; i++) trk_tick(6000, 48000);
    assert(g_trk.sel_pattern == 1);
    printf("[OK] 5: Copy/Paste Pattern + Live Pattern Queue OK!\n");

    /* 6. External MIDI Clock Sync */
    trk_midi_rx_realtime(0xFA, 1000); trk_midi_rx_realtime(0xF8, 1015); trk_midi_rx_realtime(0xF8, 1030);
    assert(g_trk.ext_clk_active == 1 && s->bpm == 166);
    printf("[OK] 6: External MIDI Clock Sync (%u BPM) OK!\n", s->bpm);
    printf("ALLA TESTER GODKANDA!\n");
    return 0;
}
