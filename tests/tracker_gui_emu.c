#include <SDL2/SDL.h>
#include "../firmware/src/tracker.h"
#include "../firmware/src/tracker_ui.h"
#include <stdio.h>
#include <string.h>

static trk_song_file_t emu_flash[TRK_FLASH_SLOTS];

void trk_hw_midi_send(uint8_t status, uint8_t d1, uint8_t d2)
{
    uint8_t st = status & 0xF0u;
    if (st == 0xB0u)
        printf("MIDI CC : Ch %u CC %u = %u (Glide %s)\n", (status & 0x0Fu) + 1u, d1, d2, d2 ? "ON" : "OFF");
    else
        printf("MIDI OUT: %02X %02X %02X (Ch %u Note %u Vel %u)\n",
               status, d1, d2, (status & 0x0Fu) + 1u, d1, d2);
}

void trk_hw_midi_realtime(uint8_t msg) { (void)msg; }

static uint32_t rgb565_to_888(uint16_t c)
{
    uint32_t r = ((c >> 11) & 0x1Fu) * 255u / 31u;
    uint32_t g = ((c >> 5) & 0x3Fu) * 255u / 63u;
    uint32_t b = (c & 0x1Fu) * 255u / 31u;
    return 0xFF000000u | (r << 16) | (g << 8) | b;
}

static void emu_scan_flash(void)
{
    for (uint8_t i = 0; i < TRK_FLASH_SLOTS; i++) {
        g_trk_ui.flash_valid[i] = trk_validate_header(&emu_flash[i], sizeof(trk_song_file_t)) ? 1u : 0u;
        if (g_trk_ui.flash_valid[i]) {
            memcpy(g_trk_ui.flash_names[i], emu_flash[i].name, 8);
            g_trk_ui.flash_names[i][8] = '\0';
        } else memset(g_trk_ui.flash_names[i], 0, 9);
    }
}

