/* SPDX-License-Identifier: GPL-3.0-only */
/* Hardvarubrygga for M-VAVE FM-1 Eurorack Tracker (AC791N / WL82 - Pass 2) */
#include "tracker.h"
#include "tracker_ui.h"

#define TRK_FLASH_BASE      0x00098000u
#define TRK_FLASH_SIZE      (512u * 1024u)
#define TRK_FLASH_SLOT_STEP 0x5000u /* 16 KB per latplats -> 32 platser i 512 KB */

static uint8_t trk_flash_sector_buf[4096] __attribute__((section(".pool"), aligned(4)));

/* 1. USB-MIDI utgang (Note On vel 127, Note Off, CC 65 Glide & MIDI Clock) */
void trk_hw_midi_send(uint8_t status, uint8_t d1, uint8_t d2)
{
    uint8_t st = status & 0xF0u;
    if (st == 0x90u)
        midi_out_event(0x09u | ((uint32_t)status << 8) | ((uint32_t)(d1 & 0x7Fu) << 16) | ((uint32_t)(d2 & 0x7Fu) << 24));
    else if (st == 0x80u)
        midi_out_event(0x08u | ((uint32_t)status << 8) | ((uint32_t)(d1 & 0x7Fu) << 16));
    else if (st == 0xB0u)
        midi_out_event(0x0Bu | ((uint32_t)status << 8) | ((uint32_t)(d1 & 0x7Fu) << 16) | ((uint32_t)(d2 & 0x7Fu) << 24));
    else if (st == 0xC0u)
        midi_out_event(0x0Cu | ((uint32_t)status << 8) | ((uint32_t)(d1 & 0x7Fu) << 16));
}

void trk_hw_midi_realtime(uint8_t msg)
{
    if (msg == 0xF8u || msg == 0xFAu || msg == 0xFCu)
        midi_out_event(0x0Fu | ((uint32_t)msg << 8));
}

/* 2. SPI Flash Filhantering med TRK1-synk & kollisionsskydd */
static void trk_flash_scan_slots(void)
{
    for (uint8_t i = 0; i < TRK_FLASH_SLOTS; i++) {
        uint32_t off = TRK_FLASH_BASE + (uint32_t)i * TRK_FLASH_SLOT_STEP;
        g_trk_ui.flash_valid[i] = 0;
        memset(g_trk_ui.flash_names[i], 0, 9);
        if (!flash_ok) continue;
        if (st_read(off, trk_flash_sector_buf, 64u) == 0) {
            if (trk_flash_sector_buf[0] == 'T' && trk_flash_sector_buf[1] == 'R' && trk_flash_sector_buf[2] == 'K') {
                if (trk_flash_sector_buf[3] == '2') {
                    g_trk_ui.flash_valid[i] = 1;
                    memcpy(g_trk_ui.flash_names[i], &trk_flash_sector_buf[4], 8);
                } else if (trk_flash_sector_buf[3] == '3') {
                    uint8_t hdr[16] = {0};
                    size_t sp = 8u, dp = 0u;
                    while (sp < 64u && dp < 16u) {
                        uint8_t tag = trk_flash_sector_buf[sp++];
                        size_t cnt = (size_t)(tag & 0x7Fu) + 1u;
                        if (dp + cnt > 16u) cnt = 16u - dp;
                        if (tag & 0x80u) { if (sp >= 64u) break; memset(hdr + dp, trk_flash_sector_buf[sp++], cnt); }
                        else { if (sp + cnt > 64u) break; memcpy(hdr + dp, trk_flash_sector_buf + sp, cnt); sp += cnt; }
                        dp += cnt;
                    }
                    g_trk_ui.flash_valid[i] = 1;
                    memcpy(g_trk_ui.flash_names[i], &hdr[4], 8);
                }
                g_trk_ui.flash_names[i][8] = '\0';
            }
        }
    }
}

