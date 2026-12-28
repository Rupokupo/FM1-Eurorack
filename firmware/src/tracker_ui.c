/* SPDX-License-Identifier: GPL-3.0-only */
#include "tracker_ui.h"
#if defined(__PI32V2__)
#include <stdarg.h>
static void trk_fmt(char *buf, size_t max, const char *fmt, ...) {
    va_list ap; va_start(ap, fmt);
    size_t pos = 0;
    while (*fmt && pos + 1 < max) {
        if (*fmt != '%') { buf[pos++] = *fmt++; continue; }
        fmt++;
        int pad = 0, zero = 0, plus = 0;
        if (*fmt == '+') { plus = 1; fmt++; }
        if (*fmt == '-') { fmt++; }
        if (*fmt == '0') { zero = 1; fmt++; }
        while (*fmt >= '0' && *fmt <= '9') { pad = pad * 10 + (*fmt++ - '0'); }
        if (*fmt == 'c') { buf[pos++] = (char)va_arg(ap, int); fmt++; }
        else if (*fmt == 's') {
            const char *s = va_arg(ap, const char *); if (!s) s = "";
            int len = (int)trk_strlen(s);
            while (*s && pos + 1 < max) buf[pos++] = *s++;
            while (len++ < pad && pos + 1 < max) buf[pos++] = ' ';
            fmt++;
        } else if (*fmt == 'u' || *fmt == 'd') {
            int val = va_arg(ap, int); char tmp[16]; int ti = 0;
            if (*fmt == 'd' && val < 0) { if (pos + 1 < max) buf[pos++] = '-'; val = -val; }
            else if (plus && pos + 1 < max) { buf[pos++] = '+'; }
            unsigned u = (unsigned)val;
            do { tmp[ti++] = (char)('0' + (u % 10u)); u /= 10u; } while (u && ti < 15);
            while (ti < pad && pos + 1 < max) { buf[pos++] = zero ? '0' : ' '; pad--; }
            while (ti > 0 && pos + 1 < max) buf[pos++] = tmp[--ti];
            fmt++;
        } else if (*fmt == '%') { buf[pos++] = '%'; fmt++; }
        else { fmt++; }
    }
    buf[pos] = 0; va_end(ap);
}
#else
#define trk_fmt snprintf
#include <stdio.h>
#include <string.h>
#endif

trk_ui_state_t g_trk_ui;

static const uint8_t FONT5X7[64][5] = {
    {0x00,0x00,0x00,0x00,0x00},{0x00,0x00,0x5F,0x00,0x00},{0x00,0x07,0x00,0x07,0x00},{0x14,0x7F,0x14,0x7F,0x14},
    {0x24,0x2A,0x7F,0x2A,0x12},{0x23,0x13,0x08,0x64,0x62},{0x36,0x49,0x55,0x22,0x50},{0x00,0x05,0x03,0x00,0x00},
    {0x00,0x1C,0x22,0x41,0x00},{0x00,0x41,0x22,0x1C,0x00},{0x14,0x08,0x3E,0x08,0x14},{0x08,0x08,0x3E,0x08,0x08},
    {0x00,0x50,0x30,0x00,0x00},{0x08,0x08,0x08,0x08,0x08},{0x00,0x60,0x60,0x00,0x00},{0x20,0x10,0x08,0x04,0x02},
    {0x3E,0x51,0x49,0x45,0x3E},{0x00,0x42,0x7F,0x40,0x00},{0x42,0x61,0x51,0x49,0x46},{0x21,0x41,0x45,0x4B,0x31},
    {0x18,0x14,0x12,0x7F,0x10},{0x27,0x45,0x45,0x45,0x39},{0x3C,0x4A,0x49,0x49,0x30},{0x01,0x71,0x09,0x05,0x03},
    {0x36,0x49,0x49,0x49,0x36},{0x06,0x49,0x49,0x29,0x1E},{0x00,0x36,0x36,0x00,0x00},{0x00,0x56,0x36,0x00,0x00},
    {0x08,0x14,0x22,0x41,0x00},{0x14,0x14,0x14,0x14,0x14},{0x00,0x41,0x22,0x14,0x08},{0x02,0x01,0x51,0x09,0x06},
    {0x32,0x49,0x79,0x41,0x3E},{0x7E,0x11,0x11,0x11,0x7E},{0x7F,0x49,0x49,0x49,0x36},{0x3E,0x41,0x41,0x41,0x22},
    {0x7F,0x41,0x41,0x22,0x1C},{0x7F,0x49,0x49,0x49,0x41},{0x7F,0x09,0x09,0x09,0x01},{0x3E,0x41,0x49,0x49,0x7A},
    {0x7F,0x08,0x08,0x08,0x7F},{0x00,0x41,0x7F,0x41,0x00},{0x20,0x40,0x41,0x3F,0x01},{0x7F,0x08,0x14,0x22,0x41},
    {0x7F,0x40,0x40,0x40,0x40},{0x7F,0x02,0x0C,0x02,0x7F},{0x7F,0x04,0x08,0x10,0x7F},{0x3E,0x41,0x41,0x41,0x3E},
    {0x7F,0x09,0x09,0x09,0x06},{0x3E,0x41,0x51,0x21,0x5E},{0x7F,0x09,0x19,0x29,0x46},{0x46,0x49,0x49,0x49,0x31},
    {0x01,0x01,0x7F,0x01,0x01},{0x3F,0x40,0x40,0x40,0x3F},{0x1F,0x20,0x40,0x20,0x1F},{0x3F,0x40,0x38,0x40,0x3F},
    {0x63,0x14,0x08,0x14,0x63},{0x07,0x08,0x70,0x08,0x07},{0x61,0x51,0x49,0x45,0x43},{0x00,0x7F,0x41,0x41,0x00},
    {0x02,0x04,0x08,0x10,0x20},{0x00,0x41,0x41,0x7F,0x00},{0x04,0x02,0x01,0x02,0x04},{0x40,0x40,0x40,0x40,0x40}
};

