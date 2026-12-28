/* SPDX-License-Identifier: GPL-3.0-only */
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <direct.h>
static int g_bank = 1, g_cpos = 0, g_cpre = 0, g_fs = 0; static WINDOWPLACEMENT g_wp = {sizeof(g_wp)};
#include <commdlg.h>
#include <mmsystem.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../firmware/src/tracker.h"

#define IDM_FILE_NEW        101
#define IDM_FILE_OPEN       102
#define IDM_FILE_SAVE       103
#define IDM_FILE_IMPORT_MID 104
#define IDM_FILE_EXIT       105
#define IDM_EDIT_UNDO       201
#define IDM_EDIT_COPY_TRK   202
#define IDM_EDIT_PASTE_TRK  203
#define IDM_EDIT_CLEAR_TRK  204
#define IDM_EDIT_CLEAR_PAT  205
#define IDM_TOOL_EUCLID     301
#define IDM_TOOL_ARP_UP     302
#define IDM_TOOL_ARP_DN     303
#define IDM_TOOL_LFO_TRI    304
#define IDM_TOOL_LFO_RAMP   305
#define IDM_TOOL_OCTAVIZE   306
#define IDM_TOOL_TRANS_UP   307
#define IDM_TOOL_TRANS_DN   308
#define IDM_TOOL_REVERSE    309
#define IDM_TOOL_INVERT     310
#define IDM_MIDI_BASE       500
#define IDM_MIDI_PANIC      599
static HMIDIOUT g_midi_out = NULL;
static int g_cur_mout = -1, g_cur_min = -1;
static HWND g_hwnd = NULL;
static HMENU g_menu_bar = NULL;
static int g_show_menu = 0;
static LARGE_INTEGER g_qpc_freq, g_qpc_last;
static char g_status[128] = "Ready - Space: Play/Stop | Z-M/Q-I: Notes | T: Tie | Del: Clear";

#define IDM_MIDI_IN_BASE 600
#define IDM_MIDI_IN_OFF  699

static HMIDIIN g_midi_in = NULL;

static void CALLBACK midi_in_cb(HMIDIIN hmi, UINT wMsg, DWORD_PTR dwInst, DWORD_PTR dwP1, DWORD_PTR dwP2) {
    (void)hmi; (void)dwInst; (void)dwP2;
    if (wMsg == MIM_DATA && g_hwnd) PostMessageA(g_hwnd, WM_APP + 1, (WPARAM)dwP1, 0);
}

static void open_midi_in(UINT dev_id, int disable) {
    if (g_midi_in) { midiInStop(g_midi_in); midiInClose(g_midi_in); g_midi_in = NULL; }
    if (disable) { snprintf(g_status, sizeof(g_status), "MIDI In: OFF"); return; }
    if (midiInOpen(&g_midi_in, dev_id, (DWORD_PTR)midi_in_cb, 0, CALLBACK_FUNCTION) == MMSYSERR_NOERROR) {
        midiInStart(g_midi_in);
        MIDIINCAPSA caps;
        if (midiInGetDevCapsA(dev_id, &caps, sizeof(caps)) == MMSYSERR_NOERROR)
            snprintf(g_status, sizeof(g_status), "MIDI In: %s", caps.szPname);
        else snprintf(g_status, sizeof(g_status), "MIDI In: Device %u", dev_id);
    } else snprintf(g_status, sizeof(g_status), "Warning: Could not open MIDI In");
}

static void handle_midi_in_msg(DWORD msg) {
    uint8_t st = (uint8_t)(msg & 0xFFu), d1 = (uint8_t)((msg >> 8) & 0x7Fu), d2 = (uint8_t)((msg >> 16) & 0x7Fu);
    if (st >= 0xF8u) { trk_midi_rx_realtime(st, GetTickCount()); return; }
    trk_midi_thru(st, d1, d2);
    if ((st & 0xF0u) == 0x90u && d2 > 0) {
        trk_song_file_t *s = g_trk.active_slot ? &g_trk.slot_b : &g_trk.slot_a;
        trk_track_t *tr = &s->patterns[g_trk.sel_pattern % TRK_PATTERNS_MAX].tracks[g_trk.sel_track];
        uint8_t note = trk_snap_to_scale(d1, tr->root_note, tr->scale);
        trk_save_undo();
        trk_step_t *ts = &tr->steps[g_trk.sel_step];
        ts->note = note; ts->active = 1u; ts->tie = 0u;
        ts->accent = (d2 >= 115) ? 2u : (d2 <= 75 ? 1u : 0u);
        trk_hw_midi_send((uint8_t)(0x90u | (tr->midi_ch & 0x0Fu)), note, d2);
        g_trk.active_note[g_trk.sel_track] = note;
        g_trk.gate_samples_left[g_trk.sel_track] = 8820u;
        trk_step_cursor(1);
    }
}

static int g_theme_mode = 1; /* 0=Bunker, 1=Grey, 2=Dark */
static void save_c64_cfg(void) { FILE *f=fopen(".eurotrk_c64","wb"); if(f){fwrite("1",1,1,f);fclose(f);} }
static void load_c64_cfg(void) { FILE *f=fopen(".eurotrk_c64","rb"); if(f){fclose(f);g_trk.c64_unlocked=1u;} }
static COLORREF thm(COLORREF bnk, COLORREF gry, COLORREF drk) { if(g_theme_mode==3) return RGB(53,40,121); return g_theme_mode==0 ? bnk : (g_theme_mode==1 ? gry : drk); }
static RECT g_chain_rc[17];
static int handle_chain_click(int x, int y, int dir) {
    POINT pt = {x, y};
    trk_song_file_t *s = g_trk.active_slot ? &g_trk.slot_b : &g_trk.slot_a;
    if (PtInRect(&g_chain_rc[0], pt)) {
        trk_save_undo();
        int nl = (int)s->chain_len + dir;
        s->chain_len = (uint8_t)(nl < 0 ? 16 : (nl > 16 ? 0 : nl));
        if (s->chain_len > 0 && s->chain[s->chain_len - 1].repeats == 0) s->chain[s->chain_len - 1].repeats = 1;
        return 1;
    }
    for (int i = 0; i < 16; i++) {
        if (PtInRect(&g_chain_rc[i + 1], pt)) {
            trk_save_undo();
            if (i >= s->chain_len) s->chain_len = (uint8_t)(i + 1);
            if (s->chain[i].repeats == 0) s->chain[i].repeats = 1;
            if (dir > 0) s->chain[i].pattern_idx = (uint8_t)((s->chain[i].pattern_idx + 1) % TRK_PATTERNS_MAX);
            else s->chain[i].repeats = (uint8_t)((s->chain[i].repeats % 8) + 1);
            return 1;
        }
    }
    return 0;
}



void trk_hw_midi_send(uint8_t status, uint8_t d1, uint8_t d2) {
    if (g_midi_out) midiOutShortMsg(g_midi_out, (DWORD)status | ((DWORD)d1 << 8) | ((DWORD)d2 << 16));
}
void trk_hw_midi_realtime(uint8_t msg) {
    if (g_midi_out) midiOutShortMsg(g_midi_out, (DWORD)msg);
}

static void open_midi_device(UINT dev_id) {
    if (g_midi_in) { midiInStop(g_midi_in); midiInClose(g_midi_in); }
    if (g_midi_out) { trk_midi_panic(); midiOutClose(g_midi_out); g_midi_out = NULL; }
    if (midiOutOpen(&g_midi_out, dev_id, 0, 0, CALLBACK_NULL) == MMSYSERR_NOERROR) {
        MIDIOUTCAPSA caps;
        if (midiOutGetDevCapsA(dev_id, &caps, sizeof(caps)) == MMSYSERR_NOERROR)
            snprintf(g_status, sizeof(g_status), "MIDI Out: %s", caps.szPname);
        else snprintf(g_status, sizeof(g_status), "MIDI Out: Microsoft MIDI Mapper");
    } else snprintf(g_status, sizeof(g_status), "Warning: Could not open MIDI device");
}

static int import_midi_file(const char *path) {
    FILE *f = fopen(path, "rb"); if (!f) return 0;
    fseek(f, 0, SEEK_END); long fsize = ftell(f); fseek(f, 0, SEEK_SET);
    if (fsize < 14 || fsize > 4 * 1024 * 1024) { fclose(f); return 0; }
    uint8_t *buf = (uint8_t *)malloc((size_t)fsize);
    if (!buf) { fclose(f); return 0; }
    fread(buf, 1, (size_t)fsize, f); fclose(f);
    int pats = trk_import_mid(buf, (size_t)fsize); free(buf);
    if (!pats) return 0;
    snprintf(g_status, sizeof(g_status), "Imported MIDI (%u tracks, %d pat%s, %u BPM)", g_trk.slot_a.active_tracks, pats, pats > 1 ? "s (P1->P2)" : "", g_trk.slot_a.bpm);
    return 1;
}

static void do_open_trk(HWND hwnd) {
    char file[MAX_PATH] = "";
    OPENFILENAMEA ofn = {sizeof(ofn), hwnd, NULL, "EuroTRK (*.trk)\0*.trk\0All\0*.*\0", NULL, 0, 0, file, MAX_PATH};
    ofn.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST;
    if (GetOpenFileNameA(&ofn)) {
        FILE *f = fopen(file, "rb");
        if (f) {
            uint8_t *buf = (uint8_t *)malloc(sizeof(trk_song_file_t) + 64);
            size_t n = fread(buf, 1, sizeof(trk_song_file_t) + 64, f); fclose(f);
            if (trk_deserialize_song(buf, n)) snprintf(g_status, sizeof(g_status), "Loaded: %s", file);
            else MessageBoxA(hwnd, "Invalid .TRK file!", "EuroTRK PC", MB_ICONERROR);
            free(buf);
        }
    }
}
static void do_save_trk(HWND hwnd) {
    char file[MAX_PATH] = "AAA001.trk";
    OPENFILENAMEA ofn = {sizeof(ofn), hwnd, NULL, "EuroTRK (*.trk)\0*.trk\0", NULL, 0, 0, file, MAX_PATH};
    ofn.lpstrDefExt = "trk"; ofn.Flags = OFN_OVERWRITEPROMPT;
    if (GetSaveFileNameA(&ofn)) {
        uint8_t *buf = (uint8_t *)malloc(sizeof(trk_song_file_t));
        size_t len = trk_serialize_song(buf, sizeof(trk_song_file_t));
        FILE *f = fopen(file, "wb");
        if (f && len > 0) { fwrite(buf, 1, len, f); fclose(f); if(trk_easter_egg_name(file)){g_theme_mode=3;save_c64_cfg();snprintf(g_status,sizeof(g_status),"SECRET UNLOCKED: C64 SID6581 THEME!");}else snprintf(g_status, sizeof(g_status), "Saved: %s", file); }
        free(buf);
    }
}
static void do_import_mid(HWND hwnd) {
    char file[MAX_PATH] = "";
    OPENFILENAMEA ofn = {sizeof(ofn), hwnd, NULL, "MIDI (*.mid;*.midi)\0*.mid;*.midi\0All\0*.*\0", NULL, 0, 0, file, MAX_PATH};
    ofn.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST;
    if (GetOpenFileNameA(&ofn) && !import_midi_file(file))
        MessageBoxA(hwnd, "Failed to parse MIDI file.", "EuroTRK PC", MB_ICONERROR);
}
static void fmt_note(uint8_t n, char o[4]) {
    static const char *N[12] = {"C-","C#","D-","D#","E-","F-","F#","G-","G#","A-","A#","B-"};
    int oct = (n / 12) - 1; if (oct < 0) oct = 0; if (oct > 9) oct = 9;
    o[0] = N[n % 12][0]; o[1] = N[n % 12][1]; o[2] = (char)('0' + oct); o[3] = '\0';
}
static const char *COND_NAMES[] = {"ALL","1/2","2/2","1/4","4/4","1ST","!1ST","FILL","!FILL","PRE","!PRE"};
static const char *ACC_NAMES[]  = {"NORM","SOFT","ACC!","MUTE"};
static const char *DIR_NAMES[]  = {"FWD","REV","PING","RND"};
static const char *SCL_NAMES[]  = {"CHROM","MAJ","MIN","PENT","DOR","MIX","PHRYG"};
static const char *CHD_NAMES[]  = {"OFF","MAJ","MIN","SUS4","7TH","OCT","M5","M6"};
static RECT g_insp_rc[20];
static uint8_t g_zoom_mode = 0; /* 0=16, 1=ACTIVE, 2=8, 3=4 */
static int g_font_adj = 0;
static int g_vis_start = 0, g_vis_count = 16;
static int g_grid_cw = 68, g_grid_sr = 0;
static uint8_t g_sel_scene = 0, g_chain_mode = 0;