static int trk_flash_save_slot(uint8_t slot_idx)
{
    uint32_t off = TRK_FLASH_BASE + (uint32_t)(slot_idx % TRK_FLASH_SLOTS) * TRK_FLASH_SLOT_STEP;
    uint32_t raw_len = sizeof(trk_song_file_t);
    const uint8_t *raw = (const uint8_t *)(&g_trk.slot_a);
    uint32_t i = 0u, sec_off = 0u, bp = 8u;
    if (!flash_ok) return -1;
    memset(trk_flash_sector_buf, 0xFF, 4096u);
    trk_flash_sector_buf[0] = 'T'; trk_flash_sector_buf[1] = 'R'; trk_flash_sector_buf[2] = 'K'; trk_flash_sector_buf[3] = '3';
    trk_flash_sector_buf[4] = (uint8_t)(raw_len & 0xFFu); trk_flash_sector_buf[5] = (uint8_t)((raw_len >> 8) & 0xFFu);
    trk_flash_sector_buf[6] = (uint8_t)((raw_len >> 16) & 0xFFu); trk_flash_sector_buf[7] = (uint8_t)((raw_len >> 24) & 0xFFu);
    while (i < raw_len) {
        uint8_t b0 = raw[i];
        uint32_t run4 = 1u, run1 = 1u, lit = 1u;
        while (i + (run4 + 1u) * 4u <= raw_len && run4 < 64u && memcmp(raw + i, raw + i + run4 * 4u, 4u) == 0) run4++;
        while (i + run1 < raw_len && run1 < 64u && raw[i + run1] == b0) run1++;
        if (run4 >= 2u && run4 * 4u >= run1) {
            if (bp + 5u > 4096u) {
                if (sec_off + 4096u > TRK_FLASH_SLOT_STEP) return -4;
                if (st_erase(off + sec_off) != 0) return -2;
                if (st_prog(off + sec_off, trk_flash_sector_buf, 4096u) != 0) return -3;
                sec_off += 4096u; bp = 0u; memset(trk_flash_sector_buf, 0xFF, 4096u);
            }
            trk_flash_sector_buf[bp++] = (uint8_t)(0xC0u | (run4 - 1u));
            memcpy(trk_flash_sector_buf + bp, raw + i, 4u);
            bp += 4u; i += run4 * 4u;
        } else if (run1 >= 3u) {
            if (bp + 2u > 4096u) {
                if (sec_off + 4096u > TRK_FLASH_SLOT_STEP) return -4;
                if (st_erase(off + sec_off) != 0) return -2;
                if (st_prog(off + sec_off, trk_flash_sector_buf, 4096u) != 0) return -3;
                sec_off += 4096u; bp = 0u; memset(trk_flash_sector_buf, 0xFF, 4096u);
            }
            trk_flash_sector_buf[bp++] = (uint8_t)(0x80u | (run1 - 1u));
            trk_flash_sector_buf[bp++] = b0;
            i += run1;
        } else {
            while (i + lit < raw_len && lit < 128u) {
                if (i + lit + 2u < raw_len && raw[i + lit] == raw[i + lit + 1u] && raw[i + lit] == raw[i + lit + 2u]) break;
                if (i + lit + 8u <= raw_len && memcmp(raw + i + lit, raw + i + lit + 4u, 4u) == 0) break;
                lit++;
            }
            if (bp + 1u + lit > 4096u) {
                if (sec_off + 4096u > TRK_FLASH_SLOT_STEP) return -4;
                if (st_erase(off + sec_off) != 0) return -2;
                if (st_prog(off + sec_off, trk_flash_sector_buf, 4096u) != 0) return -3;
                sec_off += 4096u; bp = 0u; memset(trk_flash_sector_buf, 0xFF, 4096u);
            }
            trk_flash_sector_buf[bp++] = (uint8_t)(lit - 1u);
            memcpy(trk_flash_sector_buf + bp, raw + i, lit);
            bp += lit; i += lit;
        }
    }
    if (bp > 0u) {
        if (sec_off + 4096u > TRK_FLASH_SLOT_STEP) return -4;
        if (st_erase(off + sec_off) != 0) return -2;
        if (st_prog(off + sec_off, trk_flash_sector_buf, 4096u) != 0) return -3;
    }
    trk_flash_scan_slots();
    return 0;
}

