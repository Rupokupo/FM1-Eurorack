#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>
#include <unistd.h>
#include <dlfcn.h>
#include "tracker.h"

#define SDL_INIT_VIDEO 0x00000020u
#define SDL_INIT_GAMECONTROLLER 0x00002000u
#define SDL_WINDOW_SHOWN 0x00000004u
#define SDL_RENDERER_ACCELERATED 0x00000002u
#define SDL_RENDERER_PRESENTVSYNC 0x00000004u
#define SDL_QUIT 0x100u
#define SDL_KEYDOWN 0x300u
#define SDL_KEYUP 0x301u
#define SDL_CONTROLLERAXISMOTION 0x650u
#define SDL_CONTROLLERBUTTONDOWN 0x651u
#define SDL_CONTROLLERBUTTONUP 0x652u

typedef struct { int x, y, w, h; } SDL_Rect;
typedef union {
    uint32_t type;
    struct { uint32_t type, timestamp, windowID; uint8_t state, repeat, p2, p3; struct { int scancode, sym; uint16_t mod; uint32_t u; } keysym; } key;
    struct { uint32_t type, timestamp; int32_t which; uint8_t button, state, p1, p2; } cbutton;
    struct { uint32_t type, timestamp; int32_t which; uint8_t axis, p1, p2, p3; int16_t value; } caxis;
    uint8_t pad[64];
} SDL_Event;

static int (*pSDL_Init)(uint32_t);
static void (*pSDL_Quit)(void);
static void* (*pSDL_CreateWindow)(const char*, int, int, int, int, uint32_t);
static void* (*pSDL_CreateRenderer)(void*, int, uint32_t);
static int (*pSDL_RenderSetLogicalSize)(void*, int, int);
static int (*pSDL_SetRenderDrawColor)(void*, uint8_t, uint8_t, uint8_t, uint8_t);
static int (*pSDL_RenderFillRect)(void*, const SDL_Rect*);
static int (*pSDL_RenderDrawRect)(void*, const SDL_Rect*);
static void (*pSDL_RenderPresent)(void*);
static int (*pSDL_PollEvent)(SDL_Event*);
static uint32_t (*pSDL_GetTicks)(void);
static void (*pSDL_Delay)(uint32_t);
static int (*pSDL_NumJoysticks)(void);
static int (*pSDL_IsGameController)(int);
static void* (*pSDL_GameControllerOpen)(int);
static void (*pSDL_ShowCursor)(int);

static int (*psnd_rawmidi_open)(void**, void**, const char*, int);
static int (*psnd_rawmidi_close)(void*);
static ssize_t (*psnd_rawmidi_write)(void*, const void*, size_t);
static ssize_t (*psnd_rawmidi_read)(void*, void*, size_t);
static void *g_midi_out = NULL, *g_midi_in = NULL;
static uint8_t g_bank_idx = 0u;
static char g_midi_name[48] = "NONE (PLUG USB-MIDI)";
static char g_status[80] = "EUROTRK v2.5.2 Handheld / L1/R1: View / START: Play";
static int g_view = 0, g_fx_row = 0, g_file_row = 0, g_theme = 0;
static uint8_t g_last_note = 60u;

uint32_t hal_millis(void) { return pSDL_GetTicks ? pSDL_GetTicks() : 0u; }
void hal_usb_midi_send(const uint8_t *p, uint32_t n) { (void)p; (void)n; }
int hal_flash_read(uint32_t a, void *b, uint32_t l) { (void)a; memset(b, 0xFF, l); return 0; }
int hal_flash_write(uint32_t a, const void *b, uint32_t l) { (void)a; (void)b; (void)l; return 0; }
int hal_flash_erase_sector(uint32_t a) { (void)a; return 0; }

void trk_hw_midi_send(uint8_t status, uint8_t d1, uint8_t d2) {
    if (!g_midi_out || !psnd_rawmidi_write) return;
    uint8_t cmd = status & 0xF0u;
    if (cmd == 0xC0u || cmd == 0xD0u) { uint8_t b[2] = {status, (uint8_t)(d1 & 0x7Fu)}; psnd_rawmidi_write(g_midi_out, b, 2); }
    else { uint8_t b[3] = {status, (uint8_t)(d1 & 0x7Fu), (uint8_t)(d2 & 0x7Fu)}; psnd_rawmidi_write(g_midi_out, b, 3); }
}
void trk_hw_midi_realtime(uint8_t msg) { if (g_midi_out && psnd_rawmidi_write) psnd_rawmidi_write(g_midi_out, &msg, 1); }

static void rescan_alsa_midi(void) {
    if (g_midi_out && psnd_rawmidi_close) { psnd_rawmidi_close(g_midi_out); g_midi_out = NULL; }
    if (g_midi_in && psnd_rawmidi_close) { psnd_rawmidi_close(g_midi_in); g_midi_in = NULL; }
    strcpy(g_midi_name, "NONE (PLUG USB-MIDI)");
    if (!psnd_rawmidi_open) return;
    for (int c = 0; c < 8; c++) for (int d = 0; d < 4; d++) {
        char node[32], dev[24]; snprintf(node, sizeof(node), "/dev/snd/midiC%dD%d", c, d); if (access(node, F_OK) != 0) continue; snprintf(dev, sizeof(dev), "hw:%d,%d", c, d);
        if (psnd_rawmidi_open(&g_midi_in, &g_midi_out, dev, 2) == 0 && g_midi_out) { snprintf(g_midi_name, sizeof(g_midi_name), "ALSA USB-MIDI I/O (%s)", dev); return; }
        if (psnd_rawmidi_open(NULL, &g_midi_out, dev, 2) == 0 && g_midi_out) {
            snprintf(g_midi_name, sizeof(g_midi_name), "ALSA USB-MIDI (%s)", dev); return;
        }
    }
}