static void fill_rect(uint16_t fb[TRK_LCD_H][TRK_LCD_W], int x, int y, int w, int h, uint16_t col)
{
    for (int iy = y; iy < y + h; iy++) {
        if (iy < 0 || iy >= TRK_LCD_H) continue;
        for (int ix = x; ix < x + w; ix++)
            if (ix >= 0 && ix < TRK_LCD_W) fb[iy][ix] = col;
    }
}

static void draw_str(uint16_t fb[TRK_LCD_H][TRK_LCD_W], int x, int y, const char *s, uint16_t fg, uint16_t bg)
{
    int cx = x;
    while (*s) {
        char c = *s++;
        if (c >= 'a' && c <= 'z') c = (char)(c - 32);
        if (c < 32 || c > 95) c = '?';
        const uint8_t *glyph = FONT5X7[c - 32];
        for (int col = 0; col < 5; col++) {
            uint8_t bits = glyph[col];
            for (int row = 0; row < 7; row++)
                if (cx + col < TRK_LCD_W && y + row < TRK_LCD_H)
                    fb[y + row][cx + col] = (bits & (1u << row)) ? fg : bg;
        }
        if (cx + 5 < TRK_LCD_W)
            for (int row = 0; row < 7; row++)
                if (y + row < TRK_LCD_H) fb[y + row][cx + 5] = bg;
        cx += 6;
    }
}
void trk_ui_init(void)
{
    memset(&g_trk_ui, 0, sizeof(g_trk_ui));
    g_trk_ui.loaded_slot[0] = -1;
    g_trk_ui.loaded_slot[1] = -1;
    g_trk_ui.tool_val[2] = 4;   /* Euclidean: 4 pulses */
    g_trk_ui.tool_val[3] = 2;   /* Fill: every 2 */
    g_trk_ui.tool_val[4] = 75;  /* Prob: 75% */
    g_trk_ui.tool_val[6] = 2;   /* Ratchet: x2 */
    g_trk_ui.tool_val[7] = 55;  /* Swing: 55% */
    g_trk_ui.tool_val[10] = 1;  /* Glide: ON */
    g_trk_ui.tool_val[24] = 100; /* Turing: 100% locked */
    trk_strcpy(g_trk_ui.status_msg, "READY - PASS 2");
}

static void note_to_str(uint8_t note, char out[4])
{
    static const char *NAMES[12] = {"C-","C#","D-","D#","E-","F-","F#","G-","G#","A-","A#","B-"};
    if (note > 127u) { trk_strcpy(out, "---"); return; }
    int oct = (int)(note / 12u) - 1;
    out[0] = NAMES[note % 12u][0];
    out[1] = NAMES[note % 12u][1];
    out[2] = oct < 0 ? '-' : (char)('0' + (oct % 10));
    out[3] = '\0';
}

