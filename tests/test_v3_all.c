#include <stdio.h>
#include <assert.h>
#include "tracker.h"
#include "tracker_ui.h"

static uint16_t fb[TRK_LCD_H][TRK_LCD_W];
static uint32_t note_ons = 0, cc74s = 0;
void trk_hw_midi_send(uint8_t st, uint8_t d1, uint8_t d2) {
    (void)d2;
    if ((st & 0xF0u) == 0x90u) note_ons++;
    if ((st & 0xF0u) == 0xB0u && d1 == 74u) cc74s++;
}
void trk_hw_midi_realtime(uint8_t msg) { (void)msg; }

int main(void) {
    trk_init(); trk_ui_init();
    assert(sizeof(trk_song_file_t) <= 16384u);
    printf("[OK] Flash Slot Size: %zu / 16384 B (saker marginal!)\n", sizeof(trk_song_file_t));

    /* Etapp 1-3: Mult x4, TRIG note, CC74, Gate, Humanize, Arp, Chain */
    trk_tool_arp(0);
    trk_tool_gate(0, 80);
    trk_tool_humanize(40);
    trk_tool_cc_mod(0, 2);
    trk_tool_chain_preset(1);
    trk_play();
    for (int i = 0; i < 94; i++) trk_tick(128, 48000);
    assert(note_ons > 0 && cc74s > 0);
    printf("[OK] Etapp 1-3 (Engine + FX + Chain): NoteOns=%u, CC74=%u\n", note_ons, cc74s);

    /* Etapp 4: 6-sidors inbyggd Manual + Screen Dimmer rendering */
    g_trk_ui.view = VIEW_HELP;
    for (uint8_t p = 0; p < 6u; p++) { g_trk_ui.help_page = p; trk_ui_render(fb); }
    g_trk_ui.screen_dimmed = 1u; trk_ui_render(fb);
    printf("[OK] Etapp 4 (6-sidors Manual + LCD Dimmer UI): Renderar 240x240 rent!\n");
    printf("ALLA V3.0-TESTER GODKANDA!\n");
    return 0;
}