static void apply_scene(uint8_t idx, int save) {
    trk_song_file_t *s = g_trk.active_slot ? &g_trk.slot_b : &g_trk.slot_a;
    trk_pattern_t *pat = &s->patterns[g_trk.sel_pattern % TRK_PATTERNS_MAX];
    if (save) {
        uint16_t mask = 0;
        for (int t = 0; t < 16; t++) if (pat->tracks[t].mute) mask |= (uint16_t)(1u << t);
        s->mute_scenes[idx & 7] = mask;
        snprintf(g_status, sizeof(g_status), "Saved Mute Scene %u", (idx & 7) + 1);
    } else {
        uint16_t mask = s->mute_scenes[idx & 7];
        for (int t = 0; t < 16; t++) pat->tracks[t].mute = (mask >> t) & 1u;
        snprintf(g_status, sizeof(g_status), "Loaded Mute Scene %u", (idx & 7) + 1);
    }
}

static void adj_param(int id, int dir) {
    trk_song_file_t *s = g_trk.active_slot ? &g_trk.slot_b : &g_trk.slot_a;
    trk_track_t *tr = &s->patterns[g_trk.sel_pattern % TRK_PATTERNS_MAX].tracks[g_trk.sel_track];
    trk_step_t *st = &tr->steps[g_trk.sel_step];
    trk_save_undo();
    switch (id) {
        case 0: { int p = (int)st->prob_2pct + dir; trk_tool_probability(g_trk.sel_step, (uint8_t)((p<0?50:(p>50?0:p))*2), 0); break; }
        case 1: trk_tool_ratchet(g_trk.sel_step, (uint8_t)(((st->ratchet - 1 + dir + 4) % 4) + 1)); break;
        case 2: trk_tool_cond(g_trk.sel_step, (uint8_t)((st->cond + dir + 11) % 11)); break;
        case 3: trk_tool_accent(g_trk.sel_step, (uint8_t)((st->accent + dir + 4) % 4)); break;
        case 4: trk_tool_glide(g_trk.sel_step, !st->glide); break;
        case 5: trk_tool_delay(g_trk.sel_step, (uint8_t)((st->delay + dir + 6) % 6)); break;
        case 6: trk_tool_cc_mod(g_trk.sel_step, (uint8_t)((st->cc_mod + dir + 4) % 4)); break;
        case 7: { int l = (int)tr->length + dir; tr->length = (uint8_t)(l<1?1:(l>128?128:l)); break; }
        case 8: tr->midi_ch = (uint8_t)((tr->midi_ch + dir + 16) % 16); break;
        case 9: tr->mute = !tr->mute; break;
        case 10: trk_tool_play_dir((uint8_t)((tr->play_dir + dir + 4) % 4)); break;
        case 11: trk_tool_chord_mode((uint8_t)((tr->chord_mode + dir + 6) % 6)); break;
        case 12: { int tl = (int)tr->turing_lock + dir * 10; trk_tool_turing((uint8_t)(tl<0?100:(tl>100?0:tl))); break; }
        case 13: tr->scale = (uint8_t)((tr->scale + dir + TRK_SCALE_COUNT) % TRK_SCALE_COUNT); break;
        case 14: trk_tool_mod_mode((uint8_t)((tr->mod_mode + dir + 4) % 4)); break;
        case 15: trk_tool_env_ad((uint8_t)((tr->env_ad + dir + 4) % 4)); break;
        case 16: if (dir < 0) apply_scene(g_sel_scene, 1); else { g_sel_scene = (uint8_t)((g_sel_scene + 1) & 7); apply_scene(g_sel_scene, 0); } break;
        case 17: g_chain_mode = (uint8_t)((g_chain_mode + dir + 3) % 3); trk_tool_chain_preset(g_chain_mode); break;
        case 18: { int b = (int)s->bpm + dir * 5; s->bpm = (uint16_t)(b<40?40:(b>240?240:b)); break; }
        case 19: { int sw = (int)s->swing + dir * 2; trk_tool_swing((uint8_t)(sw<50?75:(sw>75?50:sw))); break; }
    }
}

static void toggle_solo(void) {
    trk_song_file_t *s = g_trk.active_slot ? &g_trk.slot_b : &g_trk.slot_a;
    trk_pattern_t *pat = &s->patterns[g_trk.sel_pattern % TRK_PATTERNS_MAX];
    int any_other_unmuted = 0;
    for (int t = 0; t < 16; t++) if (t != g_trk.sel_track && !pat->tracks[t].mute) any_other_unmuted = 1;
    for (int t = 0; t < 16; t++) pat->tracks[t].mute = any_other_unmuted ? (t != g_trk.sel_track) : 0;
}

static int g_bank_ui = 0, g_chain_ui = 0, g_perf_ui = 0, g_show_help = 0, g_help_scroll = 0, g_audition = 0, g_confirm_quit = 0;

#include "../linux/help_lines.h"