static int trk_flash_load_slot(uint8_t slot_idx)
{
    uint8_t idx = slot_idx % TRK_FLASH_SLOTS;
    uint32_t off = TRK_FLASH_BASE + (uint32_t)idx * TRK_FLASH_SLOT_STEP;
    uint32_t total = sizeof(trk_song_file_t);
    trk_song_file_t *dst = &g_trk.slot_a;
    if (!flash_ok || !g_trk_ui.flash_valid[idx]) return -1;
    trk_midi_panic();
    if (st_read(off, trk_flash_sector_buf, 4096u) != 0) return -2;
    if (trk_flash_sector_buf[0] == 'T' && trk_flash_sector_buf[1] == 'R' && trk_flash_sector_buf[2] == 'K' && trk_flash_sector_buf[3] == '3') {
        uint32_t orig = (uint32_t)trk_flash_sector_buf[4] | ((uint32_t)trk_flash_sector_buf[5] << 8) |
                        ((uint32_t)trk_flash_sector_buf[6] << 16) | ((uint32_t)trk_flash_sector_buf[7] << 24);
        if (orig < 64u || orig > total) return -3;
        uint8_t *out = (uint8_t *)dst;
        uint32_t sec_off = 0u, sp = 8u, dp = 0u;
        memset(out, 0, total);
        while (dp < orig) {
            if (sp + 130u > 4096u && sec_off + 4096u < TRK_FLASH_SLOT_STEP) {
                uint32_t rem = 4096u - sp;
                for (uint32_t m = 0u; m < rem; m++) trk_flash_sector_buf[m] = trk_flash_sector_buf[sp + m];
                sec_off += 4096u;
                if (st_read(off + sec_off, trk_flash_sector_buf + rem, 4096u - rem) != 0) return -2;
                sp = 0u;
            }
            if (sp >= 4096u) break;
            uint8_t tag = trk_flash_sector_buf[sp++];
            if ((tag & 0xC0u) == 0xC0u) {
                uint32_t cnt4 = (uint32_t)(tag & 0x3Fu) + 1u;
                if (sp + 4u > 4096u) return -3;
                for (uint32_t k = 0u; k < cnt4 && dp < orig; k++) {
                    uint32_t c = orig - dp < 4u ? orig - dp : 4u;
                    memcpy(out + dp, trk_flash_sector_buf + sp, c);
                    dp += c;
                }
                sp += 4u;
            } else if (tag & 0x80u) {
                uint32_t cnt = (uint32_t)(tag & 0x3Fu) + 1u;
                if (dp + cnt > orig) cnt = orig - dp;
                if (sp >= 4096u) return -3;
                memset(out + dp, trk_flash_sector_buf[sp++], cnt);
                dp += cnt;
            } else {
                uint32_t cnt = (uint32_t)(tag & 0x7Fu) + 1u;
                if (dp + cnt > orig) cnt = orig - dp;
                if (sp + cnt > 4096u) return -3;
                memcpy(out + dp, trk_flash_sector_buf + sp, cnt);
                sp += cnt; dp += cnt;
            }
        }
        dst->magic[0] = TRK_MAGIC_0; dst->magic[1] = TRK_MAGIC_1; dst->magic[2] = TRK_MAGIC_2; dst->magic[3] = TRK_MAGIC_3;
    } else {
        if (st_read(off, (uint8_t *)dst, total) != 0) return -2;
        if (!trk_validate_header(dst, total)) return -3;
    }
    memcpy(dst->name, g_trk_ui.flash_names[idx], 9);
    g_trk_ui.loaded_slot[g_trk.active_slot ? 1 : 0] = (int8_t)idx;
    return 0;
}

static int trk_name_exists_in_flash(const char *name)
{
    for (uint8_t i = 0; i < TRK_FLASH_SLOTS; i++)
        if (g_trk_ui.flash_valid[i] && memcmp(g_trk_ui.flash_names[i], name, 6) == 0) return 1;
    return 0;
}

static uint8_t trk_find_free_slot(uint8_t fb)
{
    for (uint8_t i = 0; i < TRK_FLASH_SLOTS; i++)
        if (!g_trk_ui.flash_valid[i]) return i;
    return fb % TRK_FLASH_SLOTS;
}

static void trk_prep_save(uint8_t mode, trk_song_file_t *s)
{
    trk_flash_scan_slots();
    uint8_t ri = g_trk.active_slot ? 1u : 0u;
    char c[9]; memcpy(c, s->name, 9);
    uint8_t t = g_trk_ui.flash_slot_sel % TRK_FLASH_SLOTS;
    if (mode == 1 && g_trk_ui.loaded_slot[ri] >= 0) t = (uint8_t)g_trk_ui.loaded_slot[ri];
    else if (mode == 2) {
        int g = 999;
        do { if (!trk_next_version_name(c, c)) break; } while (trk_name_exists_in_flash(c) && g-- > 0);
        t = trk_find_free_slot(t);
    } else if (mode == 3) {
        int g = 999;
        do { trk_next_song_name(c, c); } while (trk_name_exists_in_flash(c) && g-- > 0);
        t = trk_find_free_slot(t);
    }
    g_trk_ui.confirm_save_mode = mode;
    g_trk_ui.confirm_target_slot = t;
    memcpy(g_trk_ui.confirm_name, c, 9);
    trk_fmt(g_trk_ui.status_msg, 31, "SAVE %.6s #%02u? [OCT+]", c, t + 1u);
}

static void trk_exec_save(trk_song_file_t *s)
{
    uint8_t t = g_trk_ui.confirm_target_slot % TRK_FLASH_SLOTS;
    uint8_t ri = g_trk.active_slot ? 1u : 0u;
    memcpy(s->name, g_trk_ui.confirm_name, 9); s->magic[0]=TRK_MAGIC_0; s->magic[1]=TRK_MAGIC_1; s->magic[2]=TRK_MAGIC_2; s->magic[3]=TRK_MAGIC_3;
    g_trk_ui.flash_slot_sel = t;
    g_trk_ui.confirm_save_mode = 0;
    if (trk_flash_save_slot(t) == 0) {
        g_trk_ui.loaded_slot[ri] = (int8_t)t;
        trk_fmt(g_trk_ui.status_msg, 31, "SAVED #%02u %.6s", t + 1u, s->name);
    } else trk_strcpy(g_trk_ui.status_msg, "FLASH WRITE ERR");
    g_trk_ui.view = VIEW_TRACKER;
}
/* 3. LCD Framebuffer i Pool/BSS RAM */
static uint16_t trk_lcd_fb[TRK_LCD_H][TRK_LCD_W] __attribute__((section(".pool"), aligned(4)));