static void render_tracker_grid(uint16_t fb[TRK_LCD_H][TRK_LCD_W])
{
    trk_song_file_t *s = &g_trk.slot_a;
    trk_pattern_t *pat = trk_pat(s, g_trk.sel_pattern);
    char buf[42];

    fill_rect(fb, 0, 0, TRK_LCD_W, 14, C_SURF);
    char p_ind[10];
    if (g_trk.queued_pattern != 0xFFu)
        trk_fmt(p_ind, 10, "P%02u>%02u", (g_trk.sel_pattern%TRK_PATTERNS_MAX)+1u, (g_trk.queued_pattern%TRK_PATTERNS_MAX)+1u);
    else if (s->chain_len > 0u)
        trk_fmt(p_ind, 10, "C%02u/%02u", (g_trk.chain_pos%s->chain_len)+1u, s->chain_len);
    else
        trk_fmt(p_ind, 10, "P%02u", (g_trk.sel_pattern%TRK_PATTERNS_MAX)+1u);
    trk_fmt(buf, sizeof(buf), "[%c]%.6s %3u%s %s %s", g_trk.active_slot?'B':'A', s->name, s->bpm,
            g_trk.ext_clk_active?"EX":"BP", g_trk.momentary_fill?"FILL":(g_trk.playing?"PLAY":"STOP"), p_ind);
    draw_str(fb, 4, 3, buf, C_WHITE, C_SURF);

    trk_track_t *sel_tr = &pat->tracks[g_trk.sel_track];
    char div_str[8], trig_n[4];
    if (sel_tr->type == TRK_TYPE_TRIG) {
        note_to_str(sel_tr->clk_note, trig_n);
        trk_fmt(div_str, sizeof(div_str), "%s", trig_n);
    } else if (sel_tr->clk_div > 128u) {
        trk_fmt(div_str, sizeof(div_str), "x%u", sel_tr->clk_div - 128u);
    } else {
        trk_fmt(div_str, sizeof(div_str), "/%u", sel_tr->clk_div);
    }
    const char *t_str = sel_tr->type == TRK_TYPE_TRIG ? "TRIG" :
                        sel_tr->type == TRK_TYPE_CLK  ? "CLK " : sel_tr->type == TRK_TYPE_CVMOD ? "CVMD" : "NOTE";
    fill_rect(fb, 0, 15, TRK_LCD_W, 13, C_BG);
    trk_fmt(buf, sizeof(buf), "T%02u/%02u %s CH%02u L:%03u %s SW:%u%%",
             g_trk.sel_track + 1u, s->active_tracks, t_str,
             sel_tr->midi_ch + 1u, sel_tr->length, div_str, s->swing);
    draw_str(fb, 4, 18, buf, C_ACCENT, C_BG);

    if (g_trk.sel_track < g_trk_ui.col_offset) g_trk_ui.col_offset = g_trk.sel_track;
    if (g_trk.sel_track >= g_trk_ui.col_offset + 4u) g_trk_ui.col_offset = (uint8_t)(g_trk.sel_track - 3u);

    fill_rect(fb, 0, 29, TRK_LCD_W, 12, C_SURF);
    draw_str(fb, 4, 31, "ROW", C_SILVER, C_SURF);
    for (uint8_t c = 0; c < 4u; c++) {
        uint8_t ti = (uint8_t)(g_trk_ui.col_offset + c);
        int x = 28 + c * 52;
        if (ti < s->active_tracks) {
            const char *tp = pat->tracks[ti].mute ? "MUT" : pat->tracks[ti].type == TRK_TYPE_TRIG ? "TRG" :
                             pat->tracks[ti].type == TRK_TYPE_CLK  ? "CLK" : pat->tracks[ti].type == TRK_TYPE_CVMOD ? "CVM" : "NOT";
            trk_fmt(buf, sizeof(buf), "T%02u:%s", ti + 1u, tp);
            uint16_t fg = (ti == g_trk.sel_track) ? C_DARK_INK : C_WHITE;
            uint16_t bg = (ti == g_trk.sel_track) ? C_WHITE : C_SURF;
            fill_rect(fb, x - 2, 29, 50, 12, bg);
            draw_str(fb, x, 31, buf, fg, bg);
        }
    }

    int start_row = (int)g_trk.sel_step - 7;
    if (start_row < 0) start_row = 0;
    if (start_row > (int)TRK_MAX_STEPS - 16) start_row = (int)TRK_MAX_STEPS - 16;

    for (int r = 0; r < 16; r++) {
        uint8_t row_idx = (uint8_t)(start_row + r);
        int y = 42 + r * 11;
        int is_cur_row = (row_idx == g_trk.sel_step);
        uint16_t row_bg = is_cur_row ? C_SURF : ((row_idx % 4u == 0u) ? C_GRID_ALT : C_BG);
        fill_rect(fb, 0, y, TRK_LCD_W, 11, row_bg);

        trk_fmt(buf, sizeof(buf), "%03u", row_idx + 1u);
        draw_str(fb, 4, y + 2, buf, is_cur_row ? C_WHITE : C_SILVER, row_bg);

        for (uint8_t c = 0; c < 4u; c++) {
            uint8_t ti = (uint8_t)(g_trk_ui.col_offset + c);
            if (ti >= s->active_tracks) break;
            int x = 28 + c * 52;
            trk_track_t *tr = &pat->tracks[ti];
            int is_cursor = is_cur_row && (ti == g_trk.sel_track);
            int is_playhead = g_trk.playing && (g_trk.cur_step[ti] == row_idx);

            uint16_t cell_bg = is_cursor ? C_WHITE : (is_playhead ? C_ACCENT : row_bg);
            uint16_t cell_fg = (is_cursor || is_playhead) ? C_DARK_INK : C_WHITE;

            if (row_idx >= tr->length) {
                draw_str(fb, x, y + 2, "  .  ", C_SILVER, cell_bg);
                continue;
            }

            trk_step_t *st = &tr->steps[row_idx];
            char nstr[4];
            if (tr->type == TRK_TYPE_CLK) {
                if (tr->clk_div > 128u) trk_fmt(buf, sizeof(buf), "CLKx%u", tr->clk_div - 128u);
                else trk_fmt(buf, sizeof(buf), "CLK/%u", tr->clk_div);
            } else if (st->active) {
                note_to_str(st->note, nstr);
                int fx_cnt = (st->prob_2pct < 50u) + (st->ratchet > 1u) + (st->glide != 0u) + (st->cc_mod != 0u) + (st->delay != 0u) + (st->cond != 0u) + (st->accent != 0u);
                char mod = ' ';
                if (fx_cnt > 1) mod = '*';
                else if (st->ratchet > 1u) mod = (char)('0' + st->ratchet);
                else if (st->prob_2pct < 50u) mod = '?';
                else if (st->glide) mod = '~';
                else if (st->cc_mod) mod = '^';
                else if (st->delay) mod = 'd';
                else if (st->cond) mod = '%';
                else if (st->accent == 2u) mod = '!';
                else if (st->accent) mod = '.';
                trk_fmt(buf, sizeof(buf), "%s%c ", nstr, mod);
            } else if (st->tie) {
                trk_strcpy(buf, "===  ");
            } else {
                trk_strcpy(buf, "---  ");
                if (!is_cursor && !is_playhead) cell_fg = C_SILVER;
            }
            fill_rect(fb, x - 2, y, 50, 11, cell_bg);
            draw_str(fb, x, y + 2, buf, cell_fg, cell_bg);
        }
    }

    uint8_t mem_pct = trk_ram_usage_pct();
    uint16_t mem_fg = (g_trk.ram_warn >= 2u) ? C_WARN_RED : (g_trk.ram_warn == 1u ? C_WARN_YEL : C_ACCENT);
    char mem_str[12];
    if (g_trk.ram_warn >= 2u) trk_strcpy(mem_str, "MEM FULL!");
    else if (g_trk.ram_warn == 1u) trk_fmt(mem_str, 12, "MEM:%u%%!", mem_pct);
    else trk_fmt(mem_str, 12, "MEM:%u%%", mem_pct);

    fill_rect(fb, 0, 221, TRK_LCD_W, 19, C_SURF);
    if (g_trk.ram_warn == 1u && g_trk_ui.status_msg[0] == 0u)
        draw_str(fb, 4, 226, "WARN: RAM POOL >90%!", C_WARN_YEL, C_SURF);
    else
        draw_str(fb, 4, 226, g_trk_ui.status_msg, C_WHITE, C_SURF);
    draw_str(fb, 174, 226, mem_str, mem_fg, C_SURF);
}
static void render_tools_menu(uint16_t fb[TRK_LCD_H][TRK_LCD_W])
{
    static const char *SCALES[7] = {"CHROM", "MAJOR", "MINOR", "PENTA", "DORIAN", "MIXOL", "PHRYG"};
    char line[36];
    fill_rect(fb, 0, 0, TRK_LCD_W, 15, C_WHITE);
    draw_str(fb, 4, 4, "TOOLS [K1/K2] VAL [OCT+] GO", C_DARK_INK, C_WHITE);

    static const char *CHORDS[5] = {"MAJOR", "MINOR", "SUS4", "DOM7", "OCTAVE"};
    static const char *ADIRS[4] = {"UP","DN","U/D","RND"};
    uint8_t top = g_trk_ui.tool_sel >= 11u ? (uint8_t)(g_trk_ui.tool_sel - 10u) : 0u;
    for (uint8_t row = 0; row < 11u; row++) {
        uint8_t i = (uint8_t)(top + row);
        int y = 18 + row * 18;
        int sel = (i == g_trk_ui.tool_sel);
        uint16_t bg = sel ? C_WHITE : C_SURF;
        uint16_t fg = sel ? C_DARK_INK : C_WHITE;
        int v = g_trk_ui.tool_val[i];
        switch (i) {
            case 0: trk_fmt(line, 35, "1. TRANSPOSE  <%+d ST>", v); break;
            case 1: trk_fmt(line, 35, "2. ROTATE     <%s>", v >= 0 ? "RIGHT >>" : "<< LEFT"); break;
            case 2: trk_fmt(line, 35, "3. EUCLIDEAN  <%d PULSES>", v); break;
            case 3: trk_fmt(line, 35, "4. FILL       <EVERY %d>", v); break;
            case 4: trk_fmt(line, 35, "5. PROBABIL.  <%d%%>", v); break;
            case 5: trk_fmt(line, 35, "6. SCALE      <%s>", SCALES[(v + 70) % 7]); break;
            case 6: trk_fmt(line, 35, "7. RATCHET    <X%d>", v); break;
            case 7: trk_fmt(line, 35, "8. SWING      <%d%%>", v); break;
            case 8: trk_fmt(line, 35, "9. ORDER      <%s>", v ? "INVERT" : "REVERSE"); break;
            case 9: trk_fmt(line, 35, "10. UNDO      [OCT+]"); break;
            case 10: trk_fmt(line, 35, "11. GLIDE     <%s>", v ? "ON (~)" : "OFF"); break;
            case 11: trk_fmt(line, 35, "12. GATE LEN  <%d%%>", v < 10 ? 50 : v); break;
            case 12: trk_fmt(line, 35, "13. HUMANIZE  <%d%%>", v); break;
            case 13: trk_fmt(line, 35, "14. CC74 MOD  <LVL %d>", v & 3); break;
            case 14: trk_fmt(line, 35, "15. ARP <%s %s>", CHORDS[(v+50)%5], ADIRS[g_trk_ui.arp_dir%4u]); break;
            case 15: trk_fmt(line, 35, "16. ORDER LIST [OCT+] (%u)", (&g_trk.slot_a)->chain_len); break;
            case 16: trk_fmt(line, 35, "17. CLEAR     <%s>", (v&1)?"PATTERN":"TRACK"); break;
            case 17: trk_fmt(line, 35, "18. DELAY     <%d/6>", v); break;
            case 18: trk_fmt(line, 35, "19. OCTAVIZE  <%s>", (v&1)?"RND SCALE":"OCT +-12"); break;
            case 19: { static const char *W[4]={"TRI","RMP UP","RMP DN","RND"}; trk_fmt(line, 35, "20. AUTO LFO  <%s>", W[(v+40)%4]); break; }
            case 20: trk_fmt(line, 35, "21. PROG CHG  <%s>", v<=0?"OFF":"PC"); break;
            case 21: { static const char *CN[11]={"ALL","1/2","2/2","1/4","4/4","1ST","!1ST","FILL","!FILL","PRE","!PRE"}; trk_fmt(line, 35, "22. TRIG COND <%s>", CN[(v+110)%11]); break; }
            case 22: { static const char *AC[4]={"NORM","SOFT","ACC!","MUTE"}; trk_fmt(line, 35, "23. ACCENT    <%s>", AC[(v+4)&3]); break; }
            case 23: { static const char *DR[4]={"FWD","REV","PING","RND"}; trk_fmt(line, 35, "24. PLAY DIR  <%s>", DR[(v+40)%4]); break; }
            case 24: trk_fmt(line, 35, "25. TURING    <LOCK %d%%>", v); break;
            case 25: { int m = (v + 160) % 16; trk_fmt(line, 35, "26. MUTE SCN  <%s S%d>", m < 8 ? "LOAD" : "SAVE", (m & 7) + 1); break; }
            case 26: { static const char *CM[5]={"OFF","TRIAD","7TH","SUS4","5+OCT"}; trk_fmt(line, 35, "27. CHORD ENG <%s>", CM[(v+50)%5]); break; }
            case 27: trk_fmt(line, 35, "28. CLK RESET <%s>", (v&1)?"ON":"OFF"); break;
            case 28: { static const char *MD[3]={"OFF","T1->PITCH","T1->CHOKE"}; trk_fmt(line, 35, "29. MOD/CHOKE <%s>", MD[(v+30)%3]); break; }
            case 29: { static const char *EV[4]={"OFF","FAST","MED","SLOW"}; trk_fmt(line, 35, "30. CC ENV AD <%s>", EV[(v+40)%4]); break; }
            case 30: { static const char *PR[4]={"TECHNO","AMEN","ELECTRO","IDM"}; trk_fmt(line, 35, "31. PRESETS   <%s>", PR[(v+40)%4]); break; }
            case 31: trk_fmt(line, 35, "32. CLK OFFSET<%+d MS>", v); break;
            case 32: { static const char *VG[4]={"4/4 PUSH","3/4 WALTZ","TRI LFO","POLY 5"}; trk_fmt(line, 35, "33. VEL GROOVE<%s>", VG[(v+40)%4]); break; }
            case 33: { static const char *CP[3]={"BIPOLAR","UNIPOLAR","DUCKING"}; trk_fmt(line, 35, "34. CV POLAR  <%s>", CP[(v+30)%3]); break; }
            case 34: { static const char *CS[4]={"OFF","FAST","MED","SLOW"}; trk_fmt(line, 35, "35. CV SLEW   <%s>", CS[(v+40)%4]); break; }
            case 35: trk_fmt(line, 35, "36. PAT RELOAD<%s>", (v&1)?"RELOAD!":"SNAP"); break;
            case 36: trk_fmt(line, 35, "37. STEP REC  <%s>", (v&1)?"ON":"OFF"); break;
            case 37: { static const char *TH[4]={"BUNKER","GREY","DARK","C64 SID"}; uint8_t lim=g_trk.c64_unlocked?4u:3u; trk_fmt(line, 35, "38. UI THEME  <%s>", TH[(v+40)%lim]); break; }
            case 38: trk_fmt(line, 35, "39. NOTE PREV <%s>", g_trk.note_preview ? "ON" : "OFF"); break;
            case 39: { static const char *LO[5]={"OFF","AND","OR","XOR","NOT"}; trk_fmt(line, 35, "40. LOGIC OP  <%s>", LO[g_trk.logic_op[g_trk.sel_track%16u]%5u]); break; }
            case 40: { uint8_t sc=g_trk.logic_src[g_trk.sel_track%16u]; trk_fmt(line, 35, "41. LOGIC SRC <T%02u&T%02u>", (sc&15u)+1u, ((sc>>4)&15u)+1u); break; }
            case 41: trk_fmt(line, 35, "42. TUR MODE  <%s>", g_trk.turing_scale_step ? "SCALE" : "JUMP"); break;
            case 42: trk_fmt(line, 35, "43. MACRO CV  <%03u>", g_trk.macro_val); break;
            case 43: trk_fmt(line, 35, "44. RND SCENE <EXEC>"); break;
            case 44: { uint8_t sv = g_trk.step_vel[g_trk.sel_track%16u][g_trk.sel_step%128u]; if (sv) trk_fmt(line, 35, "45. STEP VEL  <%03u>", sv); else trk_fmt(line, 35, "45. STEP VEL  <AUTO>"); break; }
            case 45: trk_fmt(line, 35, "46. AFTERTCH  <%s>", g_trk.aftertouch_out[g_trk.sel_track%16u] ? "ON" : "OFF"); break;
            default: if (g_trk.morph_target_scene) trk_fmt(line, 35, "47. MORPH SCN <S%u>", g_trk.morph_target_scene); else trk_fmt(line, 35, "47. MORPH SCN <OFF>"); break;
        }
        fill_rect(fb, 4, y, TRK_LCD_W - 8, 16, bg);
        draw_str(fb, 8, y + 4, line, fg, bg);
    }
}