static int emu_name_exists(const char *nm) {
    for (uint8_t i = 0; i < TRK_FLASH_SLOTS; i++)
        if (g_trk_ui.flash_valid[i] && memcmp(g_trk_ui.flash_names[i], nm, 6) == 0) return 1;
    return 0;
}
static uint8_t emu_free_slot(uint8_t fb) {
    for (uint8_t i = 0; i < TRK_FLASH_SLOTS; i++) if (!g_trk_ui.flash_valid[i]) return i;
    return fb % TRK_FLASH_SLOTS;
}
static void emu_prep_save(uint8_t mode, trk_song_file_t *s) {
    emu_scan_flash();
    uint8_t ri = g_trk.active_slot ? 1u : 0u;
    char c[9]; memcpy(c, s->name, 9);
    uint8_t t = g_trk_ui.flash_slot_sel % TRK_FLASH_SLOTS;
    if (mode == 1 && g_trk_ui.loaded_slot[ri] >= 0) t = (uint8_t)g_trk_ui.loaded_slot[ri];
    else if (mode == 2) { int g=999; do { if(!trk_next_version_name(c,c)) break; } while(emu_name_exists(c) && g-->0); t = emu_free_slot(t); }
    else if (mode == 3) { int g=999; do { trk_next_song_name(c,c); } while(emu_name_exists(c) && g-->0); t = emu_free_slot(t); }
    g_trk_ui.confirm_save_mode = mode; g_trk_ui.confirm_target_slot = t; memcpy(g_trk_ui.confirm_name, c, 9);
    snprintf(g_trk_ui.status_msg, 31, "SAVE %.6s #%02u? [ENTER]", c, t + 1u);
}
static void emu_exec_save(trk_song_file_t *s) {
    uint8_t t = g_trk_ui.confirm_target_slot % TRK_FLASH_SLOTS, ri = g_trk.active_slot ? 1u : 0u;
    memcpy(s->name, g_trk_ui.confirm_name, 9); s->magic[0]='T'; s->magic[1]='R'; s->magic[2]='K'; s->magic[3]='1'; emu_flash[t] = *s;
    g_trk_ui.flash_slot_sel = t; g_trk_ui.confirm_save_mode = 0; g_trk_ui.loaded_slot[ri] = (int8_t)t;
    emu_scan_flash(); snprintf(g_trk_ui.status_msg, 31, "SAVED #%02u %.6s", t + 1u, s->name);
    g_trk_ui.view = VIEW_TRACKER;
}
int main(void)
{
    static uint16_t fb[TRK_LCD_H][TRK_LCD_W];
    static uint32_t argb[TRK_LCD_H * TRK_LCD_W];
    trk_init();
    trk_ui_init();
    g_trk_ui.tool_val[0] = 12; g_trk_ui.tool_val[1] = 1; g_trk_ui.tool_val[2] = 5;
    g_trk_ui.tool_val[3] = 2;  g_trk_ui.tool_val[4] = 75; g_trk_ui.tool_val[5] = 0;
    g_trk_ui.tool_val[6] = 3;  g_trk_ui.tool_val[7] = 60; g_trk_ui.tool_val[10] = 1;
    snprintf(g_trk_ui.status_msg, 31, "1:TOOL 2:FILE 3:DIV -/+:BPM");
    trk_tool_euclidean(5, 16, 60);

    SDL_Init(SDL_INIT_VIDEO | SDL_INIT_TIMER);
    SDL_Window *win = SDL_CreateWindow("FM-1 Tracker (Pass 2)",
        SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED, 720, 720, SDL_WINDOW_SHOWN);
    SDL_Renderer *ren = SDL_CreateRenderer(win, -1, SDL_RENDERER_ACCELERATED | SDL_RENDERER_PRESENTVSYNC);
    SDL_Texture *tex = SDL_CreateTexture(ren, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STREAMING, TRK_LCD_W, TRK_LCD_H);

    int running = 1;
    uint32_t last_ms = SDL_GetTicks();
    while (running) {
        SDL_Event e;
        trk_song_file_t *s = g_trk.active_slot ? &g_trk.slot_b : &g_trk.slot_a;
        trk_track_t *tr = &s->patterns[g_trk.sel_pattern].tracks[g_trk.sel_track];

        while (SDL_PollEvent(&e)) {
            if (e.type == SDL_QUIT) running = 0;
            if (e.type == SDL_KEYDOWN) {
                SDL_Scancode sc = e.key.keysym.scancode;
                int shift = (e.key.keysym.mod & KMOD_SHIFT) != 0;
                if (g_trk_ui.confirm_save_mode != 0) {
                    if (sc == SDL_SCANCODE_RETURN) { emu_exec_save(s); continue; }
                    g_trk_ui.confirm_save_mode = 0; snprintf(g_trk_ui.status_msg, 31, "SAVE CANCELLED"); continue;
                }
                if (sc == SDL_SCANCODE_ESCAPE) running = 0;
                else if (sc == SDL_SCANCODE_1)
                    g_trk_ui.view = (g_trk_ui.view == VIEW_TOOLS) ? VIEW_TRACKER : VIEW_TOOLS;
                else if (sc == SDL_SCANCODE_2) {
                    if (g_trk_ui.view == VIEW_FILES) g_trk_ui.view = VIEW_TRACKER;
                    else { emu_scan_flash(); g_trk_ui.view = VIEW_FILES; }
                } else if (g_trk_ui.view == VIEW_TOOLS) {
                    int idx = g_trk_ui.tool_sel;
                    if (sc == SDL_SCANCODE_UP && idx > 0) g_trk_ui.tool_sel--;
                    else if (sc == SDL_SCANCODE_DOWN && idx < 15) g_trk_ui.tool_sel++;
                    else if (sc == SDL_SCANCODE_LEFT || sc == SDL_SCANCODE_RIGHT) {
                        int d = (sc == SDL_SCANCODE_RIGHT) ? 1 : -1;
                        int v = g_trk_ui.tool_val[idx] + d;
                        if (idx == 0) g_trk_ui.tool_val[0] = (int8_t)(v < -24 ? -24 : (v > 24 ? 24 : v));
                        else if (idx == 1) g_trk_ui.tool_val[1] = (int8_t)d;
                        else if (idx == 2) g_trk_ui.tool_val[2] = (int8_t)(v < 1 ? 1 : (v > 16 ? 16 : v));
                        else if (idx == 3) g_trk_ui.tool_val[3] = (int8_t)(v < 1 ? 1 : (v > 16 ? 16 : v));
                        else if (idx == 4) { v = g_trk_ui.tool_val[4] + d * 5; g_trk_ui.tool_val[4] = (int8_t)(v < 0 ? 0 : (v > 100 ? 100 : v)); }
                        else if (idx == 5) g_trk_ui.tool_val[5] = (int8_t)((v + 70) % 7);
                        else if (idx == 6) g_trk_ui.tool_val[6] = (int8_t)(v < 1 ? 1 : (v > 4 ? 4 : v));
                        else if (idx == 7) g_trk_ui.tool_val[7] = (int8_t)(v < 50 ? 50 : (v > 75 ? 75 : v));
                        else if (idx == 8 || idx == 10) g_trk_ui.tool_val[idx] = (int8_t)(v & 1);
                    } else if (sc == SDL_SCANCODE_RETURN) {
                        int8_t v = g_trk_ui.tool_val[idx];
                        switch (idx) {
                            case 0: trk_tool_transpose(v); break;
                            case 1: trk_tool_rotate(v); break;
                            case 2: trk_tool_euclidean((uint8_t)v, tr->length, 60); break;
                            case 3: trk_tool_fill((uint8_t)v, 60); break;
                            case 4: trk_tool_probability(g_trk.sel_step, (uint8_t)v, 0); break;
                            case 5: tr->scale = (uint8_t)v; trk_tool_transpose(0); break;
                            case 6: trk_tool_ratchet(g_trk.sel_step, (uint8_t)v); break;
                            case 7: trk_tool_swing((uint8_t)v); break;
                            case 8: if (v) trk_tool_invert(); else trk_tool_reverse(); break;
                            case 9: trk_tool_undo(); break;
                            case 10: trk_tool_glide(g_trk.sel_step, (uint8_t)v); break; case 11: trk_tool_gate(g_trk.sel_step, (uint8_t)(v < 10 ? 50 : v)); break; case 12: trk_tool_humanize((uint8_t)v); break; case 13: trk_tool_cc_mod(g_trk.sel_step, (uint8_t)v); break; case 14: trk_tool_arp((uint8_t)v); break; case 15: trk_tool_chain_preset((uint8_t)v); break;
                        }
                        g_trk_ui.view = VIEW_TRACKER;
                        snprintf(g_trk_ui.status_msg, 31, "TOOL %d APPLIED", idx + 1);
                    }
                } else if (g_trk_ui.view == VIEW_HELP) { g_trk_ui.help_page = (uint8_t)((g_trk_ui.help_page + 1u) % 6u); } else if (g_trk_ui.view == VIEW_FILES) {
                    if (sc == SDL_SCANCODE_UP) g_trk_ui.file_sel = (uint8_t)((g_trk_ui.file_sel + 10u) % 11u);
                    else if (sc == SDL_SCANCODE_DOWN) g_trk_ui.file_sel = (uint8_t)((g_trk_ui.file_sel + 1u) % 11u);
                    else if (sc == SDL_SCANCODE_LEFT) g_trk_ui.flash_slot_sel = (uint8_t)((g_trk_ui.flash_slot_sel + 31u) % TRK_FLASH_SLOTS);
                    else if (sc == SDL_SCANCODE_RIGHT) g_trk_ui.flash_slot_sel = (uint8_t)((g_trk_ui.flash_slot_sel + 1u) % TRK_FLASH_SLOTS);
                    else if (sc == SDL_SCANCODE_RETURN) {
                        uint8_t sl = g_trk_ui.flash_slot_sel % TRK_FLASH_SLOTS;
                        if (g_trk_ui.file_sel == 0) {
                            if (g_trk_ui.flash_valid[sl]) { *s = emu_flash[sl]; g_trk_ui.loaded_slot[g_trk.active_slot?1:0] = (int8_t)sl; snprintf(g_trk_ui.status_msg, 31, "LOADED %s", s->name); }
                            else snprintf(g_trk_ui.status_msg, 31, "LOAD FAILED");
                            g_trk_ui.view = VIEW_TRACKER;
                        } else if (g_trk_ui.file_sel == 1) emu_prep_save(1, s);
                        else if (g_trk_ui.file_sel == 2) emu_prep_save(2, s);
                        else if (g_trk_ui.file_sel == 3) emu_prep_save(3, s);
                        else if (g_trk_ui.file_sel == 4) { trk_switch_slot(!g_trk.active_slot); g_trk_ui.view = VIEW_TRACKER; }
                        else if (g_trk_ui.file_sel == 5) { trk_copy_track(); snprintf(g_trk_ui.status_msg, 31, "TRACK COPIED"); g_trk_ui.view = VIEW_TRACKER; }
                        else if (g_trk_ui.file_sel == 6) { trk_paste_track(); snprintf(g_trk_ui.status_msg, 31, "TRACK PASTED"); g_trk_ui.view = VIEW_TRACKER; }
                        else if (g_trk_ui.file_sel == 7) { trk_copy_pattern(); snprintf(g_trk_ui.status_msg, 31, "PATTERN COPIED"); g_trk_ui.view = VIEW_TRACKER; }
                        else if (g_trk_ui.file_sel == 8) { trk_paste_pattern(); snprintf(g_trk_ui.status_msg, 31, "PATTERN PASTED"); g_trk_ui.view = VIEW_TRACKER; }
                        else if (g_trk_ui.file_sel == 9) { uint8_t nx = (uint8_t)((g_trk.sel_pattern + 1u) % TRK_PATTERNS_MAX); trk_queue_pattern(nx); snprintf(g_trk_ui.status_msg, 31, "QUEUED PAT P%u", nx + 1u); g_trk_ui.view = VIEW_TRACKER; }
                        else if (g_trk_ui.file_sel == 10) { g_trk_ui.help_page = 0u; g_trk_ui.view = VIEW_HELP; }
                    }
                } else {
                    static const SDL_Scancode KEYS[7] = {SDL_SCANCODE_Z,SDL_SCANCODE_X,SDL_SCANCODE_C,SDL_SCANCODE_V,SDL_SCANCODE_B,SDL_SCANCODE_N,SDL_SCANCODE_M};
                    static const uint8_t SEMI[7] = {0,2,4,5,7,9,11};
                    for (int k = 0; k < 7; k++) if (sc == KEYS[k]) trk_input_key(SEMI[k], 1);
                    if (sc == SDL_SCANCODE_UP) g_trk.sel_step = (g_trk.sel_step == 0) ? 127 : g_trk.sel_step - 1;
                    else if (sc == SDL_SCANCODE_DOWN) g_trk.sel_step = (g_trk.sel_step + 1) % 128;
                    else if (sc == SDL_SCANCODE_LEFT && g_trk.sel_track > 0) g_trk.sel_track--;
                    else if (sc == SDL_SCANCODE_RIGHT && g_trk.sel_track + 1 < s->active_tracks) g_trk.sel_track++;
                    else if (sc == SDL_SCANCODE_BACKSPACE) { tr->steps[g_trk.sel_step].active = 0; tr->steps[g_trk.sel_step].glide = 0; tr->steps[g_trk.sel_step].ratchet = 1; tr->steps[g_trk.sel_step].probability = 100; }
                    else if (sc == SDL_SCANCODE_SPACE) { if (g_trk.playing) trk_stop(SDL_GetTicks()); else trk_play(); }
                    else if (sc == SDL_SCANCODE_P) { trk_midi_panic(); snprintf(g_trk_ui.status_msg, 31, "MIDI PANIC"); }
                    else if (sc == SDL_SCANCODE_T) { tr->type = (tr->type + 1) % 3; }
                    else if (sc == SDL_SCANCODE_3) { tr->clk_div = trk_step_clk_div(tr->clk_div, 1); snprintf(g_trk_ui.status_msg, 31, "CLK DIV 1/%u", tr->clk_div); }
                    else if (sc == SDL_SCANCODE_4) { tr->length = (tr->length + 16u <= 128u) ? tr->length + 16u : 16u; }
                    else if (sc == SDL_SCANCODE_7) { tr->length = tr->length > 1u ? tr->length - 1u : 128u; snprintf(g_trk_ui.status_msg, 31, "LEN: %u STEPS", tr->length); }
                    else if (sc == SDL_SCANCODE_8) { tr->length = tr->length < 128u ? tr->length + 1u : 1u; snprintf(g_trk_ui.status_msg, 31, "LEN: %u STEPS", tr->length); }
                    else if (sc == SDL_SCANCODE_F1 && g_trk.octave > -2) { g_trk.octave--; snprintf(g_trk_ui.status_msg, 31, "OCTAVE %d", g_trk.octave); }
                    else if (sc == SDL_SCANCODE_F2 && g_trk.octave < 4) { g_trk.octave++; snprintf(g_trk_ui.status_msg, 31, "OCTAVE +%d", g_trk.octave); }
                    else if (sc == SDL_SCANCODE_5) trk_set_active_tracks(s->active_tracks + 1);
                    else if (sc == SDL_SCANCODE_6) trk_set_active_tracks(s->active_tracks - 1);
                    else if (sc == SDL_SCANCODE_TAB) trk_switch_slot(!g_trk.active_slot);
                    else if (sc == SDL_SCANCODE_MINUS || sc == SDL_SCANCODE_SLASH || sc == SDL_SCANCODE_KP_MINUS || sc == SDL_SCANCODE_EQUALS || sc == SDL_SCANCODE_RIGHTBRACKET || sc == SDL_SCANCODE_KP_PLUS) {
                        int up = (sc == SDL_SCANCODE_EQUALS || sc == SDL_SCANCODE_RIGHTBRACKET || sc == SDL_SCANCODE_KP_PLUS);
                        int d = (up ? 1 : -1) * (shift ? 5 : 1);
                        int nb = (int)s->bpm + d;
                        s->bpm = (uint16_t)(nb < 40 ? 40 : (nb > 240 ? 240 : nb));
                        snprintf(g_trk_ui.status_msg, 31, "BPM: %u", s->bpm);
                    }
                }
            }
        }
        uint32_t now = SDL_GetTicks();
        uint32_t dt = now - last_ms;
        if (dt > 0) { trk_tick((dt * 44100u) / 1000u, 44100u); last_ms = now; }
        trk_ui_render(fb);
        for (int i = 0; i < TRK_LCD_W * TRK_LCD_H; i++) argb[i] = rgb565_to_888((&fb[0][0])[i]);
        SDL_UpdateTexture(tex, NULL, argb, TRK_LCD_W * 4);
        SDL_RenderClear(ren); SDL_RenderCopy(ren, tex, NULL, NULL); SDL_RenderPresent(ren);
        SDL_Delay(16);
    }
    SDL_Quit();
    return 0;
}