static void render_perf_overlay(HDC mem, int w, int h) {
    if (!g_perf_ui) return;
    trk_song_file_t *s = g_trk.active_slot ? &g_trk.slot_b : &g_trk.slot_a;
    trk_pattern_t *pat = &s->patterns[g_trk.sel_pattern % TRK_PATTERNS_MAX];
    int bw = 820, bh = 430, x0 = (w - bw)/2, y0 = (h - bh)/2;
    RECT r = {x0, y0, x0+bw, y0+bh}; HBRUSH bg = CreateSolidBrush(RGB(16,22,32)); FillRect(mem, &r, bg); DeleteObject(bg);
    FrameRect(mem, &r, (HBRUSH)GetStockObject(WHITE_BRUSH));
    HFONT hf = CreateFontA(17,0,0,0,FW_BOLD,0,0,0,ANSI_CHARSET,0,0,0,FIXED_PITCH|FF_MODERN,"Consolas"); HFONT old = (HFONT)SelectObject(mem, hf);
    SetBkMode(mem, TRANSPARENT); SetTextColor(mem, RGB(120,245,190));
    char hdr[128];
    if (g_trk.queued_pattern != 0xFFu)
        snprintf(hdr, sizeof(hdr), "LIVE PERFORMANCE | PAT P%02u -> QUEUED P%02u | %u BPM | %s", (g_trk.sel_pattern%TRK_PATTERNS_MAX)+1u, (g_trk.queued_pattern%TRK_PATTERNS_MAX)+1u, s->bpm, g_trk.playing?"PLAY":"STOP");
    else
        snprintf(hdr, sizeof(hdr), "LIVE PERFORMANCE | PAT P%02u / 64 | %u BPM | %s", (g_trk.sel_pattern%TRK_PATTERNS_MAX)+1u, s->bpm, g_trk.playing?"PLAY":"STOP");
    TextOutA(mem, x0+16, y0+12, hdr, (int)strlen(hdr));

    for (int t = 0; t < 16; t++) {
        int col = t & 3, row = t >> 2;
        int cx = x0 + 18 + col * 198, cy = y0 + 46 + row * 82;
        trk_track_t *tr = &pat->tracks[t];
        int act = (t < s->active_tracks);
        RECT cr = {cx, cy, cx+188, cy+72};
        HBRUSH cb = CreateSolidBrush(!act ? RGB(30,36,46) : (tr->mute ? RGB(110,32,38) : RGB(28,118,92)));
        FillRect(mem, &cr, cb); DeleteObject(cb);
        if (t == g_trk.sel_track) FrameRect(mem, &cr, (HBRUSH)GetStockObject(WHITE_BRUSH));
        SetTextColor(mem, !act ? RGB(130,140,155) : RGB(255,255,255));
        const char *tp = tr->type==TRK_TYPE_TRIG?"TRIG":tr->type==TRK_TYPE_CLK?"CLK":tr->type==TRK_TYPE_CVMOD?"CVMD":"NOTE";
        char l1[48], l2[48];
        snprintf(l1, sizeof(l1), "T%02d [%s] CH%02u", t+1, tp, (tr->midi_ch&15u)+1u);
        if (!act) snprintf(l2, sizeof(l2), "INACTIVE");
        else if (tr->mute) snprintf(l2, sizeof(l2), "MUTED");
        else { uint8_t ln = tr->length ? tr->length : 16u; snprintf(l2, sizeof(l2), "ACTIVE %03u/%03u", (g_trk.cur_step[t]%ln)+1u, ln); }
        TextOutA(mem, cx+10, cy+12, l1, (int)strlen(l1));
        TextOutA(mem, cx+10, cy+38, l2, (int)strlen(l2));
    }
    SetTextColor(mem, g_trk.momentary_fill ? RGB(255,230,80) : RGB(190,210,230));
    const char *ft = "[1-0] Mute T1-10 | [Shift+1-6] Mute T11-16 | [S] Solo | [F1-8] Scene | [+/-] Queue | [F] Fill | [ESC] Close";
    TextOutA(mem, x0+16, y0+bh-28, ft, (int)strlen(ft));
    SelectObject(mem, old); DeleteObject(hf);
}
static void render_chain_overlay(HDC mem, int w, int h) {
    if (!g_chain_ui) return;
    trk_song_file_t *s = g_trk.active_slot ? &g_trk.slot_b : &g_trk.slot_a;
    if (s->chain_len == 0) trk_chain_edit(0, 0, 1, 1);
    int bw = 760, bh = 380, x0 = (w - bw)/2, y0 = (h - bh)/2;
    RECT r = {x0, y0, x0+bw, y0+bh}; HBRUSH bg = CreateSolidBrush(RGB(18,26,38)); FillRect(mem, &r, bg); DeleteObject(bg);
    FrameRect(mem, &r, (HBRUSH)GetStockObject(WHITE_BRUSH));
    HFONT hf = CreateFontA(18,0,0,0,FW_BOLD,0,0,0,ANSI_CHARSET,0,0,0,FIXED_PITCH|FF_MODERN,"Consolas"); HFONT old = (HFONT)SelectObject(mem, hf);
    SetBkMode(mem, TRANSPARENT); SetTextColor(mem, RGB(120,235,255));
    TextOutA(mem, x0+16, y0+12, "SONG ORDER LIST (FT2 BLOCKS) | [UP/DN] Row [L/R] Pat [R] Reps [+/-] Steps [INS/DEL] [ESC]", 89);
    int start = g_cpos > 11 ? g_cpos - 11 : 0;
    for (int i = 0; i < 14 && (start + i) < s->chain_len; i++) {
        int idx = start + i; char row[128], bl[16]; uint8_t stp = g_trk.chain_block_len[idx];
        if (stp == 0) strcpy(bl, "AUTO"); else snprintf(bl, sizeof(bl), "%u steps", stp);
        snprintf(row, sizeof(row), "%s Pos %02d : Pattern P%u | Reps: x%u | Block: %-10s %s", idx==g_cpos?">>":"  ", idx+1, s->chain[idx].pattern_idx+1, s->chain[idx].repeats, bl, (g_trk.playing && idx==g_trk.chain_pos)?"[PLAY]":"");
        SetTextColor(mem, idx == g_cpos ? RGB(255,255,255) : RGB(180,200,220));
        TextOutA(mem, x0+20, y0+44 + i*22, row, (int)strlen(row));
    }
    SelectObject(mem, old); DeleteObject(hf);
}
static void render_bank_overlay(HDC mem, int w, int h) {
    if (!g_bank_ui) return;
    int bw = 760, bh = 380, x0 = (w - bw)/2, y0 = (h - bh)/2;
    RECT r = {x0, y0, x0+bw, y0+bh}; HBRUSH bg = CreateSolidBrush(RGB(20,24,34)); FillRect(mem, &r, bg); DeleteObject(bg);
    FrameRect(mem, &r, (HBRUSH)GetStockObject(WHITE_BRUSH));
    HFONT hf = CreateFontA(18,0,0,0,FW_BOLD,0,0,0,ANSI_CHARSET,0,0,0,FIXED_PITCH|FF_MODERN,"Consolas"); HFONT old = (HFONT)SelectObject(mem, hf);
    SetBkMode(mem, TRANSPARENT); SetTextColor(mem, RGB(255,215,80));
    TextOutA(mem, x0+16, y0+12, "SONG BANK MANAGER (B01-B16) | [UP/DN] Select [S] Save [ENTER/L] Load [DEL] Clear [ESC]", 86);
    for (int i = 0; i < 16; i++) {
        char fn[64], row[128], nm[16] = "<EMPTY>"; uint16_t bpm = 0;
        snprintf(fn, sizeof(fn), "banks/BANK%02d.TRK", i+1);
        FILE *fp = fopen(fn, "rb");
        if (fp) { uint8_t hdr[32]; if (fread(hdr,1,32,fp)==32 && hdr[0]=='T' && hdr[1]=='R' && hdr[2]=='K') { memcpy(nm,hdr+6,8); nm[8]=0; bpm=(uint16_t)(hdr[14]|(hdr[15]<<8)); } fclose(fp); }
        int sel = (i == (g_bank - 1));
        if (sel) { RECT rr = {x0+14, y0+38+i*20, x0+bw-14, y0+57+i*20}; HBRUSH sb = CreateSolidBrush(RGB(55,115,205)); FillRect(mem, &rr, sb); DeleteObject(sb); }
        SetTextColor(mem, sel ? RGB(255,255,255) : (bpm ? RGB(140,240,170) : RGB(150,160,175)));
        if (bpm) snprintf(row, sizeof(row), " BANK %02d : %-10s (%u BPM)   [banks/BANK%02d.TRK]", i+1, nm, bpm, i+1);
        else snprintf(row, sizeof(row), " BANK %02d : <EMPTY>               [banks/BANK%02d.TRK]", i+1, i+1);
        TextOutA(mem, x0+18, y0+40+i*20, row, (int)strlen(row));
    }
    SelectObject(mem, old); DeleteObject(hf);
}
static void render_help_overlay(HDC mem, int w, int h) {
    if (!g_show_help) return;
    int bw = 920, bh = 500, x0 = (w - bw) / 2, y0 = (h - bh) / 2;
    if (x0 < 10) x0 = 10;
    if (y0 < 10) y0 = 10;
    HFONT hf = CreateFontA(19,0,0,0,FW_BOLD,0,0,0,ANSI_CHARSET,0,0,0,FIXED_PITCH|FF_MODERN,"Consolas");
    HGDIOBJ oh = SelectObject(mem, hf);
    RECT box = {x0, y0, x0 + bw, y0 + bh};
    HBRUSH bg = CreateSolidBrush(thm(RGB(46,54,42), RGB(64,64,64), RGB(22,26,36))); FillRect(mem, &box, bg); DeleteObject(bg);
    HPEN pen = CreatePen(PS_SOLID, 2, thm(RGB(165,150,110), RGB(180,180,180), RGB(80,140,230))); HGDIOBJ op = SelectObject(mem, pen);
    SelectObject(mem, GetStockObject(NULL_BRUSH)); Rectangle(mem, box.left, box.top, box.right, box.bottom);
    SelectObject(mem, op); DeleteObject(pen);
    int total = MANUAL_LINE_COUNT, vis = (bh - 32) / 22; if (vis < 5) vis = 5;
    int max_scr = total > vis ? total - vis : 0;
    if (g_help_scroll < 0) g_help_scroll = 0;
    if (g_help_scroll > max_scr) g_help_scroll = max_scr;
    for (int i = 0; i < vis && (g_help_scroll + i) < total; i++) {
        const char *ln = MANUAL_LINES[g_help_scroll + i];
        COLORREF c = (g_help_scroll + i == 0) ? RGB(90, 240, 150) :
                     ((ln[0] >= '1' && ln[0] <= '9') ? thm(RGB(46,54,42), RGB(64,64,64), RGB(120,190,255)) : RGB(225, 232, 242));
        SetTextColor(mem, c);
        TextOutA(mem, x0 + 18, y0 + 14 + i * 22, ln, (int)strlen(ln));
    }
    SelectObject(mem, oh); DeleteObject(hf);
}