static void render_files_menu(uint16_t fb[TRK_LCD_H][TRK_LCD_W])
{
    char line[38];
    uint8_t sl = g_trk_ui.flash_slot_sel % TRK_FLASH_SLOTS;
    char b_lbl = (sl < 16u) ? 'A' : 'B';
    uint8_t b_num = (sl % 16u) + 1u;
    const char *fname = g_trk_ui.flash_valid[sl] ? g_trk_ui.flash_names[sl] : "<EMPTY>";
    uint16_t f_fg = (g_trk_ui.flash_warn >= 2u) ? C_WARN_RED : (g_trk_ui.flash_warn == 1u ? C_WARN_YEL : C_ACCENT);
    fill_rect(fb, 0, 0, TRK_LCD_W, 15, C_WHITE);
    draw_str(fb, 4, 4, "FILES [K1] BANK [OCT+] EXEC", C_DARK_INK, C_WHITE);

    if (g_trk_ui.flash_valid[sl])
        trk_fmt(line, 37, "%c%02u:%-7s [%uK] FLS:%u%%", b_lbl, b_num, fname, g_trk_ui.flash_slot_kb[sl], g_trk_ui.flash_used_pct);
    else
        trk_fmt(line, 37, "%c%02u:<EMPTY>      FLS:%u%%", b_lbl, b_num, g_trk_ui.flash_used_pct);
    fill_rect(fb, 4, 22, TRK_LCD_W - 8, 18, C_GRID_ALT);
    draw_str(fb, 8, 27, line, f_fg, C_GRID_ALT);

    static const char * const items[13] = {
        "1. LOAD FROM SELECTED SLOT",
        "2. SAVE (OVERWRITE CURRENT)",
        "3. SAVE VARIANT (AAA002)",
        "4. SAVE AS NEW  (AAB001)",
        "5. SWITCH RAM SLOT A / B",
        "6. COPY ACTIVE TRACK",
        "7. PASTE TRACK TO ACTIVE",
        "8. COPY ACTIVE PATTERN",
        "9. PASTE PATTERN TO ACTIVE",
        "10. QUEUE NEXT PATTERN (P1/P2)",
        "11. COPY 4-STEP BLOCK",
        "12. PASTE 4-STEP BLOCK",
        "13. BUILT-IN MANUAL (1-12)"
    };
    uint8_t start_i = g_trk_ui.file_sel > 10u ? (uint8_t)(g_trk_ui.file_sel - 10u) : 0u;
    for (uint8_t row = 0; row < 12u; row++) {
        uint8_t i = (uint8_t)(start_i + row);
        if (i >= 13u) break;
        int y = 39 + row * 15;
        int sel = (i == g_trk_ui.file_sel);
        uint16_t bg = sel ? C_WHITE : C_SURF;
        uint16_t fg = sel ? C_DARK_INK : C_WHITE;
        fill_rect(fb, 4, y, TRK_LCD_W - 8, 15, bg);
        draw_str(fb, 8, y + 3, items[i], fg, bg);
    }
}

