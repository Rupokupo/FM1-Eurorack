#include <X11/Xft/Xft.h>
#include <alloca.h>
#include <X11/Xlib.h>
#include <X11/Xutil.h>
#include <X11/keysym.h>
#include <alsa/asoundlib.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>
#include <sys/stat.h>
static int g_bank = 1, g_cpos = 0, g_cpre = 0;
#include "../firmware/src/tracker.h"

static snd_seq_t *g_seq = NULL;
static int g_out_port = -1, g_in_port = -1, g_dest_c = -1, g_dest_p = -1, g_dest_idx = 0;
static char g_midi_name[48] = "ALSA Virtual Port";
static char g_status[112] = "EuroTRK Linux v2.5.1 | Space:Play | Alt+Y:CVMOD | F10:Help";
static int g_preview = 0, g_help = 0, g_bank_ui = 0, g_chain_ui = 0, g_perf_ui = 0, g_hscroll = 0, g_zoom = 0, g_theme = 1, g_quit = 0;

static void alsa_connect(int target) {
    if (!g_seq) return;
    if (g_dest_c >= 0) { snd_seq_disconnect_to(g_seq, g_out_port, g_dest_c, g_dest_p); g_dest_c = -1; }
    snd_seq_client_info_t *ci; snd_seq_port_info_t *pi;
    snd_seq_client_info_alloca(&ci); snd_seq_port_info_alloca(&pi);
    snd_seq_client_info_set_client(ci, -1);
    int idx = 0, cnt = 0;
    while (snd_seq_query_next_client(g_seq, ci) >= 0) {
        int c = snd_seq_client_info_get_client(ci);
        if (c == snd_seq_client_id(g_seq) || c == 0) continue;
        snd_seq_port_info_set_client(pi, c); snd_seq_port_info_set_port(pi, -1);
        while (snd_seq_query_next_port(g_seq, pi) >= 0) {
            unsigned int cap = snd_seq_port_info_get_capability(pi);
            if ((cap & SND_SEQ_PORT_CAP_WRITE) && (cap & SND_SEQ_PORT_CAP_SUBS_WRITE)) {
                if (idx == target) {
                    g_dest_c = c; g_dest_p = snd_seq_port_info_get_port(pi);
                    snd_seq_connect_to(g_seq, g_out_port, g_dest_c, g_dest_p);
                    snprintf(g_midi_name, sizeof(g_midi_name), "%s", snd_seq_port_info_get_name(pi));
                    g_dest_idx = idx; return;
                }
                idx++; cnt++;
            }
        }
    }
    if (cnt > 0 && target > 0) { alsa_connect(0); return; }
    snprintf(g_midi_name, sizeof(g_midi_name), "ALSA Out (Unconnected)"); g_dest_idx = 0;
}

static void init_alsa(void) {
    /* quiet ALSA in WSL */
    if (snd_seq_open(&g_seq, "default", SND_SEQ_OPEN_DUPLEX, SND_SEQ_NONBLOCK) < 0) { g_seq = NULL; return; }
    snd_seq_set_client_name(g_seq, "EuroTRK");
    g_out_port = snd_seq_create_simple_port(g_seq, "Out", SND_SEQ_PORT_CAP_READ|SND_SEQ_PORT_CAP_SUBS_READ, SND_SEQ_PORT_TYPE_MIDI_GENERIC);
    g_in_port = snd_seq_create_simple_port(g_seq, "In", SND_SEQ_PORT_CAP_WRITE|SND_SEQ_PORT_CAP_SUBS_WRITE, SND_SEQ_PORT_TYPE_MIDI_GENERIC);
    alsa_connect(0);
}



static unsigned long rgb(uint8_t r, uint8_t g, uint8_t b) { return ((unsigned long)r << 16) | ((unsigned long)g << 8) | b; }
static void save_c64_cfg(void) { FILE *f=fopen(".eurotrk_c64","wb"); if(f){fwrite("1",1,1,f);fclose(f);} }
static void load_c64_cfg(void) { FILE *f=fopen(".eurotrk_c64","rb"); if(f){fclose(f);g_trk.c64_unlocked=1u;} }
static unsigned long thm(unsigned long bnk, unsigned long gry, unsigned long drk) { if(g_theme==3) return rgb(53,40,121); return g_theme == 0 ? bnk : (g_theme == 1 ? gry : drk); }

static void note_name(uint8_t n, char *o) {
    static const char *N[12] = {"C-","C#","D-","D#","E-","F-","F#","G-","G#","A-","A#","B-"};
    int oct = (int)(n / 12u) - 1;
    snprintf(o, 6, "%s%d", N[n % 12u], oct < 0 ? 0 : oct);
}

static int g_emb = 0;
static void file_action(int mode) {
    char cmd[512], path[256] = {0};
    if (g_emb) { strcpy(path, mode == 2 ? "import.mid" : "AAA001.TRK"); goto direct_io; }
    if (mode == 0) strcpy(cmd, "zenity --file-selection --title='Open EuroTRK (.trk)' --file-filter='*.trk' 2>/dev/null");
    else if (mode == 1) strcpy(cmd, "zenity --file-selection --save --confirm-overwrite --filename='AAA001.TRK' --title='Save EuroTRK (.trk)' 2>/dev/null");
    else strcpy(cmd, "zenity --file-selection --title='Import MIDI (.mid)' --file-filter='*.mid *.midi' 2>/dev/null");
    FILE *p = popen(cmd, "r");
    if (p && fgets(path, sizeof(path), p)) { size_t l = strlen(path); while (l > 0 && (path[l-1] == '\n' || path[l-1] == '\r')) path[--l] = 0; }
    if (p) pclose(p);
    if (!path[0]) strcpy(path, mode == 2 ? "import.mid" : "AAA001.TRK");
direct_io:
    if (mode == 0) {
        FILE *f = fopen(path, "rb");
        if (f) { static uint8_t b[sizeof(trk_song_file_t)+64]; size_t n = fread(b,1,sizeof(b),f); fclose(f);
            snprintf(g_status, sizeof(g_status), trk_deserialize_song(b,(uint32_t)n) ? "Loaded: %s" : "Invalid TRK2: %s", path);
        } else snprintf(g_status, sizeof(g_status), "Not found: %s", path);
    } else if (mode == 1) {
        static uint8_t b[sizeof(trk_song_file_t)+64]; uint32_t len = trk_serialize_song(b, sizeof(b));
        FILE *f = fopen(path, "wb");
        if (f && len > 0) { fwrite(b,1,len,f); fclose(f); snprintf(g_status, sizeof(g_status), "Saved: %s", path); }
    } else {
        FILE *f = fopen(path, "rb");
        if (f) {
            fseek(f, 0, SEEK_END); long sz = ftell(f); fseek(f, 0, SEEK_SET);
            if (sz > 0 && sz < 1024*1024) {
                uint8_t *mb = (uint8_t *)malloc((size_t)sz);
                if (mb && fread(mb,1,(size_t)sz,f) == (size_t)sz && trk_import_mid(mb,(size_t)sz))
                    snprintf(g_status, sizeof(g_status), "Imported MIDI: %s", path);
                free(mb);
            }
            fclose(f);
        } else snprintf(g_status, sizeof(g_status), "Place import.mid in folder or install zenity");
    }
}

#include "help_lines.h"