static void render_tracker(HDC hdc, RECT *rc) {
    int w = rc->right - rc->left, h = rc->bottom - rc->top;
    HDC mem = CreateCompatibleDC(hdc); HBITMAP bmp = CreateCompatibleBitmap(hdc, w, h);
    HGDIOBJ ob = SelectObject(mem, bmp);
    int ui_fsz = 20 + g_font_adj; if (ui_fsz < 14) ui_fsz = 14; if (ui_fsz > 32) ui_fsz = 32;
    HFONT fnt = CreateFontA(ui_fsz,0,0,0,FW_BOLD,0,0,0,ANSI_CHARSET,0,0,0,FIXED_PITCH|FF_MODERN,"Consolas");
    HGDIOBJ of = SelectObject(mem, fnt); SetBkMode(mem, TRANSPARENT);
    HBRUSH bg = CreateSolidBrush(thm(RGB(46,54,42), RGB(64,64,64), RGB(18,20,26))); FillRect(mem, rc, bg); DeleteObject(bg);
    trk_song_file_t *s = g_trk.active_slot ? &g_trk.slot_b : &g_trk.slot_a;
    trk_pattern_t *pat = &s->patterns[g_trk.sel_pattern % TRK_PATTERNS_MAX];
    trk_track_t *sel_tr = &pat->tracks[g_trk.sel_track];
    trk_step_t *sel_st = &sel_tr->steps[g_trk.sel_step];
    int hdr_h = ui_fsz + 14, chn_h = ui_fsz + 8, bot_h = ui_fsz + 10, box_h = ui_fsz + 10;
    RECT hdr = {0, 0, w, hdr_h}; HBRUSH hb = CreateSolidBrush(thm(RGB(46,54,42), RGB(64,64,64), RGB(30,35,46))); FillRect(mem, &hdr, hb); DeleteObject(hb);
    char top[256];
    snprintf(top, sizeof(top), " EuroTRK PC v2.5.2 | B%02d | SLOT: %c | SONG: %-8s | PAT: P%u%s | BPM: %u | SWING: %u%% | OCT: %d | %s",
        g_bank, g_trk.active_slot ? 'B' : 'A', s->name, g_trk.sel_pattern+1, (g_trk.queued_pattern != 0xFFu) ? "*" : "", s->bpm, s->swing, g_trk.octave+3, g_trk.playing ? "[ PLAYING ]" : "[ STOPPED ]");
    SetTextColor(mem, g_trk.playing ? RGB(80,250,140) : RGB(220,225,235));
    TextOutA(mem, 8, 7, top, (int)strlen(top));

    int cy0 = hdr_h, cy1 = hdr_h + chn_h;
    RECT cr = {0, cy0, w, cy1}; HBRUSH cb0 = CreateSolidBrush(thm(RGB(46,54,42), RGB(64,64,64), RGB(24,28,38))); FillRect(mem, &cr, cb0); DeleteObject(cb0);
    int cbw = (w - 16) / 17; g_chain_rc[0] = (RECT){8, cy0 + 2, 8 + cbw - 3, cy1 - 2};
    HBRUSH lb = CreateSolidBrush(s->chain_len > 0 ? RGB(85,85,85) : thm(RGB(46,54,42), RGB(64,64,64), RGB(40,45,58))); FillRect(mem, &g_chain_rc[0], lb); DeleteObject(lb);
    char ltxt[16]; snprintf(ltxt, sizeof(ltxt), "ORD:%u", s->chain_len); SetTextColor(mem, RGB(235,240,250)); TextOutA(mem, 12, cy0 + 4, ltxt, (int)strlen(ltxt));
    for (int i = 0; i < 16; i++) {
        g_chain_rc[i + 1] = (RECT){8 + (i + 1) * cbw, cy0 + 2, 8 + (i + 2) * cbw - 3, cy1 - 2};
        int act = (i < s->chain_len), cur = act && g_trk.playing && (g_trk.chain_pos == i);
        HBRUSH b = CreateSolidBrush(cur ? RGB(40,145,90) : (act ? thm(RGB(46,54,42), RGB(64,64,64), RGB(44,54,74)) : thm(RGB(46,54,42), RGB(64,64,64), RGB(28,32,42)))); FillRect(mem, &g_chain_rc[i + 1], b); DeleteObject(b);
        char txt[16]; if (act) snprintf(txt, sizeof(txt), "%02d:P%ux%u", i+1, (s->chain[i].pattern_idx%TRK_PATTERNS_MAX)+1, s->chain[i].repeats?s->chain[i].repeats:1); else snprintf(txt, sizeof(txt), "%02d:--", i+1);
        SetTextColor(mem, act ? RGB(230,238,250) : RGB(95,105,125)); TextOutA(mem, g_chain_rc[i + 1].left + 4, cy0 + 4, txt, (int)strlen(txt));
    }
    int vcnt = (g_zoom_mode == 1) ? (s->active_tracks ? s->active_tracks : 4) : ((g_zoom_mode == 2) ? 8 : (g_zoom_mode == 3 ? 4 : 16));
    if (vcnt < 1) vcnt = 1;
    if (vcnt > 16) vcnt = 16;
    int vstart = (g_trk.sel_track / vcnt) * vcnt; if (vstart + vcnt > 16) vstart = 16 - vcnt;
    g_vis_start = vstart; g_vis_count = vcnt;
    int g_fsz = ((vcnt <= 4) ? 26 : ((vcnt <= 8) ? 20 : 18)) + g_font_adj;
    if (g_fsz < 12) g_fsz = 12;
    if (g_fsz > 34) g_fsz = 34;
    HFONT gfnt = CreateFontA(g_fsz,0,0,0,FW_BOLD,0,0,0,ANSI_CHARSET,0,0,0,FIXED_PITCH|FF_MODERN,"Consolas");
    SelectObject(mem, gfnt);
    int panel_h = box_h * 2 + bot_h + 10, rh = g_fsz + 6, ty = cy1 + 4, vr = (h - ty - panel_h) / rh; if (vr < 4) vr = 4;
    int sr = (g_trk.sel_step >= vr/2) ? (g_trk.sel_step - vr/2) : 0; if (sr + vr > (int)TRK_MAX_STEPS) sr = (int)TRK_MAX_STEPS - vr; if (sr < 0) sr = 0;
    int left_m = (vcnt <= 4) ? 64 : 48, cw = (w - left_m - 4) / vcnt; if (cw < 68) cw = 68; g_grid_cw = cw; g_grid_sr = sr;
    for (int i = 0; i < vcnt; i++) {
        int t = vstart + i, x = left_m + i * cw; RECT th = {x, ty, x + cw - 2, ty + rh};
        HBRUSH b = CreateSolidBrush(t == g_trk.sel_track ? RGB(90,90,90) : (t < s->active_tracks ? thm(RGB(46,54,42), RGB(64,64,64), RGB(38,44,58)) : thm(RGB(46,54,42), RGB(64,64,64), RGB(24,26,32)))); FillRect(mem, &th, b); DeleteObject(b);
        char tl[24]; snprintf(tl, sizeof(tl), "T%02d C%02d%s", t+1, pat->tracks[t].midi_ch+1, pat->tracks[t].mute?"M":"");
        SetTextColor(mem, pat->tracks[t].mute ? RGB(240,90,90) : RGB(230,235,245)); TextOutA(mem, x + 6, ty + 3, tl, (int)strlen(tl));
    }
    for (int r = 0; r < vr; r++) {
        int stp = sr + r, y = ty + (r + 1) * rh; RECT rr = {0, y, w, y + rh};
        HBRUSH rb = CreateSolidBrush(stp == g_trk.sel_step ? thm(RGB(46,54,42), RGB(64,64,64), RGB(42,48,64)) : (stp%4==0 ? thm(RGB(56,65,51), RGB(74,74,74), RGB(26,30,38)) : thm(RGB(46,54,42), RGB(64,64,64), RGB(20,22,28)))); FillRect(mem, &rr, rb); DeleteObject(rb);
        char rn[16]; snprintf(rn, sizeof(rn), "%03d", stp & 0xFF); SetTextColor(mem, stp%4==0 ? ((g_theme_mode==1) ? RGB(245, 248, 255) : RGB(170,185,210)) : ((g_theme_mode==1) ? RGB(195, 202, 212) : RGB(100,110,130))); TextOutA(mem, 8, y + 3, rn, 3);
        for (int i = 0; i < vcnt; i++) {
            int t = vstart + i, x = left_m + i * cw; trk_track_t *tr = &pat->tracks[t];
            int ip = g_trk.playing && (g_trk.cur_step[t] == (uint16_t)stp), ic = (t == g_trk.sel_track && stp == g_trk.sel_step);
            if (ic || ip) { RECT cl = {x, y, x + cw - 2, y + rh}; HBRUSH cb = CreateSolidBrush(ic ? RGB(215,215,215) : RGB(40,135,85)); FillRect(mem, &cl, cb); DeleteObject(cb); }
            char ct[32] = "... --"; COLORREF tc = RGB(90,98,115);
            if (stp < tr->length && t < s->active_tracks) {
                trk_step_t *st = &tr->steps[stp]; char ns[4] = "...";
                if (st->active) { fmt_note(st->note, ns); tc = ic ? RGB(15,15,15) : RGB(110,235,175); }
                else if (st->tie) { strcpy(ns, "==="); tc = RGB(120,190,255); }
                if (cw >= 160) snprintf(ct, sizeof(ct), "%s%c %3u%% R%u %s", ns, st->accent==2?'!':(st->accent==1?'.':' '), st->prob_2pct*2u, st->ratchet?st->ratchet:1, COND_NAMES[st->cond%11]);
                else snprintf(ct, sizeof(ct), "%s%c%02X", ns, st->accent==2?'!':(st->accent==1?'.':' '), st->prob_2pct * 2u);
            }
            SetTextColor(mem, tc); TextOutA(mem, x + 6, y + 3, ct, (int)strlen(ct));
        }
    }
    SelectObject(mem, fnt); DeleteObject(gfnt);
    int iy1 = h - panel_h, iy2 = iy1 + box_h + 4;
    RECT ir = {0, iy1, w, h - bot_h}; HBRUSH ib = CreateSolidBrush(thm(RGB(46,54,42), RGB(64,64,64), RGB(25,30,40))); FillRect(mem, &ir, ib); DeleteObject(ib);
    char ilbl[20][24];
    snprintf(ilbl[0],24,"PROB:%u%%",sel_st->prob_2pct*2u); snprintf(ilbl[1],24,"RATCH:%ux",sel_st->ratchet?sel_st->ratchet:1);
    snprintf(ilbl[2],24,"COND:%s",COND_NAMES[sel_st->cond%11]); snprintf(ilbl[3],24,"ACC:%s",ACC_NAMES[sel_st->accent&3]);
    snprintf(ilbl[4],24,"GLIDE:%s",sel_st->glide?"ON":"OFF"); snprintf(ilbl[5],24,"DLY:%u/6",sel_st->delay);
    snprintf(ilbl[6],24,"CC74:%u",sel_st->cc_mod); snprintf(ilbl[7],24,"LEN:%u",sel_tr->length);
    snprintf(ilbl[8],24,"CH:%u",sel_tr->midi_ch+1); snprintf(ilbl[9],24,"MUTE:%s",sel_tr->mute?"YES":"NO");
    snprintf(ilbl[10],24,"DIR:%s",DIR_NAMES[sel_tr->play_dir&3]); snprintf(ilbl[11],24,"CHORD:%s",CHD_NAMES[sel_tr->chord_mode&7]);
    snprintf(ilbl[12],24,"TURING:%u%%",sel_tr->turing_lock); snprintf(ilbl[13],24,"SCL:%s",SCL_NAMES[sel_tr->scale%TRK_SCALE_COUNT]);
    snprintf(ilbl[14],24,"MOD:%u",sel_tr->mod_mode); snprintf(ilbl[15],24,"ENV:%u",sel_tr->env_ad);
    snprintf(ilbl[16],24,"SCENE:%u",g_sel_scene+1); snprintf(ilbl[17],24,"CHAIN:%s",g_chain_mode==0?"OFF":(g_chain_mode==1?"P1>P2":"2xP1"));
    snprintf(ilbl[18],24,"BPM:%u",s->bpm); snprintf(ilbl[19],24,"SWG:%u%%",s->swing);
    int bw = (w - 16) / 10;
    for (int i = 0; i < 20; i++) {
        int row = i / 10, col = i % 10, y0 = row == 0 ? iy1 + 2 : iy2 + 2;
        g_insp_rc[i] = (RECT){8 + col * bw, y0, 8 + (col + 1) * bw - 4, y0 + box_h};
        HBRUSH bb = CreateSolidBrush((i<7)?thm(RGB(46,54,42), RGB(64,64,64), RGB(42,52,72)):(i<16?thm(RGB(46,54,42), RGB(64,64,64), RGB(52,44,68)):thm(RGB(46,54,42), RGB(64,64,64), RGB(38,62,56)))); FillRect(mem, &g_insp_rc[i], bb); DeleteObject(bb);
        SetTextColor(mem, RGB(235, 240, 250)); TextOutA(mem, g_insp_rc[i].left + 6, y0 + 4, ilbl[i], (int)strlen(ilbl[i]));
    }
    RECT ftr = {0, h - bot_h, w, h}; HBRUSH fb = CreateSolidBrush(thm(RGB(46,54,42), RGB(64,64,64), RGB(28,32,42))); FillRect(mem, &ftr, fb); DeleteObject(fb);
    SetTextColor(mem, RGB(185,195,215)); TextOutA(mem, 8, h - bot_h + 5, g_status, (int)strlen(g_status));
    render_help_overlay(mem, w, h); render_bank_overlay(mem, w, h); render_chain_overlay(mem, w, h); render_perf_overlay(mem, w, h);
    if (g_confirm_quit) {
        int bw = 540, bh = 130, x0 = (w - bw) / 2, y0 = (h - bh) / 2;
        RECT box = {x0, y0, x0 + bw, y0 + bh};
        HBRUSH bg = CreateSolidBrush(thm(RGB(48,43,35), RGB(56,56,56), RGB(26,30,38))); FillRect(mem, &box, bg); DeleteObject(bg);
        HPEN pen = CreatePen(PS_SOLID, 2, thm(RGB(215,155,95), RGB(215,215,215), RGB(240,110,90))); HGDIOBJ op = SelectObject(mem, pen);
        SelectObject(mem, GetStockObject(NULL_BRUSH)); Rectangle(mem, box.left, box.top, box.right, box.bottom);
        SelectObject(mem, op); DeleteObject(pen);
        SetTextColor(mem, RGB(255, 220, 120)); TextOutA(mem, x0 + 24, y0 + 24, "QUIT EuroTRK PC v2.5.2?", 21);
        SetTextColor(mem, RGB(240, 245, 255)); TextOutA(mem, x0 + 24, y0 + 56, "Unsaved changes will be lost.", 29);
        SetTextColor(mem, RGB(120, 245, 160)); TextOutA(mem, x0 + 24, y0 + 88, "[Y / Enter] = Quit     [N / Esc] = Cancel", 41);
    }

    BitBlt(hdc, 0, 0, w, h, mem, 0, 0, SRCCOPY);
    SelectObject(mem, of); DeleteObject(fnt); SelectObject(mem, ob); DeleteObject(bmp); DeleteDC(mem);
}