static void render_help_menu(uint16_t fb[TRK_LCD_H][TRK_LCD_W])
{
    static const char * const PAGES[13][8] = {
        {
            "1/12: KNOBS & NAVIGATION",
            "K1: Track (FX: Active 1..16)",
            "K2: Row   (FX: Jump 16 rows)",
            "K3: Type  (FX: Div/Mult/Trig)",
            "K4: BPM   (FX: Fast +/-5)",
            "OCT-/+: Octave (-2..+4)",
            "FX+OCT-/+: Len 1..128 steps",
            "K2 / OCT-/+: Turn Help Page"
        },
        {
            "2/12: NOTE ENTRY & LIVE",
            "Keys 1-16: Note + preview",
            "OCT-+OCT+: Tie (===) sustain",
            "REC (Hold): Clear/Rest step",
            "FX+Key: Mute | REC+Key: Solo",
            "PLAY: Start / Stop tracker",
            "FX + PLAY (hold): Live Fill",
            "2x REC (450ms): MIDI Panic"
        },
        {
            "3/12: RAM SLOTS & QUEUE",
            "SAVE: Swap RAM Slot A to B",
            "  (2 full songs in RAM live)",
            "FX+SAVE + 2xOCT+: Save Var.",
            "Pattern Queue (bar-synced):",
            "  FX+SEQ to 10. QUEUE P1/P2",
            "  Switches P1/P2 on beat 1",
            "Order List: SEQ to 9. ORDER"
        },
        {
            "4/12: TRACK MODES (KNOB 3)",
            "NOTE: Pitch + Gate + CC74",
            "TRIG: Fixed drum note",
            "  (FX+K3 sets drum note)",
            "CLK : Clock pulse every step",
            "CVMD: 14-bit PitchBend CV",
            "  LFO/Acc/Env to CM1A CV",
            "EXT : Auto-locks MIDI Clock"
        },
        {
            "5/12: STEP FX MARKERS",
            "C-4  : Clean note event",
            "C-4? : Probability (100%)",
            "C-42..4: Ratchet x2..x4",
            "C-4~ : Glide (MIDI CC 65)",
            "C-4^ : Filter/Mod (CC 74)",
            "C-4* : Multiple FX active",
            "===  : Gapless note sustain"
        },
        {
            "6/12: COPY / PASTE / UNDO",
            "Open Menu: Hold FX + SEQ",
            "4. COPY TRK / 5. PASTE TRK",
            "7. COPY PAT / 8. PASTE PAT",
            "11. COPY 4-STEP BLOCK",
            "12. PASTE 4-STEP BLOCK",
            "Undo edit: SEQ to 10. UNDO",
            "Clear: SEQ to 17. CLEAR"
        },
        {
            "7/12: FLASH FILES (FX+SEQ)",
            "32 slots in 512KB SPI Flash",
            "1. LOAD: Load selected slot",
            "2. SAVE: Overwrite current",
            "3. VARIANT: AAA001 to AAA002",
            "4. SAVE NEW: AAA001 to AAB001",
            "Confirm saves with 2x OCT+",
            "Boot + REC: USB Flash Drive"
        },
        {
            "8/12: SEQ TOOLS 1 - 8",
            "1. TRSP : Transpose +/- semi",
            "2. ROT  : Rotate steps L/R",
            "3. EUCL : Euclidean rhythms",
            "4. FILL : Fill density %",
            "5. PROB : Step probability %",
            "6. SCALE: Snap to scale",
            "7. RATCH: 1x-4x | 8. SWING %"
        },
        {
            "9/12: SEQ TOOLS 9 - 16",
            "9. ORDER: P1/P2 song chain",
            "10. UNDO: Restore last edit",
            "11. GLIDE: Portamento CC65",
            "12. GATE: Note gate length",
            "13. HUMAN: Velocity/time var",
            "14. CC74: Step filter/mod",
            "15. ARP : Smart arpeggiator"
        },
        {
            "10/12: SEQ TOOLS 17 - 24",
            "16. CHAN: MIDI Ch 1..16",
            "17. CLEAR: Clear Trk / Pat",
            "18. DELAY: Micro-timing dly",
            "19. OCTAV: Acid octave jumps",
            "20. LFO : Auto-LFO CC74/CV",
            "21. PC  : Bank/Prog Change",
            "22. COND | 23. ACC | 24. DIR"
        },
        {
            "11/12: SEQ TOOLS 25 - 33",
            "25. TURING: Scale lock 0-100%",
            "26. SCENES: Mute Scenes S1-8",
            "27. CHORD : Poly Triad/7th",
            "28. RESET : Bar clock reset",
            "29. MOD/CHK: Trk1 mod/choke",
            "30. CC ENV: Snappy AD env",
            "31.PRST | 32.OFST | 33.VGRV"
        },
        {
            "12/12: EURORACK & CM1A TIP",
            "CM1A Setup (CVMD track):",
            " Set PitchBend +/-12 semi",
            " Duophonic: T1=Pitch/Gate,",
            " T2 (CVMD)=Smooth CV2 mod!",
            "13. MANUAL: Opens this guide",
            "Save/Load .TRK: 100% PC/Lin",
            "Press [SEQ] anytime to exit"
        },
        {
            "13/13: NEW IN v2.4.8",
            " SEQ #33: Velocity Groove",
            " SEQ #34-35: CV Uni/Duck/Slew",
            " SEQ #36: Pat Snap & Reload",
            " SEQ #37: MIDI-In Step Rec",
            " SEQ #38: UI Theme Select",
            " + FT2 Chain Block Lengths",
            "Press [SEQ] anytime to exit"
        }
    };
    uint8_t p = g_trk_ui.help_page % 13u;
    fill_rect(fb, 0, 0, TRK_LCD_W, 15, C_WHITE);
    draw_str(fb, 4, 4, PAGES[p][0], C_DARK_INK, C_WHITE);
    for (uint8_t r = 1; r < 8u; r++) {
        int y = 20 + (r - 1) * 28;
        uint16_t bg = (r & 1u) ? C_SURF : C_GRID_ALT;
        fill_rect(fb, 4, y, TRK_LCD_W - 8, 24, bg);
        draw_str(fb, 8, y + 8, PAGES[p][r], C_WHITE, bg);
    }
}