static const uint8_t FONT8[64][8] = {
    {0,0,0,0,0,0,0,0},{0x18,0x18,0x18,0x18,0x18,0,0x18,0},{0x66,0x66,0x24,0,0,0,0,0},{0x36,0x7F,0x36,0x36,0x7F,0x36,0,0},
    {0x0C,0x3E,0x60,0x3C,0x06,0x7C,0x18,0},{0x62,0x66,0x0C,0x18,0x30,0x66,0x46,0},{0x3C,0x66,0x3C,0x38,0x67,0x66,0x3F,0},{0x18,0x18,0x30,0,0,0,0,0},
    {0x0C,0x18,0x30,0x30,0x30,0x18,0x0C,0},{0x30,0x18,0x0C,0x0C,0x0C,0x18,0x30,0},{0,0x66,0x3C,0xFF,0x3C,0x66,0,0},{0,0x18,0x18,0x7E,0x18,0x18,0,0},
    {0,0,0,0,0,0x18,0x18,0x30},{0,0,0,0x7E,0,0,0,0},{0,0,0,0,0,0x18,0x18,0},{0x02,0x06,0x0C,0x18,0x30,0x60,0x40,0},
    {0x3C,0x66,0x6E,0x76,0x66,0x66,0x3C,0},{0x18,0x38,0x18,0x18,0x18,0x18,0x7E,0},{0x3C,0x66,0x06,0x0C,0x18,0x30,0x7E,0},{0x3C,0x66,0x06,0x1C,0x06,0x66,0x3C,0},
    {0x0C,0x1C,0x3C,0x6C,0x7E,0x0C,0x0C,0},{0x7E,0x60,0x7C,0x06,0x06,0x66,0x3C,0},{0x1C,0x30,0x60,0x7C,0x66,0x66,0x3C,0},{0x7E,0x66,0x0C,0x18,0x18,0x18,0x18,0},
    {0x3C,0x66,0x66,0x3C,0x66,0x66,0x3C,0},{0x3C,0x66,0x66,0x3E,0x06,0x0C,0x38,0},{0,0x18,0x18,0,0,0x18,0x18,0},{0,0x18,0x18,0,0,0x18,0x18,0x30},
    {0x06,0x0C,0x18,0x30,0x18,0x0C,0x06,0},{0,0,0x7E,0,0x7E,0,0,0},{0x60,0x30,0x18,0x0C,0x18,0x30,0x60,0},{0x3C,0x66,0x06,0x0C,0x18,0,0x18,0},
    {0x3C,0x66,0x6E,0x6E,0x60,0x62,0x3C,0},{0x18,0x3C,0x66,0x66,0x7E,0x66,0x66,0},{0x7C,0x66,0x66,0x7C,0x66,0x66,0x7C,0},{0x3C,0x66,0x60,0x60,0x60,0x66,0x3C,0},
    {0x78,0x6C,0x66,0x66,0x66,0x6C,0x78,0},{0x7E,0x60,0x60,0x78,0x60,0x60,0x7E,0},{0x7E,0x60,0x60,0x78,0x60,0x60,0x60,0},{0x3C,0x66,0x60,0x6E,0x66,0x66,0x3E,0},
    {0x66,0x66,0x66,0x7E,0x66,0x66,0x66,0},{0x3C,0x18,0x18,0x18,0x18,0x18,0x3C,0},{0x1E,0x06,0x06,0x06,0x66,0x66,0x3C,0},{0x66,0x6C,0x78,0x70,0x78,0x6C,0x66,0},
    {0x60,0x60,0x60,0x60,0x60,0x60,0x7E,0},{0x63,0x77,0x7F,0x6B,0x63,0x63,0x63,0},{0x66,0x76,0x7E,0x7E,0x6E,0x66,0x66,0},{0x3C,0x66,0x66,0x66,0x66,0x66,0x3C,0},
    {0x7C,0x66,0x66,0x7C,0x60,0x60,0x60,0},{0x3C,0x66,0x66,0x66,0x6E,0x3C,0x06,0},{0x7C,0x66,0x66,0x7C,0x6C,0x66,0x66,0},{0x3C,0x66,0x60,0x3C,0x06,0x66,0x3C,0},
    {0x7E,0x18,0x18,0x18,0x18,0x18,0x18,0},{0x66,0x66,0x66,0x66,0x66,0x66,0x3C,0},{0x66,0x66,0x66,0x66,0x66,0x3C,0x18,0},{0x63,0x63,0x63,0x6B,0x7F,0x77,0x63,0},
    {0x66,0x66,0x3C,0x18,0x3C,0x66,0x66,0},{0x66,0x66,0x66,0x3C,0x18,0x18,0x18,0},{0x7E,0x06,0x0C,0x18,0x30,0x60,0x7E,0},{0x3C,0x30,0x30,0x30,0x30,0x30,0x3C,0},
    {0x40,0x60,0x30,0x18,0x0C,0x06,0x02,0},{0x3C,0x0C,0x0C,0x0C,0x0C,0x0C,0x3C,0},{0x18,0x3C,0x66,0,0,0,0,0},{0,0,0,0,0,0,0,0xFF}
};
static void fill_rect(void *ren, int x, int y, int w, int h, uint32_t col) {
    pSDL_SetRenderDrawColor(ren, (col>>16)&0xFF, (col>>8)&0xFF, col&0xFF, 255);
    SDL_Rect r = {x, y, w, h}; pSDL_RenderFillRect(ren, &r);
}
static void draw_rect(void *ren, int x, int y, int w, int h, uint32_t col) {
    pSDL_SetRenderDrawColor(ren, (col>>16)&0xFF, (col>>8)&0xFF, col&0xFF, 255);
    SDL_Rect r = {x, y, w, h}; pSDL_RenderDrawRect(ren, &r);
}
static void draw_str(void *ren, int x, int y, uint32_t col, const char *s) {
    pSDL_SetRenderDrawColor(ren, (col>>16)&0xFF, (col>>8)&0xFF, col&0xFF, 255);
    for (int i = 0; s[i]; i++) {
        char c = s[i]; if (c >= 'a' && c <= 'z') c -= 32; if (c < 32 || c > 95) c = '?';
        const uint8_t *g = FONT8[(int)(c - 32)];
        for (int row = 0; row < 8; row++) for (int colb = 0; colb < 8; colb++)
            if (g[row] & (0x80 >> colb)) { SDL_Rect px = {x + i * 8 + colb, y + row * 2, 1, 2}; pSDL_RenderFillRect(ren, &px); }
    }
}