void trk_hw_midi_send(uint8_t status, uint8_t d1, uint8_t d2) {
    if (!g_seq || g_out_port < 0) return;
    snd_seq_event_t ev; snd_seq_ev_clear(&ev);
    snd_seq_ev_set_source(&ev, g_out_port); snd_seq_ev_set_subs(&ev); snd_seq_ev_set_direct(&ev);
    uint8_t st = status & 0xF0u, ch = status & 0x0Fu;
    if (st == 0x90u) snd_seq_ev_set_noteon(&ev, ch, d1 & 0x7Fu, d2 & 0x7Fu);
    else if (st == 0x80u) snd_seq_ev_set_noteoff(&ev, ch, d1 & 0x7Fu, d2 & 0x7Fu);
    else if (st == 0xB0u) snd_seq_ev_set_controller(&ev, ch, d1 & 0x7Fu, d2 & 0x7Fu);
    else if (st == 0xC0u) snd_seq_ev_set_pgmchange(&ev, ch, d1 & 0x7Fu);
    else if (st == 0xE0u) snd_seq_ev_set_pitchbend(&ev, ch, ((int)(d1 & 0x7Fu) | ((int)(d2 & 0x7Fu) << 7)) - 8192);
    else return;
    snd_seq_event_output_direct(g_seq, &ev);
}

void trk_hw_midi_realtime(uint8_t msg) {
    if (!g_seq || g_out_port < 0) return;
    snd_seq_event_t ev; snd_seq_ev_clear(&ev);
    snd_seq_ev_set_source(&ev, g_out_port); snd_seq_ev_set_subs(&ev); snd_seq_ev_set_direct(&ev);
    if (msg == 0xF8u) ev.type = SND_SEQ_EVENT_CLOCK;
    else if (msg == 0xFAu) ev.type = SND_SEQ_EVENT_START;
    else if (msg == 0xFCu) ev.type = SND_SEQ_EVENT_STOP;
    else return;
    snd_seq_event_output_direct(g_seq, &ev);
}

static void poll_alsa_in(int *dirty) {
    if (!g_seq) return;
    snd_seq_event_t *ev = NULL;
    while (snd_seq_event_input(g_seq, &ev) >= 0 && ev) {
        if (ev->type == SND_SEQ_EVENT_CLOCK) trk_midi_rx_realtime(0xF8u, 0);
        else if (ev->type == SND_SEQ_EVENT_START) trk_midi_rx_realtime(0xFAu, 0);
        else if (ev->type == SND_SEQ_EVENT_STOP) trk_midi_rx_realtime(0xFCu, 0);
        else if (ev->type == SND_SEQ_EVENT_NOTEON && ev->data.note.velocity > 0 && g_trk.step_rec) { trk_midi_rx_note(ev->data.note.note, ev->data.note.velocity); *dirty = 1; }
        else if (ev->type == SND_SEQ_EVENT_NOTEON && ev->data.note.velocity > 0) {
            trk_midi_thru((uint8_t)(0x90u | (ev->data.note.channel & 0x0Fu)), ev->data.note.note, ev->data.note.velocity);
            trk_song_file_t *s = g_trk.active_slot ? &g_trk.slot_b : &g_trk.slot_a;
            trk_track_t *tr = &s->patterns[g_trk.sel_pattern % TRK_PATTERNS_MAX].tracks[g_trk.sel_track];
            trk_step_t *st = &tr->steps[g_trk.sel_step];
            st->active = 1; st->tie = 0; st->note = ev->data.note.note & 0x7Fu; st->prob_2pct = 50;
            trk_step_cursor(1);
            *dirty = 1;
        }
    }
}