static void render_chain_menu(uint16_t fb[TRK_LCD_H][TRK_LCD_W])
{
    trk_song_file_t *s = &g_trk.slot_a;
    char line[38];
    fill_rect(fb, 0, 0, TRK_LCD_W, 15, C_WHITE);
    trk_fmt(line, 37, "ORDER LIST LEN:%02u [K4] [SEQ]OK", s->chain_len);
    draw_str(fb, 4, 4, line, C_DARK_INK, C_WHITE);
    uint8_t top = g_trk_ui.chain_sel >= 10u ? (uint8_t)(g_trk_ui.chain_sel - 9u) : 0u;
    for (uint8_t r = 0; r < 10u; r++) {
        uint8_t idx = (uint8_t)(top + r);
        int y = 20 + r * 20;
        int sel = (idx == g_trk_ui.chain_sel);
        int active = (idx < s->chain_len);
        uint16_t bg = sel ? C_WHITE : (active ? C_SURF : C_GRID_ALT);
        uint16_t fg = sel ? C_DARK_INK : (active ? C_WHITE : C_SILVER);
        uint8_t rp = s->chain[idx].repeats ? s->chain[idx].repeats : 1u;
        trk_fmt(line, 37, "%02u: PAT P%u  x%02u  %s", idx + 1u,
                (s->chain[idx].pattern_idx % TRK_PATTERNS_MAX) + 1u, rp,
                active ? (g_trk.playing && g_trk.chain_pos == idx ? "<PLAY>" : "ACTIVE") : "(END)");
        fill_rect(fb, 4, y, TRK_LCD_W - 8, 17, bg);
        draw_str(fb, 8, y + 5, line, fg, bg);
    }
}