static void render_ui(void *ren) {
    static const uint32_t BG[4]  = {0x12151C, 0x0B1316, 0x1A120E, 0x352879};
    static const uint32_t PNL[4] = {0x1B202B, 0x111E23, 0x261B15, 0x6C5EB5};
    static const uint32_t ACC[4] = {0x4CC9F0, 0x2EC4B6, 0xF77F00, 0xA89EFF};
    uint32_t bg = BG[g_theme & 3], pnl = PNL[g_theme & 3], acc = ACC[g_theme & 3];
    trk_song_file_t *s = g_trk.active_slot ? &g_trk.slot_b : &g_trk.slot_a;
    trk_pattern_t *pat = &s->patterns[g_trk.sel_pattern % TRK_PATTERNS_MAX];

    fill_rect(ren, 0, 0, 640, 480, bg);
    fill_rect(ren, 0, 0, 640, 28, pnl);
    char top[84];
    snprintf(top, sizeof(top), "EUROTRK 2.5.2 / P%02u/64 / %3u BPM / SWG:%u%% / %s",
             (g_trk.sel_pattern % TRK_PATTERNS_MAX) + 1u, s->bpm, s->swing,
             g_trk.playing ? (g_trk.momentary_fill ? "[FILL!]" : "[PLAY]") : "[STOP]");
    draw_str(ren, 8, 6, acc, top);

    static const char *VNAMES[5] = {"[1:TRACK]", "[2:PERF]", "[3:FX]", "[4:FILES]", "[5:HELP]"};
    for (int v = 0; v < 5; v++)
        draw_str(ren, 8 + v * 126, 32, (v == g_view) ? 0xFFE066 : 0x7A869A, VNAMES[v]);

    if (g_view == 0) {
        uint8_t base_t = (g_trk.sel_track >= 8u) ? 8u : 0u;
        uint8_t base_s = (uint8_t)((g_trk.sel_step / 16u) * 16u);
        fill_rect(ren, 4, 52, 632, 22, pnl);
        draw_str(ren, 8, 55, 0x9AA5B4, "STP");
        for (int c = 0; c < 8; c++) {
            uint8_t ti = (uint8_t)(base_t + c);
            char th[12]; snprintf(th, sizeof(th), "T%02u%c", ti + 1u, pat->tracks[ti].mute ? 'M' : ' ');
            draw_str(ren, 44 + c * 74, 55, (ti == g_trk.sel_track) ? 0xFFE066 : (pat->tracks[ti].mute ? 0x666E7A : acc), th);
        }
        static const char *NN[12] = {"C-","C#","D-","D#","E-","F-","F#","G-","G#","A-","A#","B-"};
        for (int r = 0; r < 16; r++) {
            uint8_t st_i = (uint8_t)(base_s + r);
            int y = 78 + r * 22;
            if (st_i == g_trk.sel_step) fill_rect(ren, 4, y - 1, 632, 20, 0x243044);
            char sb[8]; snprintf(sb, sizeof(sb), "%03u", st_i + 1u);
            draw_str(ren, 8, y + 2, (st_i % 4 == 0) ? 0xFFE066 : 0x8A95A5, sb);
            for (int c = 0; c < 8; c++) {
                uint8_t ti = (uint8_t)(base_t + c);
                trk_track_t *tr = &pat->tracks[ti];
                int x = 44 + c * 74;
                if (g_trk.playing && g_trk.cur_step[ti] == st_i) fill_rect(ren, x - 2, y, 68, 18, 0x1D4E3E);
                if (ti == g_trk.sel_track && st_i == g_trk.sel_step) draw_rect(ren, x - 2, y, 68, 18, 0xFFE066);
                char cell[10] = "--- ..";
                if (st_i < tr->length) {
                    trk_step_t *st = &tr->steps[st_i];
                    if (st->active) {
                        uint8_t n = st->note & 0x7Fu;
                        char fx = st->glide ? 'G' : (st->ratchet ? 'R' : (st->accent == 2u ? '!' : '.'));
                        snprintf(cell, sizeof(cell), "%s%d %c%c", NN[n % 12], (int)(n / 12) - 1, fx, st->tie ? '=' : ' ');
                    } else if (st->tie) strcpy(cell, "=== ..");
                }
                draw_str(ren, x, y + 2, (ti == g_trk.sel_track && st_i == g_trk.sel_step) ? 0xFFFFFF : 0xD8E1EC, cell);
            }
        }
    } else if (g_view == 1) {
        draw_str(ren, 8, 56, 0xFFE066, "4x4 LIVE PERFORM (A:MUTE  X:SOLO  Y:FILL  SELECT:RND SCENE)");
        for (int i = 0; i < 16; i++) {
            int col = i % 4, row = i / 4;
            int bx = 12 + col * 156, by = 82 + row * 86;
            trk_track_t *tr = &pat->tracks[i];
            fill_rect(ren, bx, by, 146, 76, tr->mute ? 0x3A2026 : pnl);
            draw_rect(ren, bx, by, 146, 76, (i == g_trk.sel_track) ? 0xFFE066 : acc);
            char l1[20], l2[20];
            snprintf(l1, sizeof(l1), "T%02d %s", i + 1, tr->mute ? "[MUTE]" : "[LIVE]");
            snprintf(l2, sizeof(l2), "STP:%03u/%03u", (g_trk.cur_step[i] % (tr->length ? tr->length : 16)) + 1u, tr->length);
            draw_str(ren, bx + 8, by + 12, (i == g_trk.sel_track) ? 0xFFE066 : 0xFFFFFF, l1);
            draw_str(ren, bx + 8, by + 40, 0xA8B5C8, l2);
        }
    } else if (g_view == 2) {
        trk_track_t *tr = &pat->tracks[g_trk.sel_track];
        static const char *TN[4] = {"NOTE","DRUM","CLK","CVMD"};
        static const char *LO[5] = {"OFF","AND","OR","XOR","NOT"};
        static const char *DR[4] = {"FWD","REV","PING","RND"};
        static const char *CH[5] = {"OFF","TRIAD","7TH","SUS4","OCT"};
        static const char *GR[5] = {"GLOBAL","50% STR","58% SWG","66% HVY","72% MPC"};
        char rows[15][64];
        snprintf(rows[0], 64, "1. TRACK MODE       : %s", TN[tr->type & 3]);
        snprintf(rows[1], 64, "2. MIDI CHANNEL     : CH %02u", (tr->midi_ch & 15u) + 1u);
        snprintf(rows[2], 64, "3. TRACK LENGTH     : %03u STEPS", tr->length);
        snprintf(rows[3], 64, "4. CLOCK DIV / MULT : %u", tr->clk_div ? tr->clk_div : 1u);
        snprintf(rows[4], 64, "5. PLAY DIRECTION   : %s", DR[tr->play_dir & 3]);
        snprintf(rows[5], 64, "6. SCALE / ROOT     : SCALE %u / ROOT %u", tr->scale, tr->root_note);
        snprintf(rows[6], 64, "7. CHORD / GROOVE   : %s / %s", CH[tr->chord_mode % 5], GR[tr->trk_groove % 5]);
        snprintf(rows[7], 64, "8. TURING LOCK      : %u%% (%s)", tr->turing_lock, g_trk.turing_scale_step ? "SCALE" : "JUMP");
        snprintf(rows[8], 64, "9. LOGIC GATE       : %s (T%02u & T%02u)", LO[g_trk.logic_op[g_trk.sel_track]%5], (g_trk.logic_src[g_trk.sel_track]&15)+1, ((g_trk.logic_src[g_trk.sel_track]>>4)&15)+1);
        snprintf(rows[9], 64, "10. LOGIC SOURCES   : T%02u & T%02u", (g_trk.logic_src[g_trk.sel_track]&15)+1, ((g_trk.logic_src[g_trk.sel_track]>>4)&15)+1);
        snprintf(rows[10],64, "11. AFTERTOUCH 0xD0 : %s", g_trk.aftertouch_out[g_trk.sel_track] ? "ON" : "OFF");
        snprintf(rows[11],64, "12. 4-CC MACRO KNOB : %u / 127", g_trk.macro_val);
        snprintf(rows[12],64, "13. EUCLID / LFO    : EUCLID 5/16 (L=AUTO-LFO)");
        snprintf(rows[13],64, "14. MIDI-IN STEP REC: %s", g_trk.step_rec ? "ON (USB KEYBD)" : "OFF");
        snprintf(rows[14],64, "15. USB-MIDI RESCAN : %.38s", g_midi_name);
        int start_r = (g_fx_row >= 10) ? (g_fx_row - 9) : 0;
        for (int i = 0; i < 10; i++) {
            int r = start_r + i, y = 64 + i * 36;
            if (r == g_fx_row) fill_rect(ren, 12, y - 4, 616, 28, pnl);
            draw_str(ren, 20, y + 2, (r == g_fx_row) ? 0xFFE066 : 0xDCE4EE, rows[r]);
        }
    } else if (g_view == 3) {
        char frows[8][64];
        snprintf(frows[0], 64, "1. SELECT FILE BANK : BANK%02u.TRK4 (L/R)", g_bank_idx + 1u);
        snprintf(frows[1], 64, "2. SAVE SONG TO     : BANK%02u.TRK4", g_bank_idx + 1u);
        snprintf(frows[2], 64, "3. LOAD SONG FROM   : BANK%02u.TRK4", g_bank_idx + 1u);
        snprintf(frows[3], 64, "4. SONG CHAIN       : LEN %u (A=APPEND P%02u)", s->chain_len, (g_trk.sel_pattern%64)+1u);
        snprintf(frows[4], 64, "5. LOAD DEMO PRESET : ACID TECHNO / AMEN (L/R)");
        snprintf(frows[5], 64, "6. EXPORT MIDI FILE : SONG.MID");
        snprintf(frows[6], 64, "7. MORPH MUTE SCENE : GRADUAL 2 TRKS/BAR");
        snprintf(frows[7], 64, "8. CYCLE UI THEME   : DARK / TEAL / AMBER / C64");
        for (int r = 0; r < 8; r++) {
            int y = 64 + r * 44;
            if (r == g_file_row) fill_rect(ren, 12, y - 4, 616, 32, pnl);
            draw_str(ren, 20, y + 4, (r == g_file_row) ? 0xFFE066 : 0xDCE4EE, frows[r]);
        }
    }
    else {
        const char *help[10] = {
            "ANBERNIC RG35XX H / RG40XX H - QUICK CONTROLS:",
            "D-PAD          : MOVE CURSOR (STEP / TRACK T01-T16)",
            "A (OR Z/ENTER) : WRITE OR TOGGLE NOTE / CONFIRM",
            "A + D-PAD      : PITCH +/-1 SEMITONE (U/D) OR OCTAVE (L/R)",
            "B (OR X/BKSP)  : CLEAR STEP OR SET TIE (===)",
            "X (OR C)       : CYCLE ACCENT (!) / GLIDE (G) / RATCHET (R)",
            "Y (OR V)       : NOTE AUDITION (STOP) / HOLD FILL (PLAY)",
            "L1 / R1        : SWITCH VIEW (TRACK / PERF / FX / FILES / HELP)",
            "START (SPACE)  : PLAY / STOP (SELECT+START = MIDI PANIC)",
            "RIGHT STICK Y  : LIVE 4-CC MACRO KNOB (CUTOFF/RESO/ATK/DEC)"
        };
        for (int r = 0; r < 10; r++) draw_str(ren, 12, 62 + r * 36, (r == 0) ? 0xFFE066 : 0xDCE4EE, help[r]);
    }
    fill_rect(ren, 0, 448, 640, 32, pnl);
    draw_str(ren, 8, 456, 0xFFE066, g_status);
    pSDL_RenderPresent(ren);
}
static void handle_action(int btn, int down, int a_held, int sel_held) {
    trk_song_file_t *s = g_trk.active_slot ? &g_trk.slot_b : &g_trk.slot_a;
    trk_pattern_t *pat = &s->patterns[g_trk.sel_pattern % TRK_PATTERNS_MAX];
    trk_track_t *tr = &pat->tracks[g_trk.sel_track];
    trk_step_t *st = &tr->steps[g_trk.sel_step];
    if (!down) { if (btn == 3) g_trk.momentary_fill = 0u; return; }
    if (btn == 6) { if (sel_held) { trk_stop(hal_millis()); strcpy(g_status, "PANIC / ALL NOTES OFF"); } else if (g_trk.playing) trk_stop(hal_millis()); else trk_play(); return; }
    if (btn == 9) { g_view = (g_view + 4) % 5; return; }
    if (btn == 10) { g_view = (g_view + 1) % 5; return; }
    if (btn == 4) { g_theme = (g_theme + 1) & 3; snprintf(g_status, sizeof(g_status), "Theme #%d", g_theme + 1); return; }
    if (btn == 7 || btn == 8) {
        uint8_t np = (uint8_t)((g_trk.sel_pattern + (btn == 7 ? 63u : 1u)) % TRK_PATTERNS_MAX);
        if (g_trk.playing) { g_trk.queued_pattern = np; snprintf(g_status, sizeof(g_status), "Queued Pattern P%02u (Bar Sync)", np + 1u); }
        else { g_trk.sel_pattern = np; snprintf(g_status, sizeof(g_status), "Pattern P%02u / 64", np + 1u); }
        return;
    }
    if (sel_held) {
        if (btn == 0) { trk_tool_step_rec(!g_trk.step_rec); snprintf(g_status, sizeof(g_status), "MIDI-In Step Rec: %s", g_trk.step_rec ? "ON" : "OFF"); return; }
        if (btn == 1) { trk_undo(); strcpy(g_status, "Undo!"); return; }
        if (btn == 2) { trk_tool_copy_track(); snprintf(g_status, sizeof(g_status), "Copied Track T%02u", g_trk.sel_track + 1u); return; }
        if (btn == 3) { trk_tool_paste_track(); snprintf(g_status, sizeof(g_status), "Pasted Track T%02u", g_trk.sel_track + 1u); return; }
    }
    if (g_view == 0) {
        if (a_held && (btn >= 11 && btn <= 14)) {
            if (!st->active) { st->active = 1u; st->note = g_last_note; st->prob_2pct = 50u; }
            int nn = (int)st->note + (btn == 11 ? 1 : (btn == 12 ? -1 : (btn == 14 ? 12 : -12)));
            if (nn < 24) nn = 24;
            if (nn > 108) nn = 108;
            st->note = trk_snap_to_scale((uint8_t)nn, tr->root_note, tr->scale);
            g_last_note = st->note; trk_preview_cursor(); return;
        }
        uint8_t len = tr->length ? tr->length : 16u;
        if (btn == 11) g_trk.sel_step = (uint8_t)((g_trk.sel_step + len - 1u) % len);
        else if (btn == 12) g_trk.sel_step = (uint8_t)((g_trk.sel_step + 1u) % len);
        else if (btn == 13) g_trk.sel_track = (uint8_t)((g_trk.sel_track + 15u) & 15u);
        else if (btn == 14) g_trk.sel_track = (uint8_t)((g_trk.sel_track + 1u) & 15u);
        else if (btn == 0) { trk_save_undo(); if (!st->active) { st->active = 1u; st->tie = 0u; st->note = g_last_note; st->prob_2pct = 50u; trk_preview_cursor(); } else { st->active = 0u; st->tie = 0u; } }
        else if (btn == 1) { trk_save_undo(); if (st->active) { st->active = 0u; st->tie = 1u; } else { st->active = 0u; st->tie = 0u; } }
        else if (btn == 2 && st->active) { if (st->accent == 0u) st->accent = 2u; else if (!st->glide) { st->accent = 0u; st->glide = 1u; } else if (!st->ratchet) { st->glide = 0u; st->ratchet = 2u; } else st->ratchet = 0u; }
        else if (btn == 3) { if (g_trk.playing) g_trk.momentary_fill = 1u; else trk_preview_cursor(); }
    } else if (g_view == 1) {
        if (btn == 11) g_trk.sel_track = (uint8_t)((g_trk.sel_track + 12u) & 15u);
        else if (btn == 12) g_trk.sel_track = (uint8_t)((g_trk.sel_track + 4u) & 15u);
        else if (btn == 13) g_trk.sel_track = (uint8_t)((g_trk.sel_track + 15u) & 15u);
        else if (btn == 14) g_trk.sel_track = (uint8_t)((g_trk.sel_track + 1u) & 15u);
        else if (btn == 0) pat->tracks[g_trk.sel_track].mute ^= 1u;
        else if (btn == 2) { int any_other = 0; for (int k = 0; k < 16; k++) if (k != g_trk.sel_track && !pat->tracks[k].mute) any_other = 1; for (int k = 0; k < 16; k++) pat->tracks[k].mute = (uint8_t)(any_other ? (k != g_trk.sel_track) : 0); }
        else if (btn == 3) g_trk.momentary_fill = 1u;
        else if (btn == 5) { trk_scene_randomize(); strcpy(g_status, "Randomized Live Mute Scene!"); }
    } else if (g_view == 2) {
        if (btn == 11) g_fx_row = (g_fx_row + 14) % 15;
        else if (btn == 12) g_fx_row = (g_fx_row + 1) % 15;
        else if (btn == 0 || btn == 13 || btn == 14) {
            int dir = (btn == 13) ? -1 : 1;
            if (g_fx_row == 0) tr->type = (uint8_t)((tr->type + dir + 4) % 4);
            else if (g_fx_row == 1) tr->midi_ch = (uint8_t)((tr->midi_ch + dir + 16) & 15);
            else if (g_fx_row == 2) tr->length = (uint8_t)(((int)tr->length - 1 + dir * 4 + 128) % 128 + 1);
            else if (g_fx_row == 3) tr->clk_div = trk_step_clk_div(tr->clk_div ? tr->clk_div : 1u, dir);
            else if (g_fx_row == 4) tr->play_dir = (uint8_t)((tr->play_dir + dir + 4) % 4);
            else if (g_fx_row == 5) tr->scale = (uint8_t)((tr->scale + dir + 8) % 8);
            else if (g_fx_row == 6) { if (dir < 0) tr->chord_mode = (uint8_t)((tr->chord_mode + 1u) % 5u); else tr->trk_groove = (uint8_t)((tr->trk_groove + 1u) % 5u); }
            else if (g_fx_row == 7) tr->turing_lock = (uint8_t)(((int)tr->turing_lock + dir * 10 + 110) % 110);
            else if (g_fx_row == 8) { uint8_t sc = g_trk.logic_src[g_trk.sel_track]; trk_tool_logic((uint8_t)((g_trk.logic_op[g_trk.sel_track] + 1u) % 5u), sc & 15u, (sc >> 4) & 15u); }
            else if (g_fx_row == 9) { uint8_t sc = (uint8_t)(g_trk.logic_src[g_trk.sel_track] + (dir < 0 ? 1u : 16u)); trk_tool_logic(g_trk.logic_op[g_trk.sel_track], sc & 15u, (sc >> 4) & 15u); }
            else if (g_fx_row == 10) g_trk.aftertouch_out[g_trk.sel_track] ^= 1u;
            else if (g_fx_row == 11) trk_tool_macro((uint8_t)((g_trk.macro_val + dir * 8 + 128) & 127));
            else if (g_fx_row == 12) { if (dir < 0) { trk_tool_auto_lfo(0u); strcpy(g_status, "Auto-LFO applied!"); } else { trk_tool_euclidean(5u, 16u, 0u); strcpy(g_status, "Euclidean 5/16 applied!"); } }
            else if (g_fx_row == 13) trk_tool_step_rec(!g_trk.step_rec);
            else if (g_fx_row == 14) rescan_alsa_midi();
        }
    } else {
        if (btn == 11) g_file_row = (g_file_row + 7) % 8;
        else if (btn == 12) g_file_row = (g_file_row + 1) % 8;
        else if (btn == 0 || btn == 13 || btn == 14) {
            static uint8_t fbuf[32768]; char fn[24]; snprintf(fn, sizeof(fn), "BANK%02u.TRK4", g_bank_idx + 1u);
            if (g_file_row == 0) g_bank_idx = (uint8_t)((g_bank_idx + (btn == 13 ? 15u : 1u)) & 15u);
            else if (g_file_row == 1 && btn == 0) { uint32_t n = trk_serialize_song(fbuf, sizeof(fbuf)); FILE *f = fopen(fn, "wb"); if (f && n) { fwrite(fbuf, 1, n, f); fclose(f); snprintf(g_status, sizeof(g_status), "Saved %s!", fn); } }
            else if (g_file_row == 2 && btn == 0) { FILE *f = fopen(fn, "rb"); if (f) { size_t n = fread(fbuf, 1, sizeof(fbuf), f); fclose(f); if (trk_deserialize_song(fbuf, (uint32_t)n)) snprintf(g_status, sizeof(g_status), "Loaded %s!", fn); } }
            else if (g_file_row == 3 && btn == 0 && s->chain_len < TRK_CHAIN_MAX) { s->chain[s->chain_len].pattern_idx = g_trk.sel_pattern % 64u; s->chain[s->chain_len].repeats = 1u; s->chain_len++; snprintf(g_status, sizeof(g_status), "Appended P%02u (Len %u)", (g_trk.sel_pattern%64)+1u, s->chain_len); }
            else if (g_file_row == 4) { static uint8_t pr = 0; pr = (uint8_t)((pr + (btn == 13 ? 2u : 1u)) % 3u); trk_tool_preset(pr); snprintf(g_status, sizeof(g_status), "Loaded Demo Preset #%u", pr + 1u); }
            else if (g_file_row == 5 && btn == 0) { uint32_t n = trk_export_mid(fbuf, sizeof(fbuf)); FILE *f = fopen("SONG.MID", "wb"); if (f && n) { fwrite(fbuf, 1, n, f); fclose(f); strcpy(g_status, "Exported SONG.MID!"); } }
            else if (g_file_row == 6 && btn == 0) { static uint8_t ms = 0; trk_scene_morph_start(ms); snprintf(g_status, sizeof(g_status), "Morphing -> Scene S%u", ms + 1u); ms = (uint8_t)((ms + 1u) & 7u); }
            else if (g_file_row == 7) g_theme = (g_theme + 1) & 3;
        }
    }
}
int main(void) {
    void *sdl = dlopen("libSDL2-2.0.so.0", RTLD_LAZY);
    if (!sdl) { fprintf(stderr, "Missing libSDL2-2.0.so.0\n"); return 1; }
    *(void**)(&pSDL_Init) = dlsym(sdl, "SDL_Init");
    *(void**)(&pSDL_Quit) = dlsym(sdl, "SDL_Quit");
    *(void**)(&pSDL_CreateWindow) = dlsym(sdl, "SDL_CreateWindow");
    *(void**)(&pSDL_CreateRenderer) = dlsym(sdl, "SDL_CreateRenderer");
    *(void**)(&pSDL_RenderSetLogicalSize) = dlsym(sdl, "SDL_RenderSetLogicalSize");
    *(void**)(&pSDL_SetRenderDrawColor) = dlsym(sdl, "SDL_SetRenderDrawColor");
    *(void**)(&pSDL_RenderFillRect) = dlsym(sdl, "SDL_RenderFillRect");
    *(void**)(&pSDL_RenderDrawRect) = dlsym(sdl, "SDL_RenderDrawRect");
    *(void**)(&pSDL_RenderPresent) = dlsym(sdl, "SDL_RenderPresent");
    *(void**)(&pSDL_PollEvent) = dlsym(sdl, "SDL_PollEvent");
    *(void**)(&pSDL_GetTicks) = dlsym(sdl, "SDL_GetTicks");
    *(void**)(&pSDL_Delay) = dlsym(sdl, "SDL_Delay");
    *(void**)(&pSDL_NumJoysticks) = dlsym(sdl, "SDL_NumJoysticks");
    *(void**)(&pSDL_IsGameController) = dlsym(sdl, "SDL_IsGameController");
    *(void**)(&pSDL_GameControllerOpen) = dlsym(sdl, "SDL_GameControllerOpen");
    *(void**)(&pSDL_ShowCursor) = dlsym(sdl, "SDL_ShowCursor");

    void *alsa = dlopen("libasound.so.2", RTLD_LAZY);
    if (alsa) {
        *(void**)(&psnd_rawmidi_open) = dlsym(alsa, "snd_rawmidi_open");
        *(void**)(&psnd_rawmidi_close) = dlsym(alsa, "snd_rawmidi_close");
        *(void**)(&psnd_rawmidi_write) = dlsym(alsa, "snd_rawmidi_write");
        *(void**)(&psnd_rawmidi_read) = dlsym(alsa, "snd_rawmidi_read");
    }

    pSDL_Init(SDL_INIT_VIDEO / SDL_INIT_GAMECONTROLLER);
    void *win = pSDL_CreateWindow("EUROTRK v2.5.2 Handheld (640x480)", 0x2FFF0000, 0x2FFF0000, 640, 480, SDL_WINDOW_SHOWN);
    void *ren = pSDL_CreateRenderer(win, -1, SDL_RENDERER_ACCELERATED / SDL_RENDERER_PRESENTVSYNC);
    pSDL_RenderSetLogicalSize(ren, 640, 480);
    if (pSDL_ShowCursor) pSDL_ShowCursor(0);
    for (int i = 0; i < pSDL_NumJoysticks(); i++) if (pSDL_IsGameController(i)) pSDL_GameControllerOpen(i);

    trk_init();
    rescan_alsa_midi();

    int run = 1, a_held = 0, sel_held = 0;
    uint32_t last_ms = pSDL_GetTicks();
    while (run) {
        SDL_Event ev;
        while (pSDL_PollEvent(&ev)) {
            if (ev.type == SDL_QUIT) run = 0;
            else if (ev.type == SDL_CONTROLLERBUTTONDOWN || ev.type == SDL_CONTROLLERBUTTONUP) {
                int dn = (ev.type == SDL_CONTROLLERBUTTONDOWN);
                if (ev.cbutton.button == 0) a_held = dn;
                if (ev.cbutton.button == 5) sel_held = dn;
                if (dn && ev.cbutton.button == 4 && sel_held) run = 0;
                handle_action(ev.cbutton.button, dn, a_held, sel_held);
            } else if (ev.type == SDL_CONTROLLERAXISMOTION && ev.caxis.axis == 3) {
                int v = (32767 - (int)ev.caxis.value) * 127 / 65534;
                if (v < 0) v = 0;
                if (v > 127) v = 127;
                if (abs(v - (int)g_trk.macro_val) >= 3) trk_tool_macro((uint8_t)v);
            } else if (ev.type == SDL_KEYDOWN || ev.type == SDL_KEYUP) {
                int dn = (ev.type == SDL_KEYDOWN), k = ev.key.keysym.sym, b = -1;
                if (k == 27) { if (dn) run = 0; }
                else if (k == 1073741906) b = 11;
                else if (k == 1073741905) b = 12;
                else if (k == 1073741904) b = 13;
                else if (k == 1073741903) b = 14;
                else if (k == 122 || k == 13) b = 0;
                else if (k == 120 || k == 8) b = 1;
                else if (k == 99) b = 2;
                else if (k == 118) b = 3;
                else if (k == 32) b = 6;
                else if (k == 9) b = 10;
                else if (k == 113) b = 9;
                else if (k == 114) b = 5;
                else if (k == 49) b = 7;
                else if (k == 50) b = 8;
                if (b == 0) a_held = dn;
                if (b >= 0) handle_action(b, dn, a_held, sel_held);
            }
        }
        if (g_midi_in && psnd_rawmidi_read) { uint8_t rx[64]; ssize_t nr = psnd_rawmidi_read(g_midi_in, rx, sizeof(rx)); for (ssize_t i = 0; i < nr; i++) { if (rx[i] >= 0xF8u) trk_midi_rx_realtime(rx[i], hal_millis()); else if ((rx[i] & 0xF0u) == 0x90u && i + 2 < nr && rx[i + 2] > 0u) { trk_midi_rx_note(rx[i + 1] & 0x7Fu, rx[i + 2] & 0x7Fu); g_last_note = rx[i + 1] & 0x7Fu; i += 2; } } }
        uint32_t now = pSDL_GetTicks(), dt = now - last_ms;
        last_ms = now;
        if (dt > 100u) dt = 100u;
        if (dt > 0u) trk_tick((dt * 44100u) / 1000u, 44100u);
        render_ui(ren);
        pSDL_Delay(8);
    }
    if (g_midi_out && psnd_rawmidi_close) psnd_rawmidi_close(g_midi_out);
    if (g_midi_in && psnd_rawmidi_close) psnd_rawmidi_close(g_midi_in);
    pSDL_Quit();
    return 0;
}