static XftDraw *g_xft = NULL; static XftFont *g_fnt = NULL; static XftColor g_xc;
static unsigned long g_cur_col = 0xFFFFFF;
static void xft_txt(Display *dpy, int x, int y, const char *str, int len) {
    (void)len;
    XRenderColor rc = {((g_cur_col>>16)&0xFF)*257, ((g_cur_col>>8)&0xFF)*257, (g_cur_col&0xFF)*257, 65535};
    XftColorAllocValue(dpy, DefaultVisual(dpy,0), DefaultColormap(dpy,0), &rc, &g_xc);
    XftDrawStringUtf8(g_xft, &g_xc, g_fnt, x, y, (const FcChar8*)str, (int)strlen(str));
    XftColorFree(dpy, DefaultVisual(dpy,0), DefaultColormap(dpy,0), &g_xc);
}
static void render_ui(Display *dpy, Window win, Pixmap pix, GC gc, int w, int h) {
    trk_song_file_t *s = g_trk.active_slot ? &g_trk.slot_b : &g_trk.slot_a;
    trk_pattern_t *pat = &s->patterns[g_trk.sel_pattern % TRK_PATTERNS_MAX];
    trk_track_t *tr = &pat->tracks[g_trk.sel_track];
    unsigned long bg_main = thm(rgb(46,54,42), rgb(64,64,64), rgb(26,30,38));
    unsigned long bg_beat = thm(rgb(56,65,51), rgb(74,74,74), rgb(34,40,50));
    unsigned long bg_cur  = thm(rgb(185,170,120), rgb(215,215,215), rgb(0,185,220));
    unsigned long fg_txt  = rgb(255,255,255), fg_dim = rgb(170,170,170);

    XSetForeground(dpy, gc, bg_main);
    XFillRectangle(dpy, win, gc, 0, 0, (unsigned)w, (unsigned)h);

    char top[256];
    snprintf(top, sizeof(top), "EUROTRK LINUX v2.5.1 | SONG:%.8s | PAT:P%u | BPM:%u | OCT:%d | [%s] | %s",
             s->name, (g_trk.sel_pattern % TRK_PATTERNS_MAX) + 1, s->bpm, g_trk.octave, g_trk.playing ? "PLAYING" : "STOPPED", g_midi_name);
    g_cur_col = fg_txt; xft_txt(dpy, 10, 18, top, (int)strlen(top));

    int vcnt = g_zoom == 1 ? 1 : (g_zoom == 2 ? 8 : (g_zoom == 3 ? 4 : 16));
    int start_t = 0;
    if (vcnt < 16) {
        start_t = (int)g_trk.sel_track - vcnt / 2;
        if (start_t < 0) start_t = 0;
        if (start_t + vcnt > 16) start_t = 16 - vcnt;
    }
    int left_m = 46, cw = (w - left_m - 12) / vcnt, rh = 22, ty = 58;

    for (int i = 0; i < vcnt; i++) {
        int t = start_t + i, x = left_m + i * cw;
        const char *tp = pat->tracks[t].mute ? "MUT" : (pat->tracks[t].type == 3 ? "CVM" : (pat->tracks[t].type == 2 ? "CLK" : (pat->tracks[t].type == 1 ? "TRG" : "")));
        char th[24]; snprintf(th, sizeof(th), "T%02d C%02d %s", t + 1, pat->tracks[t].midi_ch + 1, tp);
        if (t == g_trk.sel_track) {
            XSetForeground(dpy, gc, bg_cur); XFillRectangle(dpy, win, gc, x, ty - 13, cw - 3, 17);
            XSetForeground(dpy, gc, rgb(15,15,15)); g_cur_col = rgb(15,15,15);
        } else {
            g_cur_col = pat->tracks[t].mute ? rgb(255,110,110) : fg_txt; XSetForeground(dpy, gc, g_cur_col);
        }
        xft_txt(dpy, x + 3, ty, th, (int)strlen(th));
    }

    int vr = (h - 135) / rh; if (vr < 8) vr = 8;
    int top_s = (int)g_trk.sel_step - vr / 2;
    if (top_s < 0) top_s = 0;
    if (top_s + vr > 128) top_s = 128 - vr;

    for (int r = 0; r < vr; r++) {
        int stp = top_s + r, y = ty + 20 + r * rh;
        if (stp % 4 == 0) {
            XSetForeground(dpy, gc, bg_beat);
            XFillRectangle(dpy, win, gc, 6, y - 14, w - 12, rh - 1);
        }
        char rn[12]; snprintf(rn, sizeof(rn), "%03d%s", stp, (g_trk.playing && stp == (int)g_trk.cur_step[g_trk.sel_track]) ? ">" : " ");
        g_cur_col = (g_trk.playing && stp == (int)g_trk.cur_step[g_trk.sel_track]) ? rgb(120,255,140) : fg_dim; XSetForeground(dpy, gc, g_cur_col);
        xft_txt(dpy, 10, y, rn, (int)strlen(rn));

        for (int i = 0; i < vcnt; i++) {
            int t = start_t + i, x = left_m + i * cw;
            trk_step_t *st = &pat->tracks[t].steps[stp];
            int ic = (t == g_trk.sel_track && stp == g_trk.sel_step);
            if (ic) { XSetForeground(dpy, gc, bg_cur); XFillRectangle(dpy, win, gc, x, y - 14, cw - 3, rh - 1); }
            char cell[20] = "--- .";
            if (st->tie) strcpy(cell, "=== .");
            else if (st->active) { char nn[8]; note_name(st->note, nn); snprintf(cell, sizeof(cell), "%s %c", nn, st->accent == 2 ? '!' : (st->glide ? '~' : '.')); }
            g_cur_col = ic ? rgb(15,15,15) : (st->active || st->tie ? fg_txt : fg_dim); XSetForeground(dpy, gc, g_cur_col);
            xft_txt(dpy, x + 3, y, cell, (int)strlen(cell));
        }
    }

    trk_step_t *cs = &tr->steps[g_trk.sel_step];
    static const char *DIRS[4] = {"FWD","REV","PNG","RND"}, *CHDS[6] = {"OFF","MAJ","MIN","SUS","7TH","OCT"}, *TYPS[4] = {"NOTE","TRIG","CLK","CVMD"};
    static const char *CONDS[12]={"ALL","1/2","2/2","1/4","4/4","1ST","!1ST","FIL","!FIL","PRE","!PRE","---"};
    static const char *ACCS[3]={"NORM","SOFT","ACC!"}, *SCLS[7]={"CHR","MAJ","MIN","PNT","DOR","MIX","PHR"};
    char b1[256], b2[256];
    snprintf(b1, sizeof(b1), "PROB:%03u%% | RATCH:%ux | COND:%-4s | ACC:%-4s | GLIDE:%s | DLY:%u/6 | CC74:%u | LEN:%03u | CH:%02u | %s",
             cs->prob_2pct*2, cs->ratchet?cs->ratchet:1, CONDS[cs->cond%12], ACCS[cs->accent%3], cs->glide?"ON ":"OFF",
             cs->delay, cs->cc_mod, tr->length, tr->midi_ch+1, tr->mute?"MUTED":"ACTIVE");
    snprintf(b2, sizeof(b2), "TYPE:%-4s | DIR:%-3s | CHD:%-3s | TUR:%03u%% | SCL:%-3s | SC1..8 [Ctrl+1..8] | %s",
             TYPS[tr->type%4], DIRS[tr->play_dir%4], CHDS[tr->chord_mode%6], tr->turing_lock, SCLS[tr->scale%7], g_status);
    g_cur_col = fg_txt; xft_txt(dpy, 10, h - 30, b1, (int)strlen(b1));
    xft_txt(dpy, 10, h - 10, b2, (int)strlen(b2));

    if (g_chain_ui) {
        if (s->chain_len == 0) trk_chain_edit(0, 0, 1, 1);
        XSetForeground(dpy, gc, rgb(18,26,38)); XFillRectangle(dpy, win, gc, 40, 40, w - 80, 380);
        XSetForeground(dpy, gc, fg_txt); g_cur_col = fg_txt; XDrawRectangle(dpy, win, gc, 40, 40, w - 80, 380);
        xft_txt(dpy, 56, 60, "SONG ORDER LIST (FT2 BLOCKS) | [UP/DN] Row [L/R] Pat [R] Reps [+/-] Steps [INS/DEL] [ESC]", 89);
        int start = g_cpos > 11 ? g_cpos - 11 : 0;
        for (int i = 0; i < 14 && (start + i) < s->chain_len; i++) {
            int idx = start + i; char row[128], bl[16]; uint8_t stp = g_trk.chain_block_len[idx];
            if (stp == 0) strcpy(bl, "AUTO"); else snprintf(bl, sizeof(bl), "%u steps", stp);
            snprintf(row, sizeof(row), "%s Pos %02d : Pattern P%u | Reps: x%u | Block: %-10s %s", idx==g_cpos?">>":"  ", idx+1, s->chain[idx].pattern_idx+1, s->chain[idx].repeats, bl, (g_trk.playing && idx==g_trk.chain_pos)?"[PLAY]":"");
            xft_txt(dpy, 56, 86 + i*20, row, (int)strlen(row));
        }
    }
    if (g_bank_ui) {
        XSetForeground(dpy, gc, rgb(20,24,34)); XFillRectangle(dpy, win, gc, 40, 40, w - 80, 380);
        XSetForeground(dpy, gc, fg_txt); g_cur_col = fg_txt; XDrawRectangle(dpy, win, gc, 40, 40, w - 80, 380);
        xft_txt(dpy, 56, 60, "SONG BANK MANAGER (B01-B16) | [UP/DN] Select [S] Save [ENTER/L] Load [DEL] Clear [ESC]", 86);
        for (int i = 0; i < 16; i++) {
            char fn[64], row[128], nm[16] = "<EMPTY>"; uint16_t bpm = 0;
            snprintf(fn, sizeof(fn), "banks/BANK%02d.TRK", i+1);
            FILE *fp = fopen(fn, "rb");
            if (fp) { uint8_t hdr[32]; if (fread(hdr,1,32,fp)==32 && hdr[0]=='T' && hdr[1]=='R' && hdr[2]=='K') { memcpy(nm,hdr+6,8); nm[8]=0; bpm=(uint16_t)(hdr[14]|(hdr[15]<<8)); } fclose(fp); }
            int sel = (i == (g_bank - 1));
            if (sel) { XSetForeground(dpy, gc, rgb(55,115,205)); XFillRectangle(dpy, win, gc, 54, 70 + i * 20, w - 108, 19); }
            if (bpm) snprintf(row, sizeof(row), " BANK %02d : %-10s (%u BPM)   [banks/BANK%02d.TRK]", i+1, nm, bpm, i+1);
            else snprintf(row, sizeof(row), " BANK %02d : <EMPTY>               [banks/BANK%02d.TRK]", i+1, i+1);
            g_cur_col = sel ? rgb(255,255,255) : fg_txt; xft_txt(dpy, 58, 84 + i * 20, row, (int)strlen(row));
        }
    }
    if (g_perf_ui) {
        trk_song_file_t *s = g_trk.active_slot ? &g_trk.slot_b : &g_trk.slot_a;
        trk_pattern_t *pat = &s->patterns[g_trk.sel_pattern % TRK_PATTERNS_MAX];
        int bw = 820, bh = 430, x0 = (w - bw)/2, y0 = (h - bh)/2;
        XSetForeground(dpy, gc, rgb(16,22,32)); XFillRectangle(dpy, win, gc, x0, y0, bw, bh);
        XSetForeground(dpy, gc, rgb(255,255,255)); XDrawRectangle(dpy, win, gc, x0, y0, bw, bh);
        char hdr[128];
        if (g_trk.queued_pattern != 0xFFu)
            snprintf(hdr, sizeof(hdr), "LIVE PERFORMANCE | PAT P%02u -> QUEUED P%02u | %u BPM | %s", (g_trk.sel_pattern%TRK_PATTERNS_MAX)+1u, (g_trk.queued_pattern%TRK_PATTERNS_MAX)+1u, s->bpm, g_trk.playing?"PLAY":"STOP");
        else
            snprintf(hdr, sizeof(hdr), "LIVE PERFORMANCE | PAT P%02u / 64 | %u BPM | %s", (g_trk.sel_pattern%TRK_PATTERNS_MAX)+1u, s->bpm, g_trk.playing?"PLAY":"STOP");
        g_cur_col = rgb(120,245,190); xft_txt(dpy, x0+16, y0+26, hdr, (int)strlen(hdr));
        for (int t = 0; t < 16; t++) {
            int col = t & 3, row = t >> 2, cx = x0 + 18 + col * 198, cy = y0 + 46 + row * 82;
            trk_track_t *tr = &pat->tracks[t];
            int act = (t < s->active_tracks);
            XSetForeground(dpy, gc, !act ? rgb(30,36,46) : (tr->mute ? rgb(110,32,38) : rgb(28,118,92)));
            XFillRectangle(dpy, win, gc, cx, cy, 188, 72);
            if (t == g_trk.sel_track) { XSetForeground(dpy, gc, rgb(255,255,255)); XDrawRectangle(dpy, win, gc, cx, cy, 188, 72); }
            g_cur_col = !act ? rgb(130,140,155) : rgb(255,255,255);
            const char *tp = tr->type==TRK_TYPE_TRIG?"TRIG":tr->type==TRK_TYPE_CLK?"CLK":tr->type==TRK_TYPE_CVMOD?"CVMD":"NOTE";
            char l1[48], l2[48];
            snprintf(l1, sizeof(l1), "T%02d [%s] CH%02u", t+1, tp, (tr->midi_ch&15u)+1u);
            if (!act) snprintf(l2, sizeof(l2), "INACTIVE");
            else if (tr->mute) snprintf(l2, sizeof(l2), "MUTED");
            else { uint8_t ln = tr->length ? tr->length : 16u; snprintf(l2, sizeof(l2), "ACTIVE %03u/%03u", (g_trk.cur_step[t]%ln)+1u, ln); }
            xft_txt(dpy, cx+10, cy+26, l1, (int)strlen(l1));
            xft_txt(dpy, cx+10, cy+52, l2, (int)strlen(l2));
        }
        g_cur_col = g_trk.momentary_fill ? rgb(255,230,80) : rgb(190,210,230);
        const char *ft = "[1-0] Mute T1-10 | [Shift+1-6] Mute T11-16 | [S] Solo | [F1-8] Scene | [+/-] Queue | [F] Fill | [ESC] Close";
        xft_txt(dpy, x0+16, y0+bh-14, ft, (int)strlen(ft));
    }
    if (g_help) {
        XSetForeground(dpy, gc, thm(rgb(48,43,35), rgb(52,52,52), rgb(22,26,34)));
        XFillRectangle(dpy, win, gc, 30, 40, w - 60, h - 80);
        XSetForeground(dpy, gc, fg_txt); g_cur_col = fg_txt;
        XDrawRectangle(dpy, win, gc, 30, 40, w - 60, h - 80);
        int max_v = (h - 120) / 26; if (max_v > HELP_CNT) max_v = HELP_CNT;
        if (g_hscroll > HELP_CNT - max_v) g_hscroll = HELP_CNT - max_v; if (g_hscroll < 0) g_hscroll = 0;
        g_cur_col = fg_txt; for (int i = 0; i < max_v; i++) xft_txt(dpy, 46, 70 + i * 26, HELP_LINES[g_hscroll + i], 0);
    }
    if (g_quit) {
        XSetForeground(dpy, gc, thm(rgb(48,43,35), rgb(52,52,52), rgb(22,26,34)));
        XFillRectangle(dpy, win, gc, w/2 - 340, h/2 - 80, 680, 160);
        XSetForeground(dpy, gc, fg_txt); g_cur_col = fg_txt;
        XDrawRectangle(dpy, win, gc, w/2 - 340, h/2 - 80, 680, 160);
        const char *qm = "Quit EuroTRK Linux? Press Y to Quit, N/Esc to Cancel";
        XGlyphInfo ext; XftTextExtentsUtf8(dpy, g_fnt, (const FcChar8*)qm, (int)strlen(qm), &ext);
        xft_txt(dpy, w/2 - ext.xOff / 2, h/2 + 6, qm, (int)strlen(qm));
    }
    
}