static void render_perform_view(uint16_t fb[TRK_LCD_H][TRK_LCD_W])
{
    trk_song_file_t *s = &g_trk.slot_a;
    trk_pattern_t *pat = trk_pat(s, g_trk.sel_pattern);
    char buf[38];

    fill_rect(fb, 0, 0, TRK_LCD_W, 15, C_WHITE);
    if (g_trk.queued_pattern != 0xFFu)
        trk_fmt(buf, 37, "LIVE P%02u>P%02u %3uBPM %s", (g_trk.sel_pattern % TRK_PATTERNS_MAX) + 1u,
                (g_trk.queued_pattern % TRK_PATTERNS_MAX) + 1u, s->bpm, g_trk.playing ? "PLAY" : "STOP");
    else
        trk_fmt(buf, 37, "LIVE PERF P%02u %3uBPM %s", (g_trk.sel_pattern % TRK_PATTERNS_MAX) + 1u,
                s->bpm, g_trk.playing ? "PLAY" : "STOP");
    draw_str(fb, 4, 4, buf, C_DARK_INK, C_WHITE);

    /* 4x4 spår-matris (T01..T16) med live steg-indikator och Mute/Solo-status */
    for (uint8_t t = 0u; t < 16u; t++) {
        uint8_t col = t & 3u, row = t >> 2;
        int x = 4 + col * 59, y = 20 + row * 48;
        trk_track_t *tr = &pat->tracks[t];
        int active_trk = (t < s->active_tracks);
        int is_sel = (t == g_trk.sel_track);
        uint16_t bg = !active_trk ? C_GRID_ALT : (tr->mute ? C_SURF : C_ACCENT);
        uint16_t fg = (!active_trk || tr->mute) ? C_SILVER : C_DARK_INK;
        if (is_sel) {
            fill_rect(fb, x - 2, y - 2, 59, 48, C_WHITE);
        }
        fill_rect(fb, x, y, 55, 44, bg);

        const char *tp = tr->type == TRK_TYPE_TRIG ? "TRG" : tr->type == TRK_TYPE_CLK ? "CLK" : tr->type == TRK_TYPE_CVMOD ? "CVM" : "NOT";
        trk_fmt(buf, 12, "T%02u %s", t + 1u, tp);
        draw_str(fb, x + 4, y + 5, buf, fg, bg);

        if (!active_trk) {
            draw_str(fb, x + 4, y + 18, "OFF", C_SILVER, bg);
        } else if (tr->mute) {
            draw_str(fb, x + 4, y + 18, "MUTED", C_WARN_RED, bg);
        } else {
            uint8_t len = tr->length ? tr->length : 16u;
            uint8_t cur = (uint8_t)((g_trk.cur_step[t] % len) + 1u);
            trk_fmt(buf, 12, "%03u/%03u", cur, len);
            draw_str(fb, x + 4, y + 18, buf, fg, bg);
        }
        trk_fmt(buf, 12, "CH%02u", (tr->midi_ch & 0x0Fu) + 1u);
        draw_str(fb, x + 4, y + 31, buf, fg, bg);
    }

    fill_rect(fb, 0, 212, TRK_LCD_W, 11, C_BG);
    if (g_trk.momentary_fill)
        draw_str(fb, 4, 214, ">>> MOMENTARY FILL ACTIVE <<<", C_WARN_YEL, C_BG);
    else
        draw_str(fb, 4, 214, "[1-16]MUTE [REC]SOLO [17-24]Q-PAT", C_SILVER, C_BG);
}