static void handle_click(int x, int y, int dir) {
    POINT pt = {x, y};
    if (handle_chain_click(x, y, dir)) return;
    for (int i = 0; i < 20; i++) { if (PtInRect(&g_insp_rc[i], pt)) { adj_param(i, dir); return; } }
    if (x >= 44 && y >= 60) {
        int col = (x - 44) / g_grid_cw, t = g_vis_start + col;
        if (col >= 0 && col < g_vis_count && t < 16) {
            int g_rh = (g_zoom_mode == 3) ? 29 : ((g_zoom_mode == 2 || g_zoom_mode == 1) ? 25 : 19);
            if (y < 60 + g_rh) { g_trk.sel_track = (uint8_t)t; adj_param(9, 1); return; }
            int stp = g_grid_sr + (y - (60 + g_rh)) / g_rh;
            if (stp >= 0 && stp < (int)TRK_MAX_STEPS) { g_trk.sel_track = (uint8_t)t; g_trk.sel_step = (uint8_t)stp; }
        }
    }
}

static void enter_note_step(uint8_t raw_note, uint8_t vel) {
    trk_song_file_t *s = g_trk.active_slot ? &g_trk.slot_b : &g_trk.slot_a;
    trk_track_t *tr = &s->patterns[g_trk.sel_pattern % TRK_PATTERNS_MAX].tracks[g_trk.sel_track];
    uint8_t note = trk_snap_to_scale(raw_note, tr->root_note, tr->scale);
    trk_save_undo();
    trk_step_t *ts = &tr->steps[g_trk.sel_step];
    if (ts->active && ts->note == note) { ts->active = 0u; ts->tie = 0u; }
    else {
        ts->note = note; ts->active = 1u; ts->tie = 0u;
        ts->accent = (vel >= 115) ? 2u : (vel <= 75 ? 1u : 0u);
        if (g_audition) {
            trk_hw_midi_send((uint8_t)(0x90u | (tr->midi_ch & 0x0Fu)), note, vel);
            g_trk.active_note[g_trk.sel_track] = note;
            g_trk.gate_samples_left[g_trk.sel_track] = 8820u;
        }
    }
    trk_step_cursor(1);
}

static void cycle_midi_out(void) {
    int n = (int)midiOutGetNumDevs();
    g_cur_mout++; if (g_cur_mout >= n) g_cur_mout = -1;
    open_midi_device(g_cur_mout < 0 ? MIDI_MAPPER : (UINT)g_cur_mout);
}
static void cycle_midi_in(void) {
    int n = (int)midiInGetNumDevs();
    g_cur_min++; if (g_cur_min >= n) g_cur_min = -1;
    open_midi_in(g_cur_min < 0 ? 0 : (UINT)g_cur_min, g_cur_min < 0);
}

static int key_semi(WPARAM vk) {
    switch (vk) {
        case 'Z': case 'Y': return 0; case 'S': return 1; case 'X': return 2; case 'D': return 3;
        case 'C': return 4; case 'V': return 5; case 'G': return 6; case 'B': return 7;
        case 'H': return 8; case 'N': return 9; case 'J': return 10; case 'M': return 11;
        case 'Q': return 12; case '2': return 13; case 'W': return 14; case '3': return 15;
        default: return -1;
    }
}