static int key_to_semi(KeySym ks) {
    switch (ks) {
        case XK_z: case XK_y: return 0; case XK_s: return 1; case XK_x: return 2; case XK_d: return 3;
        case XK_c: return 4; case XK_v: return 5; case XK_g: return 6; case XK_b: return 7;
        case XK_h: return 8; case XK_n: return 9; case XK_j: return 10; case XK_m: return 11;
        case XK_q: return 12; case XK_2: return 13; case XK_w: return 14; case XK_3: return 15;
        case XK_e: return 16; case XK_r: return 17; case XK_5: return 18; case XK_t: return 19;
        default: return -1;
    }
}

static void bank_io(int save) {
    char bf[32]; snprintf(bf, sizeof(bf), "banks/BANK%02d.TRK", g_bank);
    static uint8_t b[sizeof(trk_song_file_t) + 64];
    if (save) { mkdir("banks", 0755); uint32_t bl = trk_serialize_song(b, sizeof(b)); FILE *f = fopen(bf, "wb"); if (f && bl > 0) { fwrite(b, 1, bl, f); fclose(f); snprintf(g_status, sizeof(g_status), "Saved %s", bf); } }
    else { FILE *f = fopen(bf, "rb"); if (f) { size_t rl = fread(b, 1, sizeof(b), f); fclose(f); trk_deserialize_song(b, (uint32_t)rl); snprintf(g_status, sizeof(g_status), "Loaded %s", bf); } else snprintf(g_status, sizeof(g_status), "Empty Bank: %s", bf); }
}
int main(int argc, char **argv) { int g_fs = 0;
    trk_init(); load_c64_cfg(); init_alsa();
    Display *dpy = XOpenDisplay(NULL);
    if (!dpy) { fprintf(stderr, "Cannot open X11 display\n"); return 1; }
    int scr = DefaultScreen(dpy), w = 1360, h = 760, dirty = 1, run = 1;
    Window win = XCreateSimpleWindow(dpy, RootWindow(dpy, scr), 40, 40, (unsigned)w, (unsigned)h, 1, rgb(200,200,200), rgb(64,64,64));
    XStoreName(dpy, win, "EuroTRK Linux v2.5.1 — 16-Track Eurorack & MIDI Tracker");
    XSelectInput(dpy, win, ExposureMask | KeyPressMask | ButtonPressMask | StructureNotifyMask | VisibilityChangeMask);
    Atom wm_del = XInternAtom(dpy, "WM_DELETE_WINDOW", False); XSetWMProtocols(dpy, win, &wm_del, 1);
    XMapWindow(dpy, win);
    Atom wm_st = XInternAtom(dpy, "_NET_WM_STATE", False), wm_fs = XInternAtom(dpy, "_NET_WM_STATE_FULLSCREEN", False);
    for (int a = 1; a < argc; a++) if (!strcmp(argv[a], "--fullscreen") || !strcmp(argv[a], "--embedded")) { if (!strcmp(argv[a], "--embedded")) g_emb = 1; g_fs = 1; XEvent xev = {0}; xev.type = ClientMessage; xev.xclient.window = win; xev.xclient.message_type = wm_st; xev.xclient.format = 32; xev.xclient.data.l[0] = 1; xev.xclient.data.l[1] = wm_fs; XSendEvent(dpy, DefaultRootWindow(dpy), False, SubstructureRedirectMask|SubstructureNotifyMask, &xev); }
    Pixmap pix = XCreatePixmap(dpy, win, (unsigned)w, (unsigned)h, (unsigned)DefaultDepth(dpy, scr)); dirty = 1;
    GC gc = XCreateGC(dpy, win, 0, NULL);
    g_xft = XftDrawCreate(dpy, win, DefaultVisual(dpy, scr), DefaultColormap(dpy, scr));
    g_fnt = XftFontOpenName(dpy, scr, "DejaVu Sans Mono-13:bold");
    XFontStruct *xf = XLoadQueryFont(dpy, "9x15bold");
    if (!xf) xf = XLoadQueryFont(dpy, "8x13bold");
    if (!xf) xf = XLoadQueryFont(dpy, "fixed");
    if (xf) XSetFont(dpy, gc, xf->fid);
    render_ui(dpy, win, win, gc, w, h); XFlush(dpy);
    struct timespec tp; clock_gettime(CLOCK_MONOTONIC, &tp);
    while (run) {
        poll_alsa_in(&dirty);
        while (XPending(dpy)) {
            XEvent ev; XNextEvent(dpy, &ev);
            if (ev.type == ClientMessage && (Atom)ev.xclient.data.l[0] == wm_del) g_quit = 1;
            else if (ev.type == ConfigureNotify && (ev.xconfigure.width != w || ev.xconfigure.height != h)) {
                w = ev.xconfigure.width; h = ev.xconfigure.height; XFreePixmap(dpy, pix);
                pix = XCreatePixmap(dpy, win, (unsigned)w, (unsigned)h, (unsigned)DefaultDepth(dpy, scr)); dirty = 1;
            } else if (ev.type == KeyPress) {
                KeySym ks = XLookupKeysym(&ev.xkey, 0);
                int alt = (ev.xkey.state & Mod1Mask) != 0, ctrl = (ev.xkey.state & ControlMask) != 0, shift = (ev.xkey.state & ShiftMask) != 0;
                trk_song_file_t *s = g_trk.active_slot ? &g_trk.slot_b : &g_trk.slot_a;
                trk_pattern_t *pat = &s->patterns[g_trk.sel_pattern % TRK_PATTERNS_MAX];
                trk_track_t *tr = &pat->tracks[g_trk.sel_track];
                trk_step_t *st = &tr->steps[g_trk.sel_step];
                if (shift && !alt && ks == XK_F2) { uint8_t t=g_trk.sel_track%TRK_MAX_TRACKS, sc=g_trk.logic_src[t]; static const char *LO[5]={"OFF","AND","OR","XOR","NOT"}; if(ctrl){sc=(uint8_t)(sc+1u); trk_tool_logic(g_trk.logic_op[t],sc&15u,(sc>>4)&15u);} else {trk_tool_logic((uint8_t)((g_trk.logic_op[t]+1u)%5u),sc&15u,(sc>>4)&15u);} snprintf(g_status,sizeof(g_status),"T%02u Logic: %s (T%02u, T%02u)",t+1u,LO[g_trk.logic_op[t]%5u],(g_trk.logic_src[t]&15u)+1u,((g_trk.logic_src[t]>>4)&15u)+1u); dirty = 1; }
                else if (shift && !alt && ks == XK_F3) { static const uint8_t VL[6]={0,40,64,90,115,127}; uint8_t t=g_trk.sel_track%16u, st=g_trk.sel_step%128u, cur=g_trk.step_vel[t][st], nx=0; for(int i=0;i<6;i++) if(VL[i]==cur) nx=VL[(i+1)%6]; trk_tool_velocity(st,nx); if(nx) snprintf(g_status,sizeof(g_status),"T%02u Step %03u Velocity: %u",t+1u,st+1u,nx); else snprintf(g_status,sizeof(g_status),"T%02u Step %03u Velocity: AUTO",t+1u,st+1u); dirty = 1; }
                else if (shift && !alt && ks == XK_F4) { uint8_t t=g_trk.sel_track%16u; g_trk.aftertouch_out[t]^=1u; snprintf(g_status,sizeof(g_status),"T%02u MIDI Aftertouch (0xD0): %s",t+1u,g_trk.aftertouch_out[t]?"ON":"OFF"); dirty = 1; }
                else if (shift && !alt && ks == XK_F5) { static uint8_t ms=0; trk_scene_morph_start(ms); snprintf(g_status,sizeof(g_status),"Morphing -> Mute Scene S%u (2 tracks/bar)",ms+1u); ms=(uint8_t)((ms+1u)&7u); dirty = 1; }
                else if ((!alt && ks == XK_F9) || (ctrl && (ks == XK_l || ks == XK_L))) { g_perf_ui ^= 1; dirty = 1; }
                else if (g_perf_ui) {
                    int sh = (ev.xkey.state & ShiftMask) != 0;
                    if (ks == XK_Escape || ks == XK_F9) g_perf_ui = 0;
                    else if (ks == XK_space) { if (g_trk.playing) trk_stop(0u); else trk_play(); }
                    else if (ks == XK_s || ks == XK_S) {
                        uint8_t any = 0u;
                        for (uint8_t t = 0u; t < 16u; t++) if (t != g_trk.sel_track && !pat->tracks[t].mute) any = 1u;
                        for (uint8_t t = 0u; t < 16u; t++) pat->tracks[t].mute = any ? (t != g_trk.sel_track ? 1u : 0u) : 0u;
                    }
                    else if (ks == XK_f || ks == XK_F) g_trk.momentary_fill ^= 1u;
                    else if (ks == XK_r || ks == XK_R) { trk_scene_randomize(); snprintf(g_status, sizeof(g_status), "Randomized Live Mute Scene!"); }
                    else if (ks == XK_m || ks == XK_M) { trk_tool_macro((uint8_t)((g_trk.macro_val + (shift ? 112u : 16u)) & 127u)); snprintf(g_status, sizeof(g_status), "4-CC Macro: %u/127", g_trk.macro_val); }
                    else if (ks == XK_plus || ks == XK_equal || ks == XK_Down) { uint8_t b = (g_trk.queued_pattern!=0xFFu)?g_trk.queued_pattern:g_trk.sel_pattern; trk_queue_pattern((uint8_t)((b+1u)%TRK_PATTERNS_MAX)); }
                    else if (ks == XK_minus || ks == XK_Up) { uint8_t b = (g_trk.queued_pattern!=0xFFu)?g_trk.queued_pattern:g_trk.sel_pattern; trk_queue_pattern((uint8_t)((b+TRK_PATTERNS_MAX-1u)%TRK_PATTERNS_MAX)); }
                    else if (ks >= XK_F1 && ks <= XK_F8) { trk_mute_scene_load((uint8_t)(ks - XK_F1)); snprintf(g_status, sizeof(g_status), "Loaded Mute Scene %d", (int)(ks - XK_F1 + 1)); }
                    else if ((ks >= XK_1 && ks <= XK_9) || ks == XK_0) {
                        int idx = (ks == XK_0) ? 9 : (int)(ks - XK_1);
                        if (sh && idx < 6) idx += 10;
                        if (idx < 16) { pat->tracks[idx].mute ^= 1u; g_trk.sel_track = (uint8_t)idx; }
                    }
                }
                else if (g_chain_ui) {
                    if (ks == XK_Escape || ks == XK_F7) g_chain_ui = 0;
                    else if (ks == XK_Up) g_cpos = g_cpos > 0 ? g_cpos - 1 : (s->chain_len > 0 ? s->chain_len - 1 : 0);
                    else if (ks == XK_Down) g_cpos = (s->chain_len > 0) ? (g_cpos + 1) % s->chain_len : 0;
                    else if (ks == XK_Left || ks == XK_Right) trk_chain_edit((uint8_t)g_cpos, s->chain[g_cpos].pattern_idx ^ 1u, s->chain[g_cpos].repeats, s->chain_len);
                    else if (ks == XK_r || ks == XK_R) trk_chain_edit((uint8_t)g_cpos, s->chain[g_cpos].pattern_idx, (uint8_t)((s->chain[g_cpos].repeats % 8u) + 1u), s->chain_len);
                    else if (ks == XK_plus || ks == XK_equal || ks == XK_KP_Add) { uint8_t cur = g_trk.chain_block_len[g_cpos]; trk_chain_set_len((uint8_t)g_cpos, cur >= 128 ? 0 : (uint8_t)(cur + 4)); }
                    else if (ks == XK_minus || ks == XK_KP_Subtract) { uint8_t cur = g_trk.chain_block_len[g_cpos]; trk_chain_set_len((uint8_t)g_cpos, cur == 0 ? 128 : (uint8_t)(cur - 4)); }
                    else if (ks == XK_Insert && s->chain_len < TRK_CHAIN_MAX) { trk_chain_edit(s->chain_len, 0, 1, (uint8_t)(s->chain_len + 1)); g_cpos = s->chain_len - 1; }
                    else if (ks == XK_Delete && s->chain_len > 1) { for (int j = g_cpos; j + 1 < s->chain_len; j++) { s->chain[j] = s->chain[j+1]; g_trk.chain_block_len[j] = g_trk.chain_block_len[j+1]; } s->chain_len--; if (g_cpos >= s->chain_len) g_cpos = s->chain_len - 1; }
                }
                else if (g_bank_ui) {
                    if (ks == XK_Escape || ks == XK_F2) g_bank_ui = 0;
                    else if (ks == XK_Up) g_bank = g_bank > 1 ? g_bank - 1 : 16;
                    else if (ks == XK_Down) g_bank = g_bank < 16 ? g_bank + 1 : 1;
                    else if (ks == XK_s || ks == XK_S) bank_io(1);
                    else if (ks == XK_Return || ks == XK_l || ks == XK_L) { bank_io(0); g_bank_ui = 0; }
                    else if (ks == XK_Delete) { char fn[64]; snprintf(fn,sizeof(fn),"banks/BANK%02d.TRK",g_bank); remove(fn); snprintf(g_status,sizeof(g_status),"Cleared Bank B%02d",g_bank); }
                }
                else if (g_quit) { if (ks == XK_y || ks == XK_Y) run = 0; else if (ks == XK_n || ks == XK_N || ks == XK_Escape) g_quit = 0; }
                else if (g_help) { if (ks == XK_Escape || ks == XK_F10) { g_help = 0; g_hscroll = 0; } else if (ks == XK_Down) { g_hscroll++; if(trk_easter_egg_konami(1)){g_theme=3;save_c64_cfg();strcpy(g_status,"SECRET UNLOCKED: C64 SID6581 THEME!");} } else if (ks == XK_Up) { if(g_hscroll>0) g_hscroll--; if(trk_easter_egg_konami(0)){g_theme=3;save_c64_cfg();strcpy(g_status,"SECRET UNLOCKED: C64 SID6581 THEME!");} } else if (ks == XK_Left || ks == XK_Right) { if(trk_easter_egg_konami(ks==XK_Left?2:3)){g_theme=3;save_c64_cfg();strcpy(g_status,"SECRET UNLOCKED: C64 SID6581 THEME!");} } }
                else if (ctrl) {
                    if (ks == XK_q) { if (g_emb && !(ev.xkey.state & ShiftMask)) strcpy(g_status, "Embedded: Ctrl+Shift+Q to quit"); else g_quit = 1; }
                    else if (ks == XK_Tab || ks == XK_ISO_Left_Tab) { trk_switch_slot(g_trk.active_slot ^ 1u); snprintf(g_status,sizeof(g_status),"Slot %c",g_trk.active_slot?'B':'A'); }
                    else if (ks == XK_e) { static uint8_t mb[32768]; uint32_t ml=trk_export_mid(mb,sizeof(mb)); FILE *f=fopen("export.mid","wb"); if(f&&ml>0){fwrite(mb,1,ml,f);fclose(f);snprintf(g_status,sizeof(g_status),"Exported export.mid (%u B)",ml);} }
                    else if (ks == XK_k) { trk_copy_block(g_trk.sel_step, 4); strcpy(g_status, "Copied Block"); }
                    else if (ks == XK_l) { trk_save_undo(); trk_paste_block(g_trk.sel_step); strcpy(g_status, "Pasted Block"); }
                    else if (ks == XK_o) file_action(0);
                    else if (ks == XK_s) file_action(1);
                    else if (ks == XK_i) file_action(2);
                    else if (ks == XK_z) { trk_tool_undo(); strcpy(g_status, "Undo"); }
                    else if (ks == XK_p) { static uint8_t dp=0; const char* nm=trk_load_demo_preset(dp++); snprintf(g_status,sizeof(g_status),"Preset: %s",nm); }
                    else if (ks == XK_F8) { trk_init(); strcpy(g_status, "New Song"); }
                    else if (ks >= XK_1 && ks <= XK_8) { uint8_t sc = (uint8_t)(ks - XK_1); if (ev.xkey.state & ShiftMask) { trk_mute_scene_save(sc); snprintf(g_status, sizeof(g_status), "Saved Mute Scene %u", sc + 1u); } else { trk_mute_scene_load(sc); snprintf(g_status, sizeof(g_status), "Loaded Mute Scene %u", sc + 1u); } }
                    else if (ks == XK_c) { if (ev.xkey.state & ShiftMask) { trk_copy_pattern(); strcpy(g_status, "Copied Pattern"); } else { trk_copy_track(); strcpy(g_status, "Copied Track"); } }
                    else if (ks == XK_v) { trk_save_undo(); if (ev.xkey.state & ShiftMask) { trk_paste_pattern(); strcpy(g_status, "Pasted Pattern"); } else { trk_paste_track(); strcpy(g_status, "Pasted Track"); } }
                    else if (ks == XK_Delete) { trk_tool_clear((ev.xkey.state & ShiftMask) ? 1 : 0); strcpy(g_status, (ev.xkey.state & ShiftMask) ? "Cleared Pattern" : "Cleared Track"); }
                    else if (ks >= XK_1 && ks <= XK_8) {
                        int sc = (int)(ks - XK_1);
                        if (ev.xkey.state & ShiftMask) { s->mute_scenes[sc] = 0; for(int t=0;t<16;t++) if(pat->tracks[t].mute) s->mute_scenes[sc] |= (uint16_t)(1u<<t); snprintf(g_status,sizeof(g_status),"Saved Scene %d",sc+1); }
                        else { for(int t=0;t<16;t++) pat->tracks[t].mute = (s->mute_scenes[sc] >> t) & 1u; snprintf(g_status,sizeof(g_status),"Loaded Scene %d",sc+1); }
                    }
                } else if (alt) {
                    trk_save_undo();
                    if (ks == XK_F1) alsa_connect(g_dest_idx + 1);
                    else if (ks == XK_F2) g_bank_ui ^= 1;
                    else if (ks == XK_F7) g_chain_ui ^= 1;
                    else if (ks == XK_F3) { g_bank = (g_bank == 1 ? 16 : g_bank - 1); snprintf(g_status, sizeof(g_status), "Live Bank B%02d (Alt+F5 Save / Alt+F6 Load)", g_bank); }
                    else if (ks == XK_F4) { g_bank = (g_bank == 16 ? 1 : g_bank + 1); snprintf(g_status, sizeof(g_status), "Live Bank B%02d (Alt+F5 Save / Alt+F6 Load)", g_bank); }
                    else if (ks == XK_F5) { mkdir("banks", 0755); char bf[32]; snprintf(bf, sizeof(bf), "banks/BANK%02d.TRK", g_bank); static uint8_t b[sizeof(trk_song_file_t)+64]; uint32_t bl=trk_serialize_song(b,sizeof(b)); FILE *f=fopen(bf,"wb"); if(f&&bl>0){fwrite(b,1,bl,f);fclose(f);snprintf(g_status,sizeof(g_status),"Saved %s",bf);} }
                    else if (ks == XK_F6) { char bf[32]; snprintf(bf, sizeof(bf), "banks/BANK%02d.TRK", g_bank); FILE *f=fopen(bf,"rb"); if(f){static uint8_t b[sizeof(trk_song_file_t)+64]; size_t rl=fread(b,1,sizeof(b),f); fclose(f); trk_deserialize_song(b,(uint32_t)rl); snprintf(g_status,sizeof(g_status),"Loaded %s",bf);} else snprintf(g_status,sizeof(g_status),"Empty Bank: %s",bf); }
                    else if (ks == XK_b) { int m=g_trk.c64_unlocked?4:3; g_theme=(g_theme+1)%m; snprintf(g_status,sizeof(g_status),g_theme==3?"Theme: C64 SID6581":"Theme #%d",g_theme+1); }
                    else if (ks == XK_z) g_zoom = (g_zoom + 1) % 4;
                    else if (ks == XK_p) { g_preview ^= 1; snprintf(g_status, sizeof(g_status), "Note Preview: %s", g_preview ? "ON" : "OFF"); }
                    else if (ks == XK_y) tr->type = (uint8_t)((tr->type + 1u) % 4u);
                    else if (ks == XK_F9) tr->mute ^= 1u;
                    else if (ks == XK_s) {
                        uint8_t any = 0; for (int t = 0; t < 16; t++) if (t != g_trk.sel_track && !pat->tracks[t].mute) any = 1;
                        for (int t = 0; t < 16; t++) pat->tracks[t].mute = any ? (t != g_trk.sel_track ? 1u : 0u) : 0u;
                    }
                    else if (ks == XK_d) trk_tool_play_dir((uint8_t)((tr->play_dir + 1u) % 4u));
                    else if (ks == XK_c) trk_tool_chord_mode((uint8_t)((tr->chord_mode + 1u) % 6u));
                    else if (ks == XK_t) trk_tool_turing((uint8_t)(tr->turing_lock == 100u ? 75u : (tr->turing_lock == 75u ? 50u : (tr->turing_lock == 50u ? 0u : 100u))));
                    else if (ks == XK_k) tr->scale = (uint8_t)((tr->scale + 1u) % TRK_SCALE_COUNT);
                    else if (ks == XK_F8) trk_tool_mod_mode((uint8_t)((tr->mod_mode + 1u) % 4u));
                    else if (ks == XK_v) trk_tool_env_ad((uint8_t)((tr->env_ad + 1u) % 4u));
                    else if (ks == XK_w) { g_cpre = (g_cpre + 1) % 5; trk_tool_chain_preset((uint8_t)g_cpre); snprintf(g_status,sizeof(g_status),"Chain Preset #%d (len=%u)",g_cpre,s->chain_len); }
                    else if (ks == XK_3 && s->chain_len) { g_cpos = (g_cpos + s->chain_len - 1) % s->chain_len; snprintf(g_status,sizeof(g_status),"Order Pos %d: P%u x%u",g_cpos+1,s->chain[g_cpos].pattern_idx+1,s->chain[g_cpos].repeats); }
                    else if (ks == XK_4 && s->chain_len) { g_cpos = (g_cpos + 1) % s->chain_len; snprintf(g_status,sizeof(g_status),"Order Pos %d: P%u x%u",g_cpos+1,s->chain[g_cpos].pattern_idx+1,s->chain[g_cpos].repeats); }
                    else if (ks == XK_5 && s->chain_len) { uint8_t np = (s->chain[g_cpos].pattern_idx ^ 1u) & 1u; trk_chain_edit((uint8_t)g_cpos, np, s->chain[g_cpos].repeats, s->chain_len); snprintf(g_status,sizeof(g_status),"Order Pos %d -> P%u x%u",g_cpos+1,np+1,s->chain[g_cpos].repeats); }
                    else if (ks == XK_7) { static const char *CD[12]={"1/8","1/4","1/3","1/2","2/3","1x","3/2","2x","3x","4x","6x","8x"}; uint8_t nd=trk_step_clk_div(pat->tracks[g_trk.sel_track].clk_div,-1); pat->tracks[g_trk.sel_track].clk_div=nd; snprintf(g_status,sizeof(g_status),"Track %u Clock: %s",g_trk.sel_track+1u,CD[nd%12u]); }
                    else if (ks == XK_Return || ks == XK_KP_Enter) { if (g_emb) { strcpy(g_status, "Embedded: Fullscreen locked"); continue; } g_fs ^= 1; XEvent xev = {0}; xev.type = ClientMessage; xev.xclient.window = win; xev.xclient.message_type = wm_st; xev.xclient.format = 32; xev.xclient.data.l[0] = g_fs; xev.xclient.data.l[1] = wm_fs; XSendEvent(dpy, DefaultRootWindow(dpy), False, SubstructureRedirectMask|SubstructureNotifyMask, &xev); }
                    else if (ks == XK_minus) { trk_tool_clk_offset(-1); snprintf(g_status,sizeof(g_status),"Clock Offset: %+d ms",s->clk_offset_ms); }
                    else if (ks == XK_plus || ks == XK_equal) { trk_tool_clk_offset(1); snprintf(g_status,sizeof(g_status),"Clock Offset: %+d ms",s->clk_offset_ms); }
                    else if (ks == XK_8) { static const char *CD[12]={"1/8","1/4","1/3","1/2","2/3","1x","3/2","2x","3x","4x","6x","8x"}; uint8_t nd=trk_step_clk_div(pat->tracks[g_trk.sel_track].clk_div,1); pat->tracks[g_trk.sel_track].clk_div=nd; snprintf(g_status,sizeof(g_status),"Track %u Clock: %s",g_trk.sel_track+1u,CD[nd%12u]); }
                    else if (ks == XK_6 && s->chain_len) { uint8_t nr = (uint8_t)((s->chain[g_cpos].repeats % 8u) + 1u); trk_chain_edit((uint8_t)g_cpos, s->chain[g_cpos].pattern_idx, nr, s->chain_len); snprintf(g_status,sizeof(g_status),"Order Pos %d -> P%u x%u",g_cpos+1,s->chain[g_cpos].pattern_idx+1,nr); }
                    else if (ks == XK_1) trk_set_active_tracks(s->active_tracks > 1u ? s->active_tracks - 1u : 1u);
                    else if (ks == XK_2) trk_set_active_tracks(s->active_tracks < 16u ? s->active_tracks + 1u : 16u);
                    else if (ks == XK_comma) { if (s->swing > 50u) trk_tool_swing((uint8_t)(s->swing - 2u)); }
                    else if (ks == XK_period) { if (s->swing < 74u) trk_tool_swing((uint8_t)(s->swing + 2u)); }
                    else if (ks == XK_h) tr->midi_ch = (uint8_t)((tr->midi_ch + 15u) % 16u);
                    else if (ks == XK_g) tr->midi_ch = (uint8_t)((tr->midi_ch + 1u) % 16u);
                    else if (ks == XK_e) trk_tool_euclidean(5, tr->length ? tr->length : 16, 60);
                    else if (ks == XK_a) trk_tool_arp_dir(0, 0);
                    else if (ks == XK_f) { uint8_t nf = (tr->pitch_follow + 1u) % 5u; trk_tool_pitch_follow(nf); snprintf(g_status,sizeof(g_status),nf?"Track %d Follows T%02u Pitch":"Track %d Pitch Follow: OFF",g_trk.sel_track+1,nf); }
                    else if (ks == XK_x) { static uint8_t rp=0; const char* nm=trk_tool_rhythm_preset(rp++); snprintf(g_status,sizeof(g_status),"Rhythm: %s",nm); }
                    else if (ks == XK_u) { trk_tool_humanize(2); strcpy(g_status, "Humanized"); }
                    else if (ks == XK_q) { uint8_t nq=(uint8_t)((g_trk.sel_pattern+1)%TRK_PATTERNS_MAX); trk_queue_pattern(nq); snprintf(g_status,sizeof(g_status),"Queued P%u",nq+1); }
                    else if (ks == XK_l) trk_tool_auto_lfo(2);
                    else if (ks == XK_F8) { uint8_t t=g_trk.sel_track%TRK_MAX_TRACKS; uint8_t np=(uint8_t)((g_trk.cv_pol[t]+1u)%3u); static const char *PN[3]={"BIPOLAR (-1..+1V)","UNIPOLAR (0..+2V)","INVERT / DUCKING"}; trk_tool_cv_pol(np); snprintf(g_status,sizeof(g_status),"Track %u CVMOD: %s",t+1u,PN[np]); }
                    else if (ks == XK_BackSpace) { if (ev.xkey.state & ShiftMask) trk_pattern_snapshot(); else trk_pattern_reload(); strcpy(g_status, (ev.xkey.state & ShiftMask) ? "Pattern Snapshot Saved" : "Pattern Reloaded"); }
                    else if (ks == XK_F11) { trk_tool_step_rec(!g_trk.step_rec); snprintf(g_status,sizeof(g_status),"MIDI-In Step Rec: %s",g_trk.step_rec?"ON":"OFF"); }
                    else if (ks == XK_F9) { uint8_t t=g_trk.sel_track%TRK_MAX_TRACKS; uint8_t ns=(uint8_t)((g_trk.cv_slew[t]+1u)&3u); static const char *SN[4]={"OFF","FAST","MED","SLOW"}; trk_tool_cv_slew(ns); snprintf(g_status,sizeof(g_status),"Track %u CV Slew: %s",t+1u,SN[ns]); }
                    else if (ks == XK_j) { static uint8_t vgm=0; static const char *VN[4]={"4/4 Off-Beat","3/4 Waltz","Triangle LFO","Polyrhythm 5"}; trk_tool_vel_groove(vgm); snprintf(g_status,sizeof(g_status),"Velocity Groove: %s",VN[vgm]); vgm=(uint8_t)((vgm+1u)&3u); }
                    else if (ks == XK_o) trk_tool_octavize(0);
                    else if (ks == XK_r) trk_tool_reverse();
                    else if (ks == XK_i) trk_tool_invert();
                    else if (ks == XK_Up) trk_tool_transpose(1);
                    else if (ks == XK_Down) trk_tool_transpose(-1);
                    else if (ks == XK_Left) trk_tool_rotate(-1);
                    else if (ks == XK_Right) trk_tool_rotate(1);
                } else {
                    if (ks == XK_F10) g_help = 1;
                    else if (ks == XK_space) { g_trk.playing ? trk_stop(0) : trk_play(); }
                    else if (ks == XK_Escape) trk_midi_panic();
                    else if (ks == XK_Tab || ks == XK_ISO_Left_Tab) { if (ev.xkey.state & ShiftMask) { uint8_t nq=(uint8_t)((g_trk.sel_pattern+1)%TRK_PATTERNS_MAX); trk_queue_pattern(nq); snprintf(g_status,sizeof(g_status),"Queued P%u",nq+1); } else g_trk.sel_pattern=(uint8_t)((g_trk.sel_pattern+1u)%TRK_PATTERNS_MAX); }
                    else if (ks == XK_Up) trk_step_cursor(-1);
                    else if (ks == XK_Down) trk_step_cursor(1);
                    else if (ks == XK_Left) g_trk.sel_track = (uint8_t)((g_trk.sel_track + 15u) % 16u);
                    else if (ks == XK_Right) g_trk.sel_track = (uint8_t)((g_trk.sel_track + 1u) % 16u);
                    else if (ks == XK_Page_Up || ks == XK_F2) { if (g_trk.octave < 4) g_trk.octave++; }
                    else if (ks == XK_Page_Down || ks == XK_F1) { if (g_trk.octave > -2) g_trk.octave--; }
                    else if (ks == XK_plus || ks == XK_equal) { if (s->bpm < 240) s->bpm++; }
                    else if (ks == XK_minus) { if (s->bpm > 40) s->bpm--; }
                    else if (ks == XK_F2) g_bank_ui ^= 1;
                    else if (ks == XK_F3) trk_tool_probability(g_trk.sel_step, (uint8_t)(((st->prob_2pct + 5u) % 55u) * 2u), 0);
                    else if (ks == XK_F4) trk_tool_ratchet(g_trk.sel_step, (uint8_t)((st->ratchet % 4u) + 1u));
                    else if (ks == XK_F5) trk_tool_cond(g_trk.sel_step, (uint8_t)((st->cond + 1u) % TRK_COND_COUNT));
                    else if (ks == XK_F6) trk_tool_accent(g_trk.sel_step, (uint8_t)((st->accent + 1u) % 3u));
                    else if (ks == XK_F7) trk_tool_glide(g_trk.sel_step, st->glide ^ 1u);
                    else if (ks == XK_F8) trk_tool_delay(g_trk.sel_step, (uint8_t)((st->delay + 1u) % 6u));
                    else if (ks == XK_F9) trk_tool_cc_mod(g_trk.sel_step, (uint8_t)((st->cc_mod + 1u) % 4u));
                    else if (ks == XK_F11) tr->length = tr->length > 1u ? tr->length - 1u : 128u;
                    else if (ks == XK_F12) tr->length = tr->length < 128u ? tr->length + 1u : 1u;
                    else if (ks == XK_Delete || ks == XK_BackSpace) { trk_save_undo(); memset(st, 0, sizeof(*st)); st->prob_2pct = 50; }
                    else if (ks == XK_T) { trk_enter_tie(); trk_step_cursor(1); }
                    else {
                        int semi = key_to_semi(ks);
                        if (semi >= 0) {
                            trk_save_undo(); int nn = (g_trk.octave + 4) * 12 + semi;
                            if (nn < 0) nn = 0; if (nn > 127) nn = 127;
                            st->active = 1; st->tie = 0; st->note = trk_snap_to_scale((uint8_t)nn, 0, tr->scale); st->prob_2pct = 50;
                            if (g_preview) trk_hw_midi_send((uint8_t)(0x90u | tr->midi_ch), (uint8_t)nn, 100);
                            trk_step_cursor(1);
                        }
                    }
                }
                dirty = 1;
            }
        }
        struct timespec tn; clock_gettime(CLOCK_MONOTONIC, &tn);
        long du = (tn.tv_sec - tp.tv_sec) * 1000000L + (tn.tv_nsec - tp.tv_nsec) / 1000L;
        if (du >= 1000L) { tp = tn; if (g_trk.playing) { trk_tick((uint32_t)((du * 44100L) / 1000000L), 44100u); dirty = 1; } }
        if (dirty) { render_ui(dpy, win, win, gc, w, h); XFlush(dpy); dirty = 0; }
        { struct timespec sl={0,1000000L}; nanosleep(&sl,NULL); }
    }
    if (g_seq) snd_seq_close(g_seq);
    XFreePixmap(dpy, pix); XDestroyWindow(dpy, win); XCloseDisplay(dpy);
    return 0;
}