static void trk_hw_lcd_flush(void)
{
    uint16_t *p = &trk_lcd_fb[0][0];
    trk_ui_render(trk_lcd_fb);
    for (uint32_t i = 0; i < (uint32_t)(TRK_LCD_W * TRK_LCD_H); i++) {
        uint16_t c = p[i];
        p[i] = (uint16_t)((c >> 8) | (c << 8));
    }
    lcd_blit(0, 0, TRK_LCD_W, TRK_LCD_H, p);
}

/* 4. Fysiska rattar, knappar & 27 tangenter */
static uint32_t trk_prev_btns;
static uint32_t trk_prev_keys;
static uint32_t trk_last_act_ms;

static void trk_adjust_tool_val(int dir)
{
    uint8_t idx = g_trk_ui.tool_sel;
    int v = g_trk_ui.tool_val[idx] + dir;
    switch (idx) {
        case 0: if (v < -24) v = -24; if (v > 24) v = 24; break;
        case 1: v = (dir >= 0) ? 1 : -1; break;
        case 2: if (v < 1) v = 1; if (v > 16) v = 16; break;
        case 3: if (v < 1) v = 1; if (v > 16) v = 16; break;
        case 4: v = g_trk_ui.tool_val[idx] + dir * 5; if (v < 0) v = 0; if (v > 100) v = 100; break;
        case 5: v = (v + 70) % 7; break;
        case 6: if (v < 1) v = 1; if (v > 4) v = 4; break;
        case 7: if (v < 50) v = 50; if (v > 75) v = 75; break;
        case 8: case 10: v = (v & 1); break;
        case 11: v = (g_trk_ui.tool_val[idx] < 10 ? 50 : g_trk_ui.tool_val[idx]) + dir * 10; if (v < 10) v = 10; if (v > 100) v = 100; break;
        case 12: v = g_trk_ui.tool_val[idx] + dir * 10; if (v < 0) v = 0; if (v > 100) v = 100; break;
        case 13: v = (v + 4) & 3; break;
        case 14: v = (v + 50) % 5; break;
        case 15: v = (v + 30) % 3; break;
        case 16: v = (v & 1); break;
        case 17: if (v < 0) v = 0; if (v > 5) v = 5; break;
        case 18: v = (v & 1); break;
        case 19: v = (v + 40) % 4; break;
        case 20: if (v < 0) v = 0; if (v > 128) v = 128; break;
        case 21: v = (v + 110) % TRK_COND_COUNT; break;
        case 22: v = (v + 4) & 3; break;
        case 23: v = (v + 40) % 4; break;
        case 24: v = g_trk_ui.tool_val[idx] + dir * 5; if (v < 0) v = 0; if (v > 100) v = 100; break;
        case 25: v = (v + 160) % 16; break;
        case 26: v = (v + 50) % 5; break;
        case 27: v = (v & 1); break;
        case 28: v = (v + 30) % 3; break;
        case 29: v = (v + 40) % 4; break;
        case 30: v = (v + 40) % 4; break;
        case 31: if (v < -20) v = -20; if (v > 20) v = 20; break;
        default: v = 0; break;
    }
    g_trk_ui.tool_val[idx] = (int8_t)v;
}