static void bank_io(int save) {
    char bf[32]; snprintf(bf, sizeof(bf), "banks/BANK%02d.TRK", g_bank);
    static uint8_t b[sizeof(trk_song_file_t) + 64];
    if (save) { _mkdir("banks"); uint32_t bl = trk_serialize_song(b, sizeof(b)); FILE *f = fopen(bf, "wb"); if (f && bl > 0) { fwrite(b, 1, bl, f); fclose(f); snprintf(g_status, sizeof(g_status), "Saved %s", bf); } }
    else { FILE *f = fopen(bf, "rb"); if (f) { size_t rl = fread(b, 1, sizeof(b), f); fclose(f); trk_deserialize_song(b, (uint32_t)rl); snprintf(g_status, sizeof(g_status), "Loaded %s", bf); } else snprintf(g_status, sizeof(g_status), "Empty Bank: %s", bf); }
}
static void toggle_fs(HWND hw) {
    DWORD st = GetWindowLong(hw, GWL_STYLE);
    if (!g_fs) {
        MONITORINFO mi = {sizeof(mi)};
        if (GetWindowPlacement(hw, &g_wp) && GetMonitorInfo(MonitorFromWindow(hw, MONITOR_DEFAULTTOPRIMARY), &mi)) {
            SetWindowLong(hw, GWL_STYLE, st & ~WS_OVERLAPPEDWINDOW);
            SetWindowPos(hw, HWND_TOP, mi.rcMonitor.left, mi.rcMonitor.top, mi.rcMonitor.right-mi.rcMonitor.left, mi.rcMonitor.bottom-mi.rcMonitor.top, SWP_NOOWNERZORDER|SWP_FRAMECHANGED);
            g_fs = 1;
        }
    } else {
        SetWindowLong(hw, GWL_STYLE, st | WS_OVERLAPPEDWINDOW);
        SetWindowPlacement(hw, &g_wp);
        SetWindowPos(hw, NULL, 0,0,0,0, SWP_NOMOVE|SWP_NOSIZE|SWP_NOZORDER|SWP_NOOWNERZORDER|SWP_FRAMECHANGED);
        g_fs = 0;
    }
}
LRESULT CALLBACK WndProc(HWND hw, UINT msg, WPARAM wp, LPARAM lp) {
    trk_song_file_t *s = g_trk.active_slot ? &g_trk.slot_b : &g_trk.slot_a;
    trk_pattern_t *pat = &s->patterns[g_trk.sel_pattern % TRK_PATTERNS_MAX];
    if (msg == WM_CREATE) { QueryPerformanceFrequency(&g_qpc_freq); QueryPerformanceCounter(&g_qpc_last); SetTimer(hw, 1, 2, NULL); return 0; }
    if (msg == WM_APP + 1) { if (g_trk.step_rec && (((DWORD)wp & 0xF0u) == 0x90u) && ((((DWORD)wp >> 16) & 0x7Fu) > 0u)) trk_midi_rx_note((uint8_t)(((DWORD)wp >> 8) & 0x7Fu), (uint8_t)(((DWORD)wp >> 16) & 0x7Fu)); else handle_midi_in_msg((DWORD)wp); InvalidateRect(hw, NULL, FALSE); return 0; }
    if (msg == WM_TIMER) {
        LARGE_INTEGER now; QueryPerformanceCounter(&now);
        uint32_t smp = (uint32_t)(((double)(now.QuadPart - g_qpc_last.QuadPart) / g_qpc_freq.QuadPart) * 44100.0);
        g_qpc_last = now; if (smp > 0) trk_tick(smp > 4410 ? 4410 : smp, 44100u);
        static int fd = 0; if (++fd >= 8) { fd = 0; InvalidateRect(hw, NULL, FALSE); } return 0;
    }
    if (msg == WM_LBUTTONDOWN && g_show_help) { g_show_help = 0; InvalidateRect(hw, NULL, FALSE); return 0; }
    if (msg == WM_LBUTTONDOWN) { handle_click((int)(short)LOWORD(lp), (int)(short)HIWORD(lp), 1); InvalidateRect(hw, NULL, FALSE); return 0; }
    if (msg == WM_RBUTTONDOWN) { handle_click((int)(short)LOWORD(lp), (int)(short)HIWORD(lp), -1); InvalidateRect(hw, NULL, FALSE); return 0; }
    if (msg == WM_COMMAND) {
        switch (LOWORD(wp)) {
            case IDM_FILE_NEW: trk_init(); load_c64_cfg(); break; case IDM_FILE_OPEN: do_open_trk(hw); break;
            case IDM_FILE_SAVE: do_save_trk(hw); break; case IDM_FILE_IMPORT_MID: do_import_mid(hw); break;
            case IDM_FILE_EXIT: PostQuitMessage(0); break; case IDM_EDIT_UNDO: trk_tool_undo(); break;
            case IDM_EDIT_COPY_TRK: trk_copy_track(); break; case IDM_EDIT_PASTE_TRK: trk_paste_track(); break;
            case IDM_EDIT_CLEAR_TRK: trk_tool_clear(0); break; case IDM_EDIT_CLEAR_PAT: trk_tool_clear(1); break;
            case IDM_TOOL_EUCLID: trk_tool_euclidean(5,16,60); break; case IDM_TOOL_ARP_UP: trk_tool_arp_dir(0,0); break;
            case IDM_TOOL_ARP_DN: trk_tool_arp_dir(1,1); break; case IDM_TOOL_LFO_TRI: trk_tool_auto_lfo(0); break;
            case IDM_TOOL_LFO_RAMP: trk_tool_auto_lfo(1); break; case IDM_TOOL_OCTAVIZE: trk_tool_octavize(0); break;
            case IDM_TOOL_TRANS_UP: trk_tool_transpose(1); break; case IDM_TOOL_TRANS_DN: trk_tool_transpose(-1); break;
            case IDM_TOOL_REVERSE: trk_tool_reverse(); break; case IDM_TOOL_INVERT: trk_tool_invert(); break;
            case IDM_MIDI_PANIC: trk_midi_panic(); break;
            case IDM_MIDI_IN_OFF: open_midi_in(0, 1); break;
            default: if (LOWORD(wp) >= IDM_MIDI_IN_BASE && LOWORD(wp) < IDM_MIDI_IN_OFF) open_midi_in((UINT)(LOWORD(wp)-IDM_MIDI_IN_BASE), 0);
            else if (LOWORD(wp) >= IDM_MIDI_BASE && LOWORD(wp) < IDM_MIDI_PANIC)
                open_midi_device(LOWORD(wp)==IDM_MIDI_BASE ? MIDI_MAPPER : (UINT)(LOWORD(wp)-IDM_MIDI_BASE-1));
            break;
        }
        InvalidateRect(hw, NULL, FALSE); return 0;
    }
    if (g_confirm_quit && (msg == WM_KEYDOWN || msg == WM_SYSKEYDOWN)) {
        if (wp == 'Y' || wp == VK_RETURN) { DestroyWindow(hw); return 0; }
        if (wp == 'N' || wp == VK_ESCAPE) { g_confirm_quit = 0; InvalidateRect(hw, NULL, FALSE); return 0; }
        return 0;
    }
    if (msg == WM_CLOSE) { g_confirm_quit = 1; InvalidateRect(hw, NULL, FALSE); return 0; }
    if ((msg == WM_KEYDOWN || msg == WM_SYSKEYDOWN) && wp == VK_F10) { g_show_help = !g_show_help; InvalidateRect(hw, NULL, FALSE); return 0; }
    if (msg == WM_KEYDOWN && (GetKeyState(VK_SHIFT)&0x8000)!=0 && (GetKeyState(VK_MENU)&0x8000)==0) {
        if (wp == VK_F2) { uint8_t t=g_trk.sel_track%TRK_MAX_TRACKS, sc=g_trk.logic_src[t]; static const char *LO[5]={"OFF","AND","OR","XOR","NOT"}; if((GetKeyState(VK_CONTROL)&0x8000)!=0){sc=(uint8_t)(sc+1u); trk_tool_logic(g_trk.logic_op[t],sc&15u,(sc>>4)&15u);} else {trk_tool_logic((uint8_t)((g_trk.logic_op[t]+1u)%5u),sc&15u,(sc>>4)&15u);} snprintf(g_status,sizeof(g_status),"T%02u Logic: %s (T%02u, T%02u)",t+1u,LO[g_trk.logic_op[t]%5u],(g_trk.logic_src[t]&15u)+1u,((g_trk.logic_src[t]>>4)&15u)+1u); InvalidateRect(hw,0,0); return 0; }
        if (wp == VK_F3) { static const uint8_t VL[6]={0,40,64,90,115,127}; uint8_t t=g_trk.sel_track%16u, st=g_trk.sel_step%128u, cur=g_trk.step_vel[t][st], nx=0; for(int i=0;i<6;i++) if(VL[i]==cur) nx=VL[(i+1)%6]; trk_tool_velocity(st,nx); if(nx) snprintf(g_status,sizeof(g_status),"T%02u Step %03u Velocity: %u",t+1u,st+1u,nx); else snprintf(g_status,sizeof(g_status),"T%02u Step %03u Velocity: AUTO",t+1u,st+1u); InvalidateRect(hw,0,0); return 0; }
        if (wp == VK_F4) { uint8_t t=g_trk.sel_track%16u; g_trk.aftertouch_out[t]^=1u; snprintf(g_status,sizeof(g_status),"T%02u MIDI Aftertouch (0xD0): %s",t+1u,g_trk.aftertouch_out[t]?"ON":"OFF"); InvalidateRect(hw,0,0); return 0; }
        if (wp == VK_F5) { static uint8_t ms=0; trk_scene_morph_start(ms); snprintf(g_status,sizeof(g_status),"Morphing -> Mute Scene S%u (2 tracks/bar)",ms+1u); ms=(uint8_t)((ms+1u)&7u); InvalidateRect(hw,0,0); return 0; }
    }
    if ((msg == WM_KEYDOWN || msg == WM_SYSKEYDOWN) && ((wp == VK_F9 && (GetKeyState(VK_MENU)&0x8000)==0) || (wp == 'L' && (GetKeyState(VK_CONTROL)&0x8000)!=0))) { g_perf_ui = !g_perf_ui; InvalidateRect(hw, NULL, FALSE); return 0; }
    if (g_perf_ui && (msg == WM_KEYDOWN || msg == WM_SYSKEYDOWN)) {
        trk_song_file_t *s = g_trk.active_slot ? &g_trk.slot_b : &g_trk.slot_a;
        trk_pattern_t *pat = &s->patterns[g_trk.sel_pattern % TRK_PATTERNS_MAX];
        int sh = (GetKeyState(VK_SHIFT) & 0x8000) != 0;
        if (wp == VK_ESCAPE || wp == VK_F9) g_perf_ui = 0;
        else if (wp == VK_SPACE) { if (g_trk.playing) trk_stop(GetTickCount()); else trk_play(); }
        else if (wp == 'S') toggle_solo();
        else if (wp == 'F') g_trk.momentary_fill ^= 1u;
        else if (wp == 'R') { trk_scene_randomize(); snprintf(g_status, sizeof(g_status), "Randomized Live Mute Scene!"); }
        else if (wp == 'M') { trk_tool_macro((uint8_t)((g_trk.macro_val + (sh ? 112u : 16u)) & 127u)); snprintf(g_status, sizeof(g_status), "4-CC Macro: %u/127", g_trk.macro_val); }
        else if (wp == VK_OEM_PLUS || wp == VK_ADD || wp == VK_DOWN) { uint8_t b = (g_trk.queued_pattern!=0xFFu)?g_trk.queued_pattern:g_trk.sel_pattern; trk_queue_pattern((uint8_t)((b+1u)%TRK_PATTERNS_MAX)); }
        else if (wp == VK_OEM_MINUS || wp == VK_SUBTRACT || wp == VK_UP) { uint8_t b = (g_trk.queued_pattern!=0xFFu)?g_trk.queued_pattern:g_trk.sel_pattern; trk_queue_pattern((uint8_t)((b+TRK_PATTERNS_MAX-1u)%TRK_PATTERNS_MAX)); }
        else if (wp >= VK_F1 && wp <= VK_F8) { trk_mute_scene_load((uint8_t)(wp - VK_F1)); snprintf(g_status, sizeof(g_status), "Loaded Mute Scene %d", (int)(wp - VK_F1 + 1)); }
        else if ((wp >= '1' && wp <= '9') || wp == '0') {
            int idx = (wp == '0') ? 9 : (int)(wp - '1');
            if (sh && idx < 6) idx += 10;
            if (idx < 16) { pat->tracks[idx].mute ^= 1u; g_trk.sel_track = (uint8_t)idx; }
        }
        InvalidateRect(hw, NULL, FALSE); return 0;
    }
    if (g_chain_ui && (msg == WM_KEYDOWN || msg == WM_SYSKEYDOWN)) {
        trk_song_file_t *s = g_trk.active_slot ? &g_trk.slot_b : &g_trk.slot_a;
        if (wp == VK_ESCAPE || wp == VK_F7) g_chain_ui = 0;
        else if (wp == VK_UP) g_cpos = g_cpos > 0 ? g_cpos - 1 : (s->chain_len > 0 ? s->chain_len - 1 : 0);
        else if (wp == VK_DOWN) g_cpos = (s->chain_len > 0) ? (g_cpos + 1) % s->chain_len : 0;
        else if (wp == VK_LEFT || wp == VK_RIGHT) trk_chain_edit((uint8_t)g_cpos, (uint8_t)((s->chain[g_cpos].pattern_idx + (wp==VK_RIGHT ? 1u : (TRK_PATTERNS_MAX-1u))) % TRK_PATTERNS_MAX), s->chain[g_cpos].repeats, s->chain_len);
        else if (wp == 'R') trk_chain_edit((uint8_t)g_cpos, s->chain[g_cpos].pattern_idx, (uint8_t)((s->chain[g_cpos].repeats % 8u) + 1u), s->chain_len);
        else if (wp == VK_OEM_PLUS || wp == VK_ADD) { uint8_t cur = g_trk.chain_block_len[g_cpos]; trk_chain_set_len((uint8_t)g_cpos, cur >= 128 ? 0 : (uint8_t)(cur + 4)); }
        else if (wp == VK_OEM_MINUS || wp == VK_SUBTRACT) { uint8_t cur = g_trk.chain_block_len[g_cpos]; trk_chain_set_len((uint8_t)g_cpos, cur == 0 ? 128 : (uint8_t)(cur - 4)); }
        else if (wp == VK_INSERT && s->chain_len < TRK_CHAIN_MAX) { trk_chain_edit(s->chain_len, 0, 1, (uint8_t)(s->chain_len + 1)); g_cpos = s->chain_len - 1; }
        else if (wp == VK_DELETE && s->chain_len > 1) { for (int j = g_cpos; j + 1 < s->chain_len; j++) { s->chain[j] = s->chain[j+1]; g_trk.chain_block_len[j] = g_trk.chain_block_len[j+1]; } s->chain_len--; if (g_cpos >= s->chain_len) g_cpos = s->chain_len - 1; }
        InvalidateRect(hw, NULL, FALSE); return 0;
    }
    if (g_bank_ui && (msg == WM_KEYDOWN || msg == WM_SYSKEYDOWN)) {
        if (wp == VK_ESCAPE || wp == VK_F2) g_bank_ui = 0;
        else if (wp == VK_UP) g_bank = g_bank > 1 ? g_bank - 1 : 16;
        else if (wp == VK_DOWN) g_bank = g_bank < 16 ? g_bank + 1 : 1;
        else if (wp == 'S') bank_io(1);
        else if (wp == VK_RETURN || wp == 'L') { bank_io(0); g_bank_ui = 0; }
        else if (wp == VK_DELETE) { char fn[64]; snprintf(fn,sizeof(fn),"banks/BANK%02d.TRK",g_bank); remove(fn); snprintf(g_status,sizeof(g_status),"Cleared Bank B%02d",g_bank); }
        InvalidateRect(hw, NULL, FALSE); return 0;
    }
    if (g_show_help && (msg == WM_KEYDOWN || msg == WM_SYSKEYDOWN)) {
        if (wp == VK_F10 || wp == VK_ESCAPE) { g_show_help = 0; InvalidateRect(hw, NULL, FALSE); return 0; }
        if (wp == VK_UP) { g_help_scroll--; if(trk_easter_egg_konami(0)){g_theme_mode=3;save_c64_cfg();snprintf(g_status,sizeof(g_status),"SECRET UNLOCKED: C64 SID6581 THEME!");} InvalidateRect(hw, NULL, FALSE); return 0; }
        if (wp == VK_LEFT || wp == VK_RIGHT) { if(trk_easter_egg_konami(wp==VK_LEFT?2:3)){g_theme_mode=3;save_c64_cfg();snprintf(g_status,sizeof(g_status),"SECRET UNLOCKED: C64 SID6581 THEME!");} InvalidateRect(hw, NULL, FALSE); return 0; }
        if (wp == VK_DOWN) { g_help_scroll++; if(trk_easter_egg_konami(1)){g_theme_mode=3;save_c64_cfg();snprintf(g_status,sizeof(g_status),"SECRET UNLOCKED: C64 SID6581 THEME!");} InvalidateRect(hw, NULL, FALSE); return 0; }
        if (wp == VK_PRIOR) { g_help_scroll -= 8; InvalidateRect(hw, NULL, FALSE); return 0; }
        if (wp == VK_NEXT) { g_help_scroll += 8; InvalidateRect(hw, NULL, FALSE); return 0; }
        return 0;
    }
    if (msg == WM_MOUSEWHEEL && g_show_help) {
        g_help_scroll -= (GET_WHEEL_DELTA_WPARAM(wp) / 120) * 3;
        InvalidateRect(hw, NULL, FALSE); return 0;
    }
    if ((msg == WM_KEYDOWN || msg == WM_SYSKEYDOWN) && !(lp & (1<<30))) {
        int ctrl = (GetKeyState(VK_CONTROL) & 0x8000) != 0, alt = (GetKeyState(VK_MENU) & 0x8000) != 0, sh = (GetKeyState(VK_SHIFT) & 0x8000) != 0;
        if (ctrl && wp >= '1' && wp <= '8') { apply_scene((uint8_t)(wp - '1'), sh); InvalidateRect(hw,NULL,FALSE); return 0; }
        if (ctrl && wp=='I') { do_import_mid(hw); InvalidateRect(hw,NULL,FALSE); return 0; }
        if (alt) {
            switch (wp) {
                case 'M': adj_param(9, 1); break;  case 'B': { int m=g_trk.c64_unlocked?4:3; g_theme_mode=(g_theme_mode+1)%m; snprintf(g_status,sizeof(g_status),g_theme_mode==3?"Theme: C64 SID6581":"Theme #%d",g_theme_mode+1); } break;
                case 'Y': { static const char *TN[4]={"NOTE","DRUM","CLK","CVMD (14-bit CV)"}; trk_song_file_t *cs = g_trk.active_slot ? &g_trk.slot_b : &g_trk.slot_a; trk_track_t *ct = &cs->patterns[g_trk.sel_pattern%2].tracks[g_trk.sel_track]; ct->type = (uint8_t)((ct->type + 1u) % 4u); snprintf(g_status,sizeof(g_status),"Track %d Mode: %s",g_trk.sel_track+1,TN[ct->type]); } break;
                case 'H': adj_param(8, -1); break; case 'G': adj_param(8, 1); break;
                case 'W': g_cpre = (g_cpre + 1) % 5; trk_tool_chain_preset((uint8_t)g_cpre); snprintf(g_status,sizeof(g_status),"Chain Preset #%d (len=%u)",g_cpre,s->chain_len); break;
                case '3': if (s->chain_len) { g_cpos = (g_cpos + s->chain_len - 1) % s->chain_len; snprintf(g_status,sizeof(g_status),"Order Pos %d: P%u x%u",g_cpos+1,s->chain[g_cpos].pattern_idx+1,s->chain[g_cpos].repeats); } break;
                case '4': if (s->chain_len) { g_cpos = (g_cpos + 1) % s->chain_len; snprintf(g_status,sizeof(g_status),"Order Pos %d: P%u x%u",g_cpos+1,s->chain[g_cpos].pattern_idx+1,s->chain[g_cpos].repeats); } break;
                case '5': if (s->chain_len) { uint8_t np = ((uint8_t)((s->chain[g_cpos].pattern_idx + (wp==VK_RIGHT ? 1u : (TRK_PATTERNS_MAX-1u))) % TRK_PATTERNS_MAX)) & 1u; trk_chain_edit((uint8_t)g_cpos, np, s->chain[g_cpos].repeats, s->chain_len); snprintf(g_status,sizeof(g_status),"Order Pos %d -> P%u x%u",g_cpos+1,np+1,s->chain[g_cpos].repeats); } break;
                case '7': { static const char *CD[12]={"1/8","1/4","1/3","1/2","2/3","1x","3/2","2x","3x","4x","6x","8x"}; uint8_t nd=trk_step_clk_div(pat->tracks[g_trk.sel_track].clk_div,-1); pat->tracks[g_trk.sel_track].clk_div=nd; snprintf(g_status,sizeof(g_status),"Track %u Clock: %s",g_trk.sel_track+1u,CD[nd%12u]); } break;
                case VK_RETURN: toggle_fs(hw); break;
                case VK_OEM_MINUS: case VK_SUBTRACT: trk_tool_clk_offset(-1); snprintf(g_status,sizeof(g_status),"Clock Offset: %+d ms",s->clk_offset_ms); break;
                case VK_OEM_PLUS: case VK_ADD: trk_tool_clk_offset(1); snprintf(g_status,sizeof(g_status),"Clock Offset: %+d ms",s->clk_offset_ms); break;
                case '8': { static const char *CD[12]={"1/8","1/4","1/3","1/2","2/3","1x","3/2","2x","3x","4x","6x","8x"}; uint8_t nd=trk_step_clk_div(pat->tracks[g_trk.sel_track].clk_div,1); pat->tracks[g_trk.sel_track].clk_div=nd; snprintf(g_status,sizeof(g_status),"Track %u Clock: %s",g_trk.sel_track+1u,CD[nd%12u]); } break;
                case '6': if (s->chain_len) { uint8_t nr = (uint8_t)((s->chain[g_cpos].repeats % 8u) + 1u); trk_chain_edit((uint8_t)g_cpos, s->chain[g_cpos].pattern_idx, nr, s->chain_len); snprintf(g_status,sizeof(g_status),"Order Pos %d -> P%u x%u",g_cpos+1,s->chain[g_cpos].pattern_idx+1,nr); } break; case 'N': adj_param(14, 1); break; case 'V': adj_param(15, 1); break;
                case VK_OEM_COMMA: adj_param(19, -1); break; case VK_OEM_PERIOD: adj_param(19, 1); break;
                case 'P': g_audition = !g_audition; snprintf(g_status,sizeof(g_status),g_audition?"Note Preview: ON":"Note Preview: OFF (Silent)"); break;  case 'S': toggle_solo(); break;  case 'D': adj_param(10, 1); break;
                case 'C': adj_param(11, 1); break; case 'T': adj_param(12, 1); break;
                case 'K': adj_param(13, 1); break;
                case VK_F1: cycle_midi_out(); break; case VK_F2: if (alt) { g_bank_ui ^= 1; break; } cycle_midi_in(); break;
                case VK_F3: g_bank = (g_bank == 1 ? 16 : g_bank - 1); snprintf(g_status,sizeof(g_status),"Live Bank B%02d (Alt+F5 Save / Alt+F6 Load)",g_bank); break;
                case VK_F4: g_bank = (g_bank == 16 ? 1 : g_bank + 1); snprintf(g_status,sizeof(g_status),"Live Bank B%02d (Alt+F5 Save / Alt+F6 Load)",g_bank); break;
                case VK_F5: { _mkdir("banks"); char bf[32]; snprintf(bf,sizeof(bf),"banks\\BANK%02d.TRK",g_bank); static uint8_t b[sizeof(trk_song_file_t)+64]; uint32_t bl=trk_serialize_song(b,sizeof(b)); FILE *f=fopen(bf,"wb"); if(f&&bl>0){fwrite(b,1,bl,f);fclose(f);snprintf(g_status,sizeof(g_status),"Saved %s",bf);} } break;
                case VK_F6: { char bf[32]; snprintf(bf,sizeof(bf),"banks\\BANK%02d.TRK",g_bank); FILE *f=fopen(bf,"rb"); if(f){static uint8_t b[sizeof(trk_song_file_t)+64]; size_t rl=fread(b,1,sizeof(b),f); fclose(f); trk_deserialize_song(b,(uint32_t)rl); snprintf(g_status,sizeof(g_status),"Loaded %s",bf);} else snprintf(g_status,sizeof(g_status),"Empty Bank: %s",bf); } break; case 'E': trk_tool_euclidean(5,16,60); break;
                case 'A': trk_tool_arp_dir(0,0); break; case 'L': trk_tool_auto_lfo(0); break;
                case 'J': { static uint8_t vgm=0; static const char *VN[4]={"4/4 Off-Beat","3/4 Waltz","Triangle LFO","Polyrhythm 5"}; trk_tool_vel_groove(vgm); snprintf(g_status,sizeof(g_status),"Velocity Groove: %s",VN[vgm]); vgm=(uint8_t)((vgm+1u)&3u); } break;
                case 'O': trk_tool_octavize(0); break; case 'R': trk_tool_reverse(); break;
                case 'I': trk_tool_invert(); break;
                case 'F': { trk_song_file_t *cs = g_trk.active_slot ? &g_trk.slot_b : &g_trk.slot_a; trk_track_t *ct = &cs->patterns[g_trk.sel_pattern % TRK_PATTERNS_MAX].tracks[g_trk.sel_track]; uint8_t nf = (ct->pitch_follow + 1u) % 5u; trk_tool_pitch_follow(nf); snprintf(g_status,sizeof(g_status),nf?"Track %d Follows T%02u Pitch":"Track %d Pitch Follow: OFF",g_trk.sel_track+1,nf); } break;
                case 'X': { static uint8_t rp=0; const char* nm=trk_tool_rhythm_preset(rp++); snprintf(g_status,sizeof(g_status),"Rhythm: %s",nm); } break;
                case 'U': trk_tool_humanize(2); snprintf(g_status,sizeof(g_status),"Humanized track"); break;
                case 'Z': g_zoom_mode = (uint8_t)((g_zoom_mode + 1) & 3); break;
                case 'Q': { uint8_t nq=(uint8_t)((g_trk.sel_pattern+1)%TRK_PATTERNS_MAX); trk_queue_pattern(nq); snprintf(g_status,sizeof(g_status),"Queued Pattern P%u (bar boundary)", nq+1); } break;
                case '1': case VK_OEM_4: trk_set_active_tracks(s->active_tracks > 1 ? s->active_tracks - 1 : 1); break;
                case '2': case VK_OEM_6: trk_set_active_tracks(s->active_tracks < 16 ? s->active_tracks + 1 : 16); break;
                case VK_UP: trk_step_cursor(-1); break;
                case VK_LEFT: trk_tool_rotate(-1); break; case VK_RIGHT: trk_tool_rotate(1); break;
            }
            InvalidateRect(hw,NULL,FALSE); return 0;
        }
        if (ctrl && wp=='T') { g_trk.midi_thru ^= 1u; snprintf(g_status,sizeof(g_status),"Soft MIDI Thru: %s",g_trk.midi_thru?"ON":"OFF"); InvalidateRect(hw,NULL,FALSE); return 0; }
        if (ctrl && wp=='P') { static uint8_t dp=0; const char* nm=trk_load_demo_preset(dp++); snprintf(g_status,sizeof(g_status),"Preset: %s",nm); InvalidateRect(hw,NULL,FALSE); return 0; }
        if (ctrl && wp=='Z') { trk_tool_undo(); InvalidateRect(hw,NULL,FALSE); return 0; }
        if (ctrl && wp=='K') { static uint8_t bl=4; trk_copy_block(g_trk.sel_step, bl); snprintf(g_status,sizeof(g_status),"Copied %u-step block @ %03u (Ctrl+K cycles 4/8/16)", bl, g_trk.sel_step); bl=(bl==4?8:(bl==8?16:4)); InvalidateRect(hw,NULL,FALSE); return 0; }
        if (ctrl && wp=='L') { trk_save_undo(); trk_paste_block(g_trk.sel_step); snprintf(g_status,sizeof(g_status),"Pasted block @ %03u", g_trk.sel_step); InvalidateRect(hw,NULL,FALSE); return 0; }
        if (ctrl && wp=='S') { do_save_trk(hw); InvalidateRect(hw,NULL,FALSE); return 0; }
        if (ctrl && wp=='Q') { g_confirm_quit = 1; InvalidateRect(hw,NULL,FALSE); return 0; }
        if (ctrl && wp=='M') { g_show_menu = !g_show_menu; SetMenu(hw, g_show_menu ? g_menu_bar : NULL); DrawMenuBar(hw); return 0; }
        if (ctrl && wp=='N') { trk_init(); trk_set_active_tracks(16); snprintf(g_status,sizeof(g_status),"New Song"); InvalidateRect(hw,NULL,FALSE); return 0; }
        if (ctrl && wp=='O') { do_open_trk(hw); InvalidateRect(hw,NULL,FALSE); return 0; }
        if (ctrl && wp==VK_DELETE) { trk_tool_clear(sh); snprintf(g_status,sizeof(g_status),sh?"Cleared Pattern":"Cleared Track"); InvalidateRect(hw,NULL,FALSE); return 0; }
        if (ctrl && wp=='C') { if (sh) trk_copy_pattern(); else trk_copy_track(); snprintf(g_status,sizeof(g_status),sh?"Copied Pattern":"Copied Track"); InvalidateRect(hw,NULL,FALSE); return 0; }
        if (ctrl && wp=='E') { static uint8_t mb[32768]; uint32_t ml=trk_export_mid(mb,sizeof(mb)); FILE *f=fopen("export.mid","wb"); if(f&&ml>0){fwrite(mb,1,ml,f);fclose(f);snprintf(g_status,sizeof(g_status),"Exported export.mid (%u B)",ml);} InvalidateRect(hw,NULL,FALSE); return 0; }
        if (alt && wp==VK_BACK) { if(sh) trk_pattern_snapshot(); else trk_pattern_reload(); snprintf(g_status,sizeof(g_status),sh?"Pattern Snapshot Saved":"Pattern Reloaded"); InvalidateRect(hw,NULL,FALSE); return 0; }
        if (ctrl && wp=='V') { if (sh) trk_paste_pattern(); else trk_paste_track(); snprintf(g_status,sizeof(g_status),sh?"Pasted Pattern":"Pasted Track"); InvalidateRect(hw,NULL,FALSE); return 0; }
        if (ctrl && (wp==VK_OEM_PLUS || wp==VK_ADD || wp==VK_PRIOR)) { if (g_font_adj < 16) g_font_adj += 2; InvalidateRect(hw,NULL,FALSE); return 0; }
        if (ctrl && (wp==VK_OEM_MINUS || wp==VK_SUBTRACT || wp==VK_NEXT)) { if (g_font_adj > -6) g_font_adj -= 2; InvalidateRect(hw,NULL,FALSE); return 0; }
        if (ctrl && wp=='0') { g_font_adj = 0; InvalidateRect(hw,NULL,FALSE); return 0; }
        switch (wp) {
            case VK_SPACE: if (g_trk.playing) trk_stop(GetTickCount()); else trk_play(); break;
            case VK_ESCAPE: if (g_show_help) g_show_help = 0; else trk_midi_panic(); break;
            case VK_UP: trk_step_cursor(-1); break;
            case VK_DOWN: trk_step_cursor(1); break;
            case VK_LEFT: if (g_trk.sel_track > 0) g_trk.sel_track--; break;
            case VK_RIGHT: if (g_trk.sel_track + 1 < s->active_tracks) g_trk.sel_track++; break;
            case VK_DELETE: case VK_BACK: trk_save_undo(); pat->tracks[g_trk.sel_track].steps[g_trk.sel_step].active = 0;
                pat->tracks[g_trk.sel_track].steps[g_trk.sel_step].tie = 0; trk_step_cursor(1); break;
            case 'T': trk_enter_tie(); trk_step_cursor(1); break;
            case VK_OEM_PLUS: case VK_ADD: if (s->bpm < 240) s->bpm++; break;
            case VK_OEM_MINUS: case VK_SUBTRACT: if (s->bpm > 40) s->bpm--; break;
            case VK_F1: case VK_NEXT: if (g_trk.octave > -2) g_trk.octave--; break;
            case VK_F2: if (alt) { g_bank_ui ^= 1; break; } case VK_PRIOR: if (g_trk.octave < 3) g_trk.octave++; break;
            case VK_F3: adj_param(0, 1); break; case VK_F4: adj_param(1, 1); break;
            case VK_F5: adj_param(2, 1); break; case VK_F6: adj_param(3, 1); break;
            case VK_F7: if (alt) { g_chain_ui ^= 1; break; } adj_param(4, 1); break; case VK_F8: if (alt) { uint8_t t=g_trk.sel_track%TRK_MAX_TRACKS; uint8_t np=(uint8_t)((g_trk.cv_pol[t]+1u)%3u); static const char *PN[3]={"BIPOLAR (-1..+1V)","UNIPOLAR (0..+2V)","INVERT / DUCKING"}; trk_tool_cv_pol(np); snprintf(g_status,sizeof(g_status),"Track %u CVMOD: %s",t+1u,PN[np]); break; } adj_param(5, 1); break;
            case VK_F9: if (alt) { uint8_t t=g_trk.sel_track%TRK_MAX_TRACKS; uint8_t ns=(uint8_t)((g_trk.cv_slew[t]+1u)&3u); static const char *SN[4]={"OFF","FAST","MED","SLOW"}; trk_tool_cv_slew(ns); snprintf(g_status,sizeof(g_status),"Track %u CV Slew: %s",t+1u,SN[ns]); break; } adj_param(6, 1); break;
            case VK_F10: g_show_help = !g_show_help; break; case VK_F11: if (alt) { trk_tool_step_rec(!g_trk.step_rec); snprintf(g_status,sizeof(g_status),"MIDI-In Step Rec: %s",g_trk.step_rec?"ON":"OFF"); break; } adj_param(7, -1); break; case VK_F12: adj_param(7, 1); break;
            case VK_TAB:
                if (GetKeyState(VK_CONTROL) & 0x8000) trk_switch_slot(g_trk.active_slot ^ 1u);
                else if (sh) { uint8_t nq=(uint8_t)((g_trk.sel_pattern + 1) % TRK_PATTERNS_MAX); trk_queue_pattern(nq); snprintf(g_status,sizeof(g_status),"Queued Pattern P%u (bar boundary)", nq+1); }
                else g_trk.sel_pattern = (uint8_t)((g_trk.sel_pattern + 1) % TRK_PATTERNS_MAX);
                break;
            default: { if (alt || ctrl) break; int sm = key_semi(wp); if (sm >= 0) { enter_note_step((uint8_t)(48 + g_trk.octave * 12 + sm), 100u); } break; }
        }
        InvalidateRect(hw, NULL, FALSE); return 0;
    }
    if (msg == WM_PAINT) { PAINTSTRUCT ps; HDC hdc = BeginPaint(hw, &ps); RECT rc; GetClientRect(hw, &rc); render_tracker(hdc, &rc); EndPaint(hw, &ps); return 0; }
    if (msg == WM_DESTROY) { KillTimer(hw, 1); if (g_midi_in) { midiInStop(g_midi_in); midiInClose(g_midi_in); }
    if (g_midi_out) { trk_midi_panic(); midiOutClose(g_midi_out); } PostQuitMessage(0); return 0; }
    return DefWindowProcA(hw, msg, wp, lp);
}