void trk_ui_render(uint16_t fb[TRK_LCD_H][TRK_LCD_W])
{
    fill_rect(fb, 0, 0, TRK_LCD_W, TRK_LCD_H, C_BG);
    if (g_trk_ui.screen_dimmed) {
        draw_str(fb, 44, 108, "FM1-EURORACK // STANDBY", C_SILVER, C_BG);
        draw_str(fb, 48, 126, "TOUCH ANY KEY TO WAKE", C_SILVER, C_BG);
        return;
    }
    if (g_trk_ui.view == VIEW_HELP)
        render_help_menu(fb);
    else if (g_trk_ui.view == VIEW_TOOLS)
        render_tools_menu(fb);
    else if (g_trk_ui.view == VIEW_FILES)
        render_files_menu(fb);
    else if (g_trk_ui.view == VIEW_CHAIN)
        render_chain_menu(fb);
    else if (g_trk_ui.view == VIEW_PERFORM)
        render_perform_view(fb);
    else
        render_tracker_grid(fb);

    char foot[30];
    trk_song_file_t *s = &g_trk.slot_a;
    trk_step_t *st = &trk_pat(s, g_trk.sel_pattern)->tracks[g_trk.sel_track].steps[g_trk.sel_step];
    if (g_trk_ui.view == VIEW_TRACKER && st->active && (st->prob_2pct < 50u || st->ratchet > 1u || st->glide || st->delay)) {
        trk_fmt(foot, 29, "FX:P%u%% R%u D%u %s", (unsigned)(st->prob_2pct * 2u), st->ratchet, st->delay, st->glide ? "~" : "");
    } else if (g_trk.ram_warn == 1u && g_trk_ui.status_msg[0] == 0u) {
        trk_strcpy(foot, "WARN: RAM >90%!");
    } else {
        trk_fmt(foot, 29, "%.26s", g_trk_ui.status_msg);
    }

    uint8_t mem_pct = trk_ram_usage_pct();
    uint16_t mem_fg = (g_trk.ram_warn >= 2u) ? C_WARN_RED : (g_trk.ram_warn == 1u ? C_WARN_YEL : C_ACCENT);
    char mem_str[12];
    if (g_trk.ram_warn >= 2u) trk_strcpy(mem_str, "MEM FULL!");
    else if (g_trk.ram_warn == 1u) trk_fmt(mem_str, 12, "MEM:%u%%!", mem_pct);
    else trk_fmt(mem_str, 12, "MEM:%u%%", mem_pct);

    fill_rect(fb, 0, 224, TRK_LCD_W, 16, C_SURF);
    draw_str(fb, 4, 228, foot, (g_trk.ram_warn == 1u && g_trk_ui.status_msg[0] == 0u) ? C_WARN_YEL : C_WHITE, C_SURF);
    draw_str(fb, 174, 228, mem_str, mem_fg, C_SURF);
}