static void trk_hw_poll_inputs(void)
{
    uint32_t btns = fm1_in.buttons;
    uint32_t b_edge = btns & ~trk_prev_btns;
    trk_prev_btns = btns;
    if (trk_last_act_ms == 0u) trk_last_act_ms = fm1_ms;
    if (b_edge != 0u || (fm1_in.notes & ~trk_prev_keys) != 0u ||
        panel_enc(EN_K1) != 0 || panel_enc(EN_K2) != 0 || panel_enc(EN_K3) != 0 || panel_enc(EN_K4) != 0) {
        trk_last_act_ms = fm1_ms;
        if (g_trk_ui.screen_dimmed) { g_trk_ui.screen_dimmed = 0u; return; }
    } else if (!g_trk_ui.screen_dimmed && (fm1_ms - trk_last_act_ms) > 120000u) {
        g_trk_ui.screen_dimmed = 1u;
    }

    trk_song_file_t *s = &g_trk.slot_a;
    trk_track_t *tr = &s->patterns[g_trk.sel_pattern].tracks[g_trk.sel_track];
    int shift_held = ((btns >> panel.btn[B_FX]) & 1u) != 0;
    if (g_trk_ui.confirm_save_mode != 0) {
        if ((b_edge >> panel.btn[B_OCTUP]) & 1u) { trk_exec_save(s); return; }
        if (b_edge != 0 || panel_enc(EN_K1) != 0 || panel_enc(EN_K2) != 0 ||
            panel_enc(EN_K3) != 0 || panel_enc(EN_K4) != 0) {
            g_trk_ui.confirm_save_mode = 0;
            trk_strcpy(g_trk_ui.status_msg, "SAVE CANCELLED");
            return;
        }
    }

    int32_t k1 = panel_enc(EN_K1);
    if (k1 != 0) {
        if (g_trk_ui.view == VIEW_CHAIN) {
            uint8_t idx = g_trk_ui.chain_sel % TRK_CHAIN_MAX;
            uint8_t np = (uint8_t)((s->chain[idx].pattern_idx + 1u) % TRK_PATTERNS_MAX);
            uint8_t rp = s->chain[idx].repeats ? s->chain[idx].repeats : 1u;
            uint8_t nl = s->chain_len <= idx ? (uint8_t)(idx + 1u) : s->chain_len;
            trk_chain_edit(idx, np, rp, nl);
        } else if (g_trk_ui.view == VIEW_TOOLS) trk_adjust_tool_val(k1 > 0 ? 1 : -1);
        else if (g_trk_ui.view == VIEW_FILES)
            g_trk_ui.flash_slot_sel = (uint8_t)((g_trk_ui.flash_slot_sel + (k1 > 0 ? 1 : 31)) % TRK_FLASH_SLOTS);
        else if (shift_held) {
            int32_t nt = (int32_t)s->active_tracks + (k1 > 0 ? 1 : -1);
            trk_set_active_tracks((uint8_t)(nt < 1 ? 1 : (nt > 16 ? 16 : nt)));
            trk_fmt(g_trk_ui.status_msg, 31, "TRACKS: %u", s->active_tracks);
        } else {
            if (k1 > 0 && g_trk.sel_track + 1u < s->active_tracks) g_trk.sel_track++;
            else if (k1 < 0 && g_trk.sel_track > 0u) g_trk.sel_track--;
        }
    }

    int32_t k2 = panel_enc(EN_K2);
    if (k2 != 0) {
        if (g_trk_ui.view == VIEW_TOOLS) {
            int j = shift_held ? 5 : 1;
            g_trk_ui.tool_sel = (uint8_t)((g_trk_ui.tool_sel + (k2 > 0 ? j : (32 - j))) % 32u);
        }
        else if (g_trk_ui.view == VIEW_FILES)
            g_trk_ui.file_sel = (uint8_t)((g_trk_ui.file_sel + (k2 > 0 ? 1 : 10)) % 11u);
        else if (g_trk_ui.view == VIEW_HELP) { g_trk_ui.help_page = (uint8_t)((g_trk_ui.help_page + (k2 > 0 ? 1 : 5)) % 6u); if (trk_easter_egg_konami(k2 > 0 ? 1u : 0u)) trk_fmt(g_trk_ui.status_msg, 31, "C64 SID6581 THEME UNLOCKED!"); }
        else {
            int32_t step_jump = shift_held ? 16 : 1;
            int32_t next_row = (int32_t)g_trk.sel_step + (k2 > 0 ? step_jump : -step_jump);
            while (next_row < 0) next_row += 128;
            g_trk.sel_step = (uint8_t)(next_row % 128);
        }
    }

    if (g_trk.ext_clk_active && (fm1_ms - g_trk.ext_clk_last_ms) > 600u)
        g_trk.ext_clk_active = 0u;

    int32_t k3 = panel_enc(EN_K3);
    if (k3 != 0 && g_trk_ui.view == VIEW_CHAIN) { uint8_t idx = g_trk_ui.chain_sel % TRK_CHAIN_MAX; int32_t nl = (int32_t)g_trk.chain_block_len[idx] + (k3 > 0 ? 4 : -4); if (nl < 0) nl = 128; if (nl > 128) nl = 0; trk_chain_set_len(idx, (uint8_t)nl); trk_fmt(g_trk_ui.status_msg, 31, nl ? "BLK LEN: %d" : "BLK LEN: AUTO", (int)nl); } else if (k3 != 0) {
        if (shift_held) {
            if (tr->type == TRK_TYPE_TRIG) {
                int32_t nn = (int32_t)tr->clk_note + (k3 > 0 ? 1 : -1);
                if (nn < 0) nn = 0;
                if (nn > 127) nn = 127;
                tr->clk_note = (uint8_t)nn;
                trk_fmt(g_trk_ui.status_msg, 31, "TRIG NOTE: %u", tr->clk_note);
            } else {
                tr->clk_div = trk_step_clk_div(tr->clk_div, k3 > 0 ? 1 : -1);
                if (tr->clk_div > 128u) trk_fmt(g_trk_ui.status_msg, 31, "CLK MULT x%u", tr->clk_div - 128u);
                else trk_fmt(g_trk_ui.status_msg, 31, "CLK DIV 1/%u", tr->clk_div);
            }
        } else {
            tr->type = (uint8_t)((tr->type + (k3 > 0 ? 1u : 2u)) % 3u);
            trk_fmt(g_trk_ui.status_msg, 31, "TYPE: %s",
                     tr->type == TRK_TYPE_TRIG ? "TRIG" : tr->type == TRK_TYPE_CLK ? "CLK" : "NOTE");
        }
    }

    int32_t k4 = panel_enc(EN_K4);
    if (k4 != 0 && g_trk_ui.view == VIEW_CHAIN) {
        int32_t nl = (int32_t)s->chain_len + (k4 > 0 ? 1 : -1);
        if (nl < 0) nl = 0; if (nl > (int32_t)TRK_CHAIN_MAX) nl = (int32_t)TRK_CHAIN_MAX;
        s->chain_len = (uint8_t)nl;
        trk_fmt(g_trk_ui.status_msg, 31, "CHAIN LEN: %u", s->chain_len);
    } else if (k4 != 0) {
        int32_t step = shift_held ? 5 : 1;
        int32_t nb = (int32_t)s->bpm + (k4 > 0 ? step : -step);
        if (nb < 40) nb = 40;
        if (nb > 240) nb = 240;
        s->bpm = (uint16_t)nb;
        trk_fmt(g_trk_ui.status_msg, 31, "BPM: %u", s->bpm);
    }

    g_trk.momentary_fill = (uint8_t)(shift_held && (((btns >> panel.btn[B_PLAY]) & 1u) != 0) && g_trk.playing);
    if ((b_edge >> panel.btn[B_PLAY]) & 1u && !shift_held) {
        if (g_trk.playing) { trk_stop(fm1_ms); trk_fmt(g_trk_ui.status_msg, 31, "STOPPED"); }
        else { trk_play(); trk_fmt(g_trk_ui.status_msg, 31, "PLAYING"); }
    }
    if ((b_edge >> panel.btn[B_REC]) & 1u) {
        trk_stop(fm1_ms);
        trk_fmt(g_trk_ui.status_msg, 31, "STOP (2X=PANIC)");
    }
    if ((b_edge >> panel.btn[B_SEQ]) & 1u) {
        if (shift_held) {
            if (g_trk_ui.view == VIEW_FILES) g_trk_ui.view = VIEW_TRACKER;
            else { trk_flash_scan_slots(); g_trk_ui.view = VIEW_FILES; }
        } else {
            g_trk_ui.view = (g_trk_ui.view == VIEW_TOOLS || g_trk_ui.view == VIEW_HELP || g_trk_ui.view == VIEW_CHAIN) ? VIEW_TRACKER : VIEW_TOOLS;
        }
    }
    if ((b_edge >> panel.btn[B_SAVE]) & 1u) {
        if (shift_held) trk_prep_save(2, s);
        else {
            trk_switch_slot(!g_trk.active_slot);
            trk_fmt(g_trk_ui.status_msg, 31, "SLOT %c ACTIVE", g_trk.active_slot ? 'B' : 'A');
        }
    }
    int octdn_held = ((btns >> panel.btn[B_OCTDN]) & 1u) != 0;
    int octup_held = ((btns >> panel.btn[B_OCTUP]) & 1u) != 0;
    if (g_trk_ui.view == VIEW_TRACKER && !shift_held &&
        (((b_edge >> panel.btn[B_OCTUP]) & 1u && octdn_held) ||
         ((b_edge >> panel.btn[B_OCTDN]) & 1u && octup_held))) {
        trk_enter_tie();
        g_trk.sel_step = (uint8_t)((g_trk.sel_step + 1u) % (tr->length ? tr->length : 16u));
        trk_fmt(g_trk_ui.status_msg, 31, "TIE (===) SET");
    } else if ((b_edge >> panel.btn[B_OCTDN]) & 1u) {
        if (g_trk_ui.view == VIEW_TOOLS) g_trk_ui.tool_sel = (uint8_t)((g_trk_ui.tool_sel + 37u) % 38u);
        else if (g_trk_ui.view == VIEW_FILES) g_trk_ui.file_sel = (uint8_t)((g_trk_ui.file_sel + 10u) % 11u);
        else if (g_trk_ui.view == VIEW_HELP) g_trk_ui.help_page = (uint8_t)((g_trk_ui.help_page + 5u) % 6u);
        else if (shift_held) { tr->length = tr->length > 1u ? tr->length - 1u : 128u; trk_fmt(g_trk_ui.status_msg, 31, "LEN: %u STEPS", tr->length); }
        else if (g_trk.octave > -2) { g_trk.octave--; trk_fmt(g_trk_ui.status_msg, 31, "OCTAVE %d", g_trk.octave); }
    }
    if (!octdn_held && ((b_edge >> panel.btn[B_OCTUP]) & 1u)) {
        if (g_trk_ui.view == VIEW_TOOLS) {
            uint8_t idx = g_trk_ui.tool_sel; int8_t v = g_trk_ui.tool_val[idx];
            switch (idx) {
                case 0: trk_tool_transpose(v); break;
                case 1: trk_tool_rotate(v); break;
                case 2: trk_tool_euclidean((uint8_t)v, tr->length, 60); break;
                case 3: trk_tool_fill((uint8_t)v, 60); break;
                case 4: trk_tool_probability(g_trk.sel_step, (uint8_t)v, 0); break;
                case 5: tr->scale = (uint8_t)((v + 70) % 7); trk_tool_transpose(0); break;
                case 6: trk_tool_ratchet(g_trk.sel_step, (uint8_t)v); break;
                case 7: trk_tool_swing((uint8_t)v); break;
                case 8: if (v) trk_tool_invert(); else trk_tool_reverse(); break;
                case 9: trk_tool_undo(); break;
                case 10: trk_tool_glide(g_trk.sel_step, (uint8_t)v); break;
                case 11: trk_tool_gate(g_trk.sel_step, (uint8_t)(v < 10 ? 50 : v)); break;
                case 12: trk_tool_humanize((uint8_t)v); break;
                case 13: trk_tool_cc_mod(g_trk.sel_step, (uint8_t)v); break;
                case 14: trk_tool_arp_dir((uint8_t)v, g_trk_ui.arp_dir); break;
                case 15: g_trk_ui.view = VIEW_CHAIN; trk_fmt(g_trk_ui.status_msg, 31, "ORDER LIST EDITOR"); return;
                case 16: trk_tool_clear((uint8_t)(v & 1)); break;
                case 17: trk_tool_delay(g_trk.sel_step, (uint8_t)v); break;
                case 18: trk_tool_octavize((uint8_t)(v & 1)); break;
                case 19: trk_tool_auto_lfo((uint8_t)v); break;
                case 20: trk_tool_prog_change((int16_t)(v - 1)); break;
                case 21: trk_tool_cond(g_trk.sel_step, (uint8_t)v); break;
                case 22: trk_tool_accent(g_trk.sel_step, (uint8_t)v); break;
                case 23: trk_tool_play_dir((uint8_t)v); break;
                case 24: trk_tool_turing((uint8_t)v); break;
                case 25: { uint8_t m = (uint8_t)((v + 160) % 16); if (m < 8u) trk_mute_scene_load(m); else trk_mute_scene_save(m & 7u); break; }
                case 26: trk_tool_chord_mode((uint8_t)v); break;
                case 27: trk_tool_clk_reset((uint8_t)v); break;
                case 28: trk_tool_mod_mode((uint8_t)v); break;
                case 29: trk_tool_env_ad((uint8_t)v); break;
                case 30: trk_tool_preset((uint8_t)v); break;
                case 31: trk_tool_clk_offset((int8_t)v); break;
                case 32: trk_tool_vel_groove((uint8_t)v); break;
                case 33: trk_tool_cv_pol((uint8_t)v); break;
                case 34: trk_tool_cv_slew((uint8_t)v); break;
                case 35: if (v&1) trk_pattern_reload(); else trk_pattern_snapshot(); break;
                case 36: trk_tool_step_rec((uint8_t)(v&1)); break;
                case 37: { uint8_t lim = g_trk.c64_unlocked ? 4u : 3u; g_trk.ui_theme = (uint8_t)((v + 40) % lim); } break;
            }
            g_trk_ui.view = VIEW_TRACKER;
            trk_fmt(g_trk_ui.status_msg, 31, "TOOL %u APPLIED", idx + 1u);
        } else if (g_trk_ui.view == VIEW_HELP) { g_trk_ui.help_page = (uint8_t)((g_trk_ui.help_page + 1u) % 6u); }
        else if (g_trk_ui.view == VIEW_FILES) {
            switch (g_trk_ui.file_sel) {
                case 0:
                    if (trk_flash_load_slot(g_trk_ui.flash_slot_sel) == 0)
                        trk_fmt(g_trk_ui.status_msg, 31, "LOADED %s", cur_song()->name);
                    else trk_fmt(g_trk_ui.status_msg, 31, "LOAD FAILED");
                    g_trk_ui.view = VIEW_TRACKER;
                    break;
                case 1: trk_prep_save(1, s); break;
                case 2: trk_prep_save(2, s); break;
                case 3: trk_prep_save(3, s); break;
                case 4: trk_switch_slot(!g_trk.active_slot); g_trk_ui.view = VIEW_TRACKER; break;
                case 5: trk_copy_track(); trk_fmt(g_trk_ui.status_msg, 31, "TRACK COPIED"); g_trk_ui.view = VIEW_TRACKER; break;
                case 6: trk_paste_track(); trk_fmt(g_trk_ui.status_msg, 31, "TRACK PASTED"); g_trk_ui.view = VIEW_TRACKER; break;
                case 7: trk_copy_pattern(); trk_fmt(g_trk_ui.status_msg, 31, "PATTERN COPIED"); g_trk_ui.view = VIEW_TRACKER; break;
                case 8: trk_paste_pattern(); trk_fmt(g_trk_ui.status_msg, 31, "PATTERN PASTED"); g_trk_ui.view = VIEW_TRACKER; break;
                case 9: { uint8_t nx = (uint8_t)((g_trk.sel_pattern + 1u) % TRK_PATTERNS_MAX); trk_queue_pattern(nx); trk_fmt(g_trk_ui.status_msg, 31, "QUEUED PAT P%u", nx + 1u); g_trk_ui.view = VIEW_TRACKER; break; }
                case 10: trk_copy_block(g_trk.sel_step, 4u); trk_fmt(g_trk_ui.status_msg, 31, "4-STEP BLOCK COPIED"); g_trk_ui.view = VIEW_TRACKER; break;
                case 11: trk_save_undo(); trk_paste_block(g_trk.sel_step); trk_fmt(g_trk_ui.status_msg, 31, "4-STEP BLOCK PASTED"); g_trk_ui.view = VIEW_TRACKER; break;
                case 12: g_trk_ui.help_page = 0; g_trk_ui.view = VIEW_HELP; break;
            }
        } else if (shift_held) { tr->length = tr->length < 128u ? tr->length + 1u : 1u; trk_fmt(g_trk_ui.status_msg, 31, "LEN: %u STEPS", tr->length); }
        else if (g_trk.octave < 4) {
            g_trk.octave++; trk_fmt(g_trk_ui.status_msg, 31, "OCTAVE +%d", g_trk.octave);
        }
    }

    uint32_t keys = fm1_in.notes;
    uint32_t k_edge = keys & ~trk_prev_keys;
    trk_prev_keys = keys;
    uint8_t rec_held = (uint8_t)((btns >> panel.btn[B_REC]) & 1u);
    for (uint32_t k = 0; k < 27u; k++) {
        if ((k_edge >> k) & 1u) {
            uint8_t ki = (uint8_t)(k % 23u);
            if (g_trk_ui.view == VIEW_TOOLS && ki < 16u) { g_trk_ui.tool_sel = (uint8_t)(ki + (shift_held ? 16u : 0u)); trk_fmt(g_trk_ui.status_msg, 31, "SELECT TOOL %u", g_trk_ui.tool_sel + 1u); }
            else if (rec_held && ki < 16u) {
                trk_pattern_t *sp = &s->patterns[g_trk.sel_pattern % TRK_PATTERNS_MAX];
                uint8_t any_other = 0;
                for (uint8_t t = 0; t < 16u; t++) if (t != ki && !sp->tracks[t].mute) any_other = 1u;
                for (uint8_t t = 0; t < 16u; t++) sp->tracks[t].mute = any_other ? (t != ki ? 1u : 0u) : 0u;
                trk_fmt(g_trk_ui.status_msg, 31, any_other ? "SOLO TRK %02u" : "UNSOLO ALL", ki + 1u);
            }
            else if (shift_held && ki < 16u) { trk_track_t *mt = &s->patterns[g_trk.sel_pattern].tracks[ki]; mt->mute ^= 1u; trk_fmt(g_trk_ui.status_msg, 31, "TRK %02u %s", ki + 1u, mt->mute ? "MUTED" : "UNMUTED"); }
            else if (trk_input_key(ki, 1)) { g_trk.sel_step = (uint8_t)((g_trk.sel_step + 1u) % (tr->length ? tr->length : 16u)); trk_fmt(g_trk_ui.status_msg, 31, "STEP %03u SET", g_trk.sel_step + 1u); }
            else { trk_fmt(g_trk_ui.status_msg, 31, "STEP %03u CLEARED", g_trk.sel_step + 1u); }
        }
    }
}

static void trk_msc_boot_loop(void)
{
    lcd_fill(0, 0, 240, 240, C_BG);
    draw_text_line(0, 80, 240, &AF_M, "USB MASS STORAGE", C_WHITE, C_BG, 1);
    draw_text_line(0, 110, 240, &AF_S, "512 KB FLASH (.TRK)", C_ACCENT, C_BG, 1);
    draw_text_line(0, 140, 240, &AF_S, "POWER CYCLE TO EXIT", C_SILVER, C_BG, 1);
    for (;;) { fm1_wdt_feed(); usb_retry(fm1_ms); fm1_delay_ms(10); }
}