int WINAPI WinMain(HINSTANCE hi, HINSTANCE hp, LPSTR lc, int ns) {
    (void)hp; (void)lc; trk_init(); trk_set_active_tracks(16); open_midi_device(MIDI_MAPPER);
    HMENU bar = CreateMenu(), fm = CreatePopupMenu(), em = CreatePopupMenu(), tm = CreatePopupMenu(), mm = CreatePopupMenu();
    AppendMenuA(fm,MF_STRING,IDM_FILE_NEW,"&New"); AppendMenuA(fm,MF_STRING,IDM_FILE_OPEN,"&Open .TRK...\tCtrl+O");
    AppendMenuA(fm,MF_STRING,IDM_FILE_SAVE,"&Save .TRK...\tCtrl+S"); AppendMenuA(fm,MF_STRING,IDM_FILE_IMPORT_MID,"&Import .MID...");
    AppendMenuA(fm,MF_STRING,IDM_FILE_EXIT,"E&xit"); AppendMenuA(bar,MF_POPUP,(UINT_PTR)fm,"&File");
    AppendMenuA(em,MF_STRING,IDM_EDIT_UNDO,"&Undo\tCtrl+Z"); AppendMenuA(em,MF_STRING,IDM_EDIT_COPY_TRK,"Copy Track");
    AppendMenuA(em,MF_STRING,IDM_EDIT_PASTE_TRK,"Paste Track"); AppendMenuA(em,MF_STRING,IDM_EDIT_CLEAR_TRK,"Clear Track");
    AppendMenuA(em,MF_STRING,IDM_EDIT_CLEAR_PAT,"Clear Pattern"); AppendMenuA(bar,MF_POPUP,(UINT_PTR)em,"&Edit");
    AppendMenuA(tm,MF_STRING,IDM_TOOL_EUCLID,"Euclidean 5/16"); AppendMenuA(tm,MF_STRING,IDM_TOOL_ARP_UP,"Arp Maj UP");
    AppendMenuA(tm,MF_STRING,IDM_TOOL_ARP_DN,"Arp Min DN"); AppendMenuA(tm,MF_STRING,IDM_TOOL_LFO_TRI,"Auto-LFO Tri");
    AppendMenuA(tm,MF_STRING,IDM_TOOL_LFO_RAMP,"Auto-LFO Ramp"); AppendMenuA(tm,MF_STRING,IDM_TOOL_OCTAVIZE,"Rand/Octavize");
    AppendMenuA(tm,MF_STRING,IDM_TOOL_TRANS_UP,"Transpose +1"); AppendMenuA(tm,MF_STRING,IDM_TOOL_TRANS_DN,"Transpose -1");
    AppendMenuA(tm,MF_STRING,IDM_TOOL_REVERSE,"Reverse"); AppendMenuA(tm,MF_STRING,IDM_TOOL_INVERT,"Invert");
    AppendMenuA(bar,MF_POPUP,(UINT_PTR)tm,"&Tools");
    AppendMenuA(mm,MF_STRING,IDM_MIDI_BASE,"MIDI Mapper");
    for (UINT i = 0; i < midiOutGetNumDevs(); i++) { MIDIOUTCAPSA c; if (midiOutGetDevCapsA(i,&c,sizeof(c))==MMSYSERR_NOERROR) AppendMenuA(mm,MF_STRING,IDM_MIDI_BASE+1+i,c.szPname); }
    AppendMenuA(mm,MF_STRING,IDM_MIDI_PANIC,"MIDI Panic\tEsc"); AppendMenuA(bar,MF_POPUP,(UINT_PTR)mm,"&MIDI Out");

    HMENU mim = CreatePopupMenu();
    AppendMenuA(mim,MF_STRING,IDM_MIDI_IN_OFF,"MIDI In: OFF");
    for (UINT i = 0; i < midiInGetNumDevs(); i++) { MIDIINCAPSA ic; if (midiInGetDevCapsA(i,&ic,sizeof(ic))==MMSYSERR_NOERROR) AppendMenuA(mim,MF_STRING,IDM_MIDI_IN_BASE+i,ic.szPname); }
    AppendMenuA(bar,MF_POPUP,(UINT_PTR)mim,"&MIDI In");
    WNDCLASSA wc = {0}; wc.lpfnWndProc = WndProc; wc.hInstance = hi; wc.hCursor = LoadCursor(NULL, IDC_ARROW); wc.lpszClassName = "EuroTRK_PC";
    RegisterClassA(&wc);
    g_menu_bar = bar;
    g_hwnd = CreateWindowExA(0, wc.lpszClassName, "EuroTRK PC v2.5.2 - 16-Track Eurorack & MIDI Tracker",
        WS_OVERLAPPEDWINDOW, CW_USEDEFAULT, CW_USEDEFAULT, 1280, 760, NULL, NULL, hi, NULL);
    ShowWindow(g_hwnd, ns); UpdateWindow(g_hwnd);
    MSG m; while (GetMessageA(&m, NULL, 0, 0)) { TranslateMessage(&m); DispatchMessage(&m); }
    return (int)m.wParam;
}
