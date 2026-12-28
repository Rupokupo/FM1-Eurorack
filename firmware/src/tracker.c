/* SPDX-License-Identifier: GPL-3.0-only */
#include "tracker.h"
#if !defined(__PI32V2__)
#include <string.h>
#endif

#if defined(__PI32V2__)
trk_engine_t g_trk __attribute__((section(".pool")));
#else
trk_engine_t g_trk;
#endif

static const uint8_t CLK_DIVS[TRK_CLK_DIV_COUNT] = {
    136, 132, 131, 130, 1, 2, 3, 4, 5, 6, 7, 8, 9, 12, 16, 24, 32
};

uint8_t trk_step_clk_div(uint8_t cur_div, int dir)
{
    int idx = 0;
    for (int i = 0; i < (int)TRK_CLK_DIV_COUNT; i++) {
        if (CLK_DIVS[i] == cur_div) { idx = i; break; }
        if (CLK_DIVS[i] < cur_div) idx = i;
    }
    if (dir > 0) idx = (idx + 1) % (int)TRK_CLK_DIV_COUNT;
    else if (dir < 0) idx = (idx + (int)TRK_CLK_DIV_COUNT - 1) % (int)TRK_CLK_DIV_COUNT;
    return CLK_DIVS[idx];
}

#if !defined(__PI32V2__)
void (*g_trk_midi_tx_cb)(uint8_t, uint8_t, uint8_t) = 0;
void (*g_trk_midi_rt_cb)(uint8_t) = 0;
__attribute__((weak)) void trk_hw_midi_send(uint8_t status, uint8_t d1, uint8_t d2)
{
    if (g_trk_midi_tx_cb) g_trk_midi_tx_cb(status, d1, d2);
}

__attribute__((weak)) void trk_hw_midi_realtime(uint8_t msg)
{
    if (g_trk_midi_rt_cb) g_trk_midi_rt_cb(msg);
}
#endif

static uint32_t trk_rng_state = 0x12345678u;
static uint32_t trk_rand100(void)
{
    trk_rng_state = trk_rng_state * 1664525u + 1013904223u;
    return (trk_rng_state >> 16) % 100u;
}

static trk_song_file_t *cur_song(void)
{
    #if defined(__PI32V2__)
    return &g_trk.slot_a;
#else
    return g_trk.active_slot ? &g_trk.slot_b : &g_trk.slot_a;
#endif
}

static size_t trk_rle_pack_raw(const uint8_t *raw, size_t raw_len, uint8_t *dst, size_t max_len) {
    size_t out = 0u, i = 0u;
    while (i < raw_len) {
        size_t run4 = 1u, run1 = 1u;
        while (i + (run4 + 1u) * 4u <= raw_len && run4 < 64u && memcmp(raw + i, raw + i + run4 * 4u, 4u) == 0) run4++;
        while (i + run1 < raw_len && run1 < 64u && raw[i + run1] == raw[i]) run1++;
        if (run4 >= 2u && run4 * 4u >= run1) {
            if (out + 5u > max_len) return 0u;
            dst[out++] = (uint8_t)(0xC0u | (run4 - 1u));
            memcpy(dst + out, raw + i, 4u); out += 4u; i += run4 * 4u;
        } else if (run1 >= 3u) {
            if (out + 2u > max_len) return 0u;
            dst[out++] = (uint8_t)(0x80u | (run1 - 1u)); dst[out++] = raw[i]; i += run1;
        } else {
            size_t lit = 1u;
            while (i + lit < raw_len && lit < 128u) {
                if (i + lit + 2u < raw_len && raw[i + lit] == raw[i + lit + 1u] && raw[i + lit] == raw[i + lit + 2u]) break;
                if (i + lit + 8u <= raw_len && memcmp(raw + i + lit, raw + i + lit + 4u, 4u) == 0) break;
                lit++;
            }
            if (out + 1u + lit > max_len) return 0u;
            dst[out++] = (uint8_t)(lit - 1u); memcpy(dst + out, raw + i, lit); out += lit; i += lit;
        }
    }
    return out;
}

#if defined(__PI32V2__)
static int trk_rle_unpack_raw(const uint8_t *src, size_t len, uint8_t *out, size_t orig) {
    size_t sp = 0u, dp = 0u;
    while (sp < len && dp < orig) {
        uint8_t tag = src[sp++];
        if ((tag & 0xC0u) == 0xC0u) {
            size_t cnt4 = (size_t)(tag & 0x3Fu) + 1u;
            if (sp + 4u > len) return 0;
            for (size_t k = 0u; k < cnt4 && dp < orig; k++) {
                size_t c = orig - dp < 4u ? orig - dp : 4u;
                memcpy(out + dp, src + sp, c); dp += c;
            }
            sp += 4u;
        } else if (tag & 0x80u) {
            size_t cnt = (size_t)(tag & 0x3Fu) + 1u;
            if (dp + cnt > orig) cnt = orig - dp;
            if (sp >= len) return 0;
            memset(out + dp, src[sp++], cnt); dp += cnt;
        } else {
            size_t cnt = (size_t)(tag & 0x7Fu) + 1u;
            if (dp + cnt > orig) cnt = orig - dp;
            if (sp + cnt > len) return 0;
            memcpy(out + dp, src + sp, cnt); sp += cnt; dp += cnt;
        }
    }
    return (dp == orig) ? 1 : 0;
}

static uint8_t trk_rle_scratch[sizeof(trk_pattern_t) + 64u] __attribute__((section(".pool")));
static void trk_rle_compact(void) {
    uint32_t wp = 0u;
    for (uint8_t p = 0u; p < TRK_PATTERNS_MAX; p++) {
        uint16_t len = g_trk.rle_len[p];
        if (len > 0u) {
            if (g_trk.rle_off[p] != wp) { trk_memmove(g_trk.rle_pool + wp, g_trk.rle_pool + g_trk.rle_off[p], len); g_trk.rle_off[p] = wp; }
            wp += len;
        } else g_trk.rle_off[p] = 0u;
    }
    g_trk.rle_used = wp;
    uint32_t pct = (wp * 100u) / TRK_RLE_POOL_SIZE;
    g_trk.ram_warn = (pct >= 98u) ? 2u : (pct >= 90u ? 1u : 0u);
}
static void trk_rle_store_pat(uint8_t p, const trk_pattern_t *pat) {
    p %= TRK_PATTERNS_MAX;
    size_t clen = trk_rle_pack_raw((const uint8_t *)pat, sizeof(trk_pattern_t), trk_rle_scratch, sizeof(trk_rle_scratch));
    if (!clen) return;
    g_trk.rle_len[p] = 0u; trk_rle_compact();
    if (g_trk.rle_used + clen > TRK_RLE_POOL_SIZE) { g_trk.ram_warn = 2u; return; }
    g_trk.rle_off[p] = g_trk.rle_used; g_trk.rle_len[p] = (uint16_t)clen;
    memcpy(g_trk.rle_pool + g_trk.rle_used, trk_rle_scratch, clen);
    g_trk.rle_used += (uint32_t)clen;
    uint32_t pct = (g_trk.rle_used * 100u) / TRK_RLE_POOL_SIZE;
    g_trk.ram_warn = (pct >= 98u) ? 2u : (pct >= 90u ? 1u : 0u);
}
static void trk_rle_load_pat(uint8_t p, trk_pattern_t *dst) {
    p %= TRK_PATTERNS_MAX;
    if (g_trk.rle_len[p] > 0u && trk_rle_unpack_raw(g_trk.rle_pool + g_trk.rle_off[p], g_trk.rle_len[p], (uint8_t *)dst, sizeof(trk_pattern_t))) return;
    memset(dst, 0, sizeof(*dst));
}
static void trk_win_flush_slot(uint8_t sl) {
    uint8_t p = g_trk.win_idx[sl];
    if (p < TRK_PATTERNS_MAX && g_trk.win_dirty[sl]) { trk_rle_store_pat(p, &g_trk.win_pats[sl]); g_trk.win_dirty[sl] = 0u; }
}
static uint8_t trk_adj_pat(uint8_t p, int dir) {
    trk_song_file_t *s = cur_song();
    if (s->chain_len > 1u) {
        for (uint8_t i = 0u; i < s->chain_len; i++)
            if ((s->chain[i].pattern_idx % TRK_PATTERNS_MAX) == p)
                return s->chain[(i + s->chain_len + (uint8_t)dir) % s->chain_len].pattern_idx % TRK_PATTERNS_MAX;
    }
    return (uint8_t)((p + TRK_PATTERNS_MAX + (uint8_t)dir) % TRK_PATTERNS_MAX);
}
uint8_t trk_ram_usage_pct(void) { uint32_t pct = (g_trk.rle_used * 100u) / TRK_RLE_POOL_SIZE; return pct > 100u ? 100u : (uint8_t)pct; }
trk_pattern_t *trk_pat(trk_song_file_t *s, uint8_t p) {
    (void)s; p %= TRK_PATTERNS_MAX;
    for (uint8_t sl = 0u; sl < 3u; sl++) if (g_trk.win_idx[sl] == p) { g_trk.win_dirty[sl] = 1u; return &g_trk.win_pats[sl]; }
    uint8_t want[3] = { trk_adj_pat(p, -1), p, trk_adj_pat(p, 1) };
    for (uint8_t sl = 0u; sl < 3u; sl++) {
        if (g_trk.win_idx[sl] != want[0] && g_trk.win_idx[sl] != want[1] && g_trk.win_idx[sl] != want[2]) { trk_win_flush_slot(sl); g_trk.win_idx[sl] = 0xFFu; }
    }
    for (uint8_t w = 0u; w < 3u; w++) {
        uint8_t tgt = want[w], has = 0u;
        for (uint8_t sl = 0u; sl < 3u; sl++) if (g_trk.win_idx[sl] == tgt) has = 1u;
        if (!has) for (uint8_t sl = 0u; sl < 3u; sl++) if (g_trk.win_idx[sl] == 0xFFu) {
            trk_rle_load_pat(tgt, &g_trk.win_pats[sl]); g_trk.win_idx[sl] = tgt; g_trk.win_dirty[sl] = (tgt == p) ? 1u : 0u; break;
        }
    }
    for (uint8_t sl = 0u; sl < 3u; sl++) if (g_trk.win_idx[sl] == p) { g_trk.win_dirty[sl] = 1u; return &g_trk.win_pats[sl]; }
    return &g_trk.win_pats[1];
}
#else
uint8_t trk_ram_usage_pct(void) { return 0u; }
trk_pattern_t *trk_pat(trk_song_file_t *s, uint8_t p) { return &s->patterns[p % TRK_PATTERNS_MAX]; }
#endif

static trk_pattern_t *cur_pattern(void) {
    trk_song_file_t *s = cur_song();
    return trk_pat(s, g_trk.sel_pattern < TRK_PATTERNS_MAX ? g_trk.sel_pattern : 0);
}

static trk_track_t *cur_track(void)
{
    trk_song_file_t *s = cur_song();
    uint8_t t = g_trk.sel_track < s->active_tracks ? g_trk.sel_track : 0;
    return &cur_pattern()->tracks[t];
}

static void send_note_on_vel(uint8_t ch, uint8_t note, uint8_t vel)
{
    if (ch < 16u && note < 128u)
        trk_hw_midi_send((uint8_t)(0x90u | ch), note, vel & 0x7Fu);
}
static void send_pitch_bend(uint8_t ch, uint16_t val14) {
    if (val14 > 16383u) val14 = 16383u;
    trk_hw_midi_send((uint8_t)(0xE0u | (ch & 0x0Fu)), (uint8_t)(val14 & 0x7Fu), (uint8_t)((val14 >> 7) & 0x7Fu));
}

static void send_aftertouch(uint8_t ch, uint8_t val7) {
    trk_hw_midi_send((uint8_t)(0xD0u | (ch & 0x0Fu)), (uint8_t)(val7 & 0x7Fu), 0u);
}

static void send_note_on(uint8_t ch, uint8_t note) { send_note_on_vel(ch, note, 127u); }

static void send_note_off(uint8_t ch, uint8_t note)
{
    if (ch < 16u && note < 128u)
        trk_hw_midi_send((uint8_t)(0x80u | ch), note, 0u);
}

static void send_cc(uint8_t ch, uint8_t cc, uint8_t val)
{
    if (ch < 16u && cc < 128u && val < 128u)
        trk_hw_midi_send((uint8_t)(0xB0u | ch), cc, val);
}

static void send_pc(uint8_t ch, uint8_t pc)
{
    if (ch < 16u && pc < 128u)
        trk_hw_midi_send((uint8_t)(0xC0u | ch), pc, 0u);
}

static void trk_emit_pattern_pc(void)
{
    trk_song_file_t *s = cur_song();
    uint8_t p = g_trk.sel_pattern % TRK_PATTERNS_MAX;
    if (s->prog_change[p] > 0u) {
        uint8_t ch = (*trk_pat(s, (uint8_t)p)).tracks[0].midi_ch & 0x0Fu;
        send_pc(ch, (uint8_t)((s->prog_change[p] - 1u) & 0x7Fu));
    }
}
static void init_pattern_defaults(trk_pattern_t *pat) {
    memset(pat, 0, sizeof(*pat));
    for (uint32_t t = 0; t < TRK_MAX_TRACKS; t++) {
        trk_track_t *tr = &pat->tracks[t];
        tr->type = TRK_TYPE_NOTE; tr->midi_ch = (uint8_t)(t & 0x0Fu); tr->length = 16u;
        tr->clk_div = 1u; tr->clk_note = 60u; tr->turing_lock = 100u;
        for (uint32_t i = 0; i < TRK_MAX_STEPS; i++) { tr->steps[i].prob_2pct = 50u; tr->steps[i].ratchet = 1u; }
    }
}
static void init_song_defaults(trk_song_file_t *s, const char *name) {
    memset(s, 0, sizeof(*s));
    s->magic[0] = TRK_MAGIC_0; s->magic[1] = TRK_MAGIC_1; s->magic[2] = TRK_MAGIC_2; s->magic[3] = TRK_MAGIC_3;
    for (uint8_t k = 0u; k < 8u && name && name[k]; k++) s->name[k] = name[k];
    s->name[8] = '\0'; s->active_tracks = 4u; s->bpm = 120u; s->swing = 50u; s->send_midi_clock = 1u;
#if defined(__PI32V2__)
    memset(g_trk.rle_off, 0, sizeof(g_trk.rle_off)); memset(g_trk.rle_len, 0, sizeof(g_trk.rle_len));
    g_trk.rle_used = 0u; g_trk.ram_warn = 0u;
    for (uint8_t sl = 0u; sl < 3u; sl++) { g_trk.win_idx[sl] = 0xFFu; g_trk.win_dirty[sl] = 0u; }
    init_pattern_defaults(&g_trk.win_pats[1]);
    for (uint32_t p = 0; p < TRK_PATTERNS_MAX; p++) trk_rle_store_pat((uint8_t)p, &g_trk.win_pats[1]);
    g_trk.win_idx[1] = 0u; g_trk.win_dirty[1] = 0u;
#else
    for (uint32_t p = 0; p < TRK_PATTERNS_MAX; p++) init_pattern_defaults(&(*trk_pat(s, (uint8_t)p)));
#endif
}

void trk_init(void)
{
    uint32_t t;
    memset(&g_trk, 0, sizeof(g_trk));
    init_song_defaults(&g_trk.slot_a, "AAA001");
    #if !defined(__PI32V2__)
    init_song_defaults(&g_trk.slot_b, "BBB001");
#endif
    for (t = 0; t < TRK_MAX_TRACKS; t++) {
        g_trk.active_note[t] = 0xFFu;
        g_trk.glide_state[t] = 0xFFu;
    }
}

void trk_midi_panic(void)
{
    uint32_t t;
    trk_song_file_t *s = cur_song();
    trk_pattern_t *pat = cur_pattern();
    for (t = 0; t < TRK_MAX_TRACKS; t++) {
        uint8_t ch = pat->tracks[t].midi_ch & 0x0Fu;
        if (g_trk.active_note[t] != 0xFFu) {
            send_note_off(ch, g_trk.active_note[t]);
            g_trk.active_note[t] = 0xFFu;
        }
        send_cc(ch, 65u, 0u);
        g_trk.glide_state[t] = 0u;
        g_trk.gate_samples_left[t] = 0;
        g_trk.ratchet_rem[t] = 0;
    }
    g_trk.playing = 0u;
    if (s->send_midi_clock)
        trk_hw_midi_realtime(0xFCu);
}

void trk_play(void)
{
    uint32_t t;
    trk_song_file_t *s = cur_song();
    trk_midi_panic();
    g_trk.chain_pos = 0;
    g_trk.chain_rep_cnt = 0;
    g_trk.chain_step_cnt = 0;
    for (t = 0; t < TRK_MAX_TRACKS; t++) { g_trk.cv_target[t] = 8192u; g_trk.cv_cur[t] = 8192u; g_trk.cv_last_tx[t] = 0xFFFFu; }
    if (s->chain_len > 0)
        g_trk.sel_pattern = s->chain[0].pattern_idx % TRK_PATTERNS_MAX;
    for (t = 0; t < TRK_MAX_TRACKS; t++) {
        g_trk.cur_step[t] = 0xFFFFu;
        g_trk.loop_cnt[t] = 0u;
        g_trk.ping_dir[t] = 1;
        g_trk.step_sample_acc[t] = 0x7FFFFFFFu;
        g_trk.gate_samples_left[t] = 0;
        g_trk.active_note[t] = 0xFFu;
        g_trk.glide_state[t] = 0xFFu;
        g_trk.ratchet_rem[t] = 0;
    }
    g_trk.playing = 1u;
    trk_emit_pattern_pc();
    if (s->send_midi_clock)
        trk_hw_midi_realtime(0xFAu);
}

void trk_stop(uint32_t now_ms)
{
    uint32_t t;
    trk_song_file_t *s = cur_song();
    trk_pattern_t *pat = cur_pattern();
    int is_double_tap = (now_ms - g_trk.last_stop_ms) <= 450u;
    g_trk.last_stop_ms = now_ms;
    if (is_double_tap) {
        uint32_t ch, n;
        (void)n;
        for (ch = 0; ch < 16u; ch++) {
            send_cc((uint8_t)ch, 64u, 0u);
            send_cc((uint8_t)ch, 65u, 0u);
            send_cc((uint8_t)ch, 120u, 0u);
            send_cc((uint8_t)ch, 123u, 0u);
        }
        trk_midi_panic();
        g_trk.playing = 0u;
        return;
    }
    g_trk.playing = 0u;
    for (t = 0; t < TRK_MAX_TRACKS; t++) {
        uint8_t ch = pat->tracks[t].midi_ch & 0x0Fu;
        if (g_trk.active_note[t] != 0xFFu) {
            send_note_off(ch, g_trk.active_note[t]);
            g_trk.active_note[t] = 0xFFu;
        }
        send_cc(ch, 65u, 0u);
        g_trk.glide_state[t] = 0u;
        g_trk.gate_samples_left[t] = 0;
        g_trk.ratchet_rem[t] = 0;
    }
    if (s->send_midi_clock)
        trk_hw_midi_realtime(0xFCu);
}
static void trigger_track_step(uint8_t t_idx, trk_track_t *tr, uint16_t step_idx, uint32_t step_samples, int is_ratchet)
{
    uint8_t ch = tr->midi_ch & 0x0Fu;
    if (tr->mute) return;

    if (tr->type == TRK_TYPE_CLK) {
        if (g_trk.active_note[t_idx] != 0xFFu) send_note_off(ch, g_trk.active_note[t_idx]);
        if (tr->clk_reset && step_idx == 0u) { uint8_t rn = (uint8_t)(tr->clk_note + 12u < 128u ? tr->clk_note + 12u : 127u); send_note_on(ch, rn); send_note_off(ch, rn); }
        send_note_on(ch, tr->clk_note);
        g_trk.active_note[t_idx] = tr->clk_note;
        g_trk.gate_samples_left[t_idx] = step_samples / 2u;
        return;
    }

    trk_step_t *st = &tr->steps[step_idx];
    trk_step_t fill_st;
    if (g_trk.momentary_fill && tr->type != TRK_TYPE_CLK) {
        fill_st = *st; fill_st.active = 1u; fill_st.prob_2pct = 50u;
        fill_st.note = (tr->type == TRK_TYPE_TRIG) ? tr->clk_note : (st->active ? st->note : (uint8_t)(60u + (step_idx & 7u)));
        fill_st.ratchet = (step_idx & 1u) ? 2u : 1u;
        st = &fill_st;
    }
    trk_step_t logic_st;
    if (g_trk.logic_op[t_idx] > 0u) {
        trk_pattern_t *lp_pat = cur_pattern();
        uint8_t sa = g_trk.logic_src[t_idx] & 0x0Fu, sb = (g_trk.logic_src[t_idx] >> 4) & 0x0Fu;
        trk_track_t *ta = &lp_pat->tracks[sa], *tb = &lp_pat->tracks[sb];
        uint32_t la = ta->length ? ta->length : 16u, lb = tb->length ? tb->length : 16u;
        uint8_t a = (!ta->mute && ta->steps[g_trk.cur_step[sa] % la].active) ? 1u : 0u;
        uint8_t b = (!tb->mute && tb->steps[g_trk.cur_step[sb] % lb].active) ? 1u : 0u;
        uint8_t gate_ok = 0u;
        switch (g_trk.logic_op[t_idx] % 5u) {
            case 1u: gate_ok = (uint8_t)(a & b); break;
            case 2u: gate_ok = (uint8_t)(a | b); break;
            case 3u: gate_ok = (uint8_t)(a ^ b); break;
            case 4u: gate_ok = (uint8_t)(!a); break;
            default: gate_ok = 1u; break;
        }
        if (!gate_ok) {
            if (g_trk.active_note[t_idx] != 0xFFu) { send_note_off(ch, g_trk.active_note[t_idx]); g_trk.active_note[t_idx] = 0xFFu; g_trk.gate_samples_left[t_idx] = 0; }
            return;
        }
        if (!st->active) {
            memset(&logic_st, 0, sizeof(logic_st));
            logic_st.active = 1u;
            logic_st.note = (tr->type == TRK_TYPE_TRIG) ? (tr->clk_note & 0x7Fu) : (tr->root_note ? tr->root_note : 60u);
            logic_st.prob_2pct = 50u;
            st = &logic_st;
        }
    }
    if (!st->active) {
        if (st->tie && g_trk.active_note[t_idx] != 0xFFu) {
            g_trk.gate_samples_left[t_idx] = 0xFFFFFFFFu;
        } else if (!st->tie && g_trk.active_note[t_idx] != 0xFFu) {
            send_note_off(ch, g_trk.active_note[t_idx]);
            g_trk.active_note[t_idx] = 0xFFu;
            g_trk.gate_samples_left[t_idx] = 0;
        }
        return;
    }

    if (!is_ratchet && st->cond > 0u) {
        uint16_t lp = g_trk.loop_cnt[t_idx];
        int pass = 1;
        switch (st->cond) {
            case 1: pass=((lp%2u)==0u); break; case 2: pass=((lp%2u)==1u); break;
            case 3: pass=((lp%4u)==0u); break; case 4: pass=((lp%4u)==3u); break;
            case 5: pass=(lp==0u); break;      case 6: pass=(lp>0u); break;
            case 7: pass=(g_trk.momentary_fill!=0u); break;
            case 8: pass=(g_trk.momentary_fill==0u); break;
            case 9: pass=(g_trk.prev_step_fired[t_idx]!=0u); break;
            case 10: pass=(g_trk.prev_step_fired[t_idx]==0u); break;
            default: pass=1; break;
        }
        if (!pass) { g_trk.prev_step_fired[t_idx]=0u; if (g_trk.active_note[t_idx]!=0xFFu) { send_note_off(ch, g_trk.active_note[t_idx]); g_trk.active_note[t_idx]=0xFFu; } return; }
    }
    static const uint8_t ACC_VEL[4] = {100u, 64u, 127u, 1u};
    uint8_t sv = g_trk.step_vel[t_idx][step_idx % TRK_MAX_STEPS]; uint8_t out_vel = sv ? sv : ACC_VEL[st->accent & 3u], prob_pct = (uint8_t)(st->prob_2pct * 2u);
    if (!is_ratchet && prob_pct < 100u && (prob_pct == 0u || trk_rand100() >= prob_pct)) {
        g_trk.prev_step_fired[t_idx]=0u; if (g_trk.active_note[t_idx]!=0xFFu) { send_note_off(ch, g_trk.active_note[t_idx]); g_trk.active_note[t_idx]=0xFFu; } return;
    }
    if (!is_ratchet) g_trk.prev_step_fired[t_idx] = 1u;

    if (st->cc_mod > 0u) {
        static const uint8_t CC_VALS[4] = {0u, 42u, 88u, 127u};
        send_cc(ch, 74u, CC_VALS[st->cc_mod & 3u]);
    }
    int32_t raw_n = (int32_t)st->note;
    if (tr->pitch_follow > 0u && tr->pitch_follow <= TRK_MAX_TRACKS) {
        uint8_t m_idx = (uint8_t)(tr->pitch_follow - 1u);
        if (m_idx != t_idx && g_trk.active_note[m_idx] != 0xFFu) raw_n += ((int32_t)g_trk.active_note[m_idx] - 60);
    } else if (tr->mod_mode == 1u && t_idx > 0u && g_trk.active_note[0] != 0xFFu) raw_n += ((int32_t)g_trk.active_note[0] - 60);
    if (raw_n < 0) raw_n = 0;
    if (raw_n > 127) raw_n = 127;
    uint8_t out_note = trk_snap_to_scale((uint8_t)raw_n, tr->root_note, tr->scale);
    if (t_idx == 0u) {
        trk_pattern_t *cp = cur_pattern();
        for (uint8_t ct = 1u; ct < TRK_MAX_TRACKS; ct++) if (cp->tracks[ct].mod_mode == 2u && g_trk.active_note[ct] != 0xFFu) {
            send_note_off(cp->tracks[ct].midi_ch & 0x0Fu, g_trk.active_note[ct]); g_trk.active_note[ct] = 0xFFu;
        }
    }
    if (tr->env_ad > 0u) g_trk.env_val[t_idx] = 127u << 8;
    if (tr->type == TRK_TYPE_CVMOD) {
        if (g_trk.active_note[t_idx] == 0xFFu) {
            send_note_on_vel(tr->midi_ch, 48u, 100u);
            g_trk.active_note[t_idx] = 48u;
        }
        g_trk.gate_samples_left[t_idx] = 0x7FFFFFFFu;
        uint32_t base = 8192u + (uint32_t)st->cc_mod * 2048u;
        if (st->accent == 2u) base += 2048u;
        else if (st->accent == 1u && base >= 1024u) base -= 1024u;
        if (tr->env_ad > 0u) base += (uint32_t)tr->env_ad * 1200u;
        if (base > 16383u) base = 16383u;
        uint8_t pol = g_trk.cv_pol[t_idx] % 3u;
        if (pol == 1u) base = 8192u + (base >> 1);
        else if (pol == 2u) base = 16383u - base;
        g_trk.cv_target[t_idx] = (uint16_t)base;
        if (g_trk.cv_slew[t_idx] == 0u) {
            g_trk.cv_cur[t_idx] = (uint16_t)base;
            int d = (int)base - (int)g_trk.cv_last_tx[t_idx];
            if (g_trk.cv_last_tx[t_idx] == 0xFFFFu || d >= 16 || d <= -16 || base == 0u || base == 8192u || base == 16383u) {
                g_trk.cv_last_tx[t_idx] = (uint16_t)base;
                send_pitch_bend(tr->midi_ch, (uint16_t)base); if (g_trk.aftertouch_out[t_idx]) send_aftertouch(tr->midi_ch, (uint8_t)(base >> 7));
            }
        }
        return;
    }
    if (tr->type == TRK_TYPE_TRIG) {
        send_note_on_vel(ch, tr->clk_note & 0x7Fu, out_vel);
    } else {
        uint8_t want_glide = st->glide ? 127u : 0u;
        if (g_trk.glide_state[t_idx] != want_glide) {
            send_cc(ch, 65u, want_glide);
            g_trk.glide_state[t_idx] = want_glide;
        }
        static uint8_t rr_idx[TRK_MAX_TRACKS]; uint8_t rrv = tr->rr_voices ? (uint8_t)(tr->rr_voices + 1u) : 1u;
        if (st->glide) {
            uint8_t prev_note = g_trk.active_note[t_idx];
            send_note_on_vel(ch, out_note, out_vel);
            if (prev_note != 0xFFu && prev_note != out_note) send_note_off(ch, prev_note);
        } else {
            if (g_trk.active_note[t_idx] != 0xFFu) {
                send_note_off(ch, g_trk.active_note[t_idx]);
                for (uint8_t ci = 0u; ci < 3u; ci++) if (g_trk.active_chord[t_idx][ci]) { send_note_off(ch, g_trk.active_chord[t_idx][ci]); g_trk.active_chord[t_idx][ci] = 0u; }
            }
            send_note_on_vel(ch, out_note, out_vel);
            if (tr->chord_mode > 0u) {
                static const uint8_t CIV[5][3] = {{0,0,0},{4,7,0},{4,7,10},{5,7,0},{7,12,0}};
                for (uint8_t ci = 0u; ci < 3u; ci++) if (CIV[tr->chord_mode % 5u][ci]) {
                    uint8_t cn = trk_snap_to_scale((uint8_t)(out_note + CIV[tr->chord_mode % 5u][ci]), tr->root_note, tr->scale);
                    send_note_on_vel((uint8_t)((ch + (rrv > 1u ? (rr_idx[t_idx]++ % rrv) : 0u)) & 0x0Fu), cn, out_vel); g_trk.active_chord[t_idx][ci] = cn;
                }
            }
        }
        g_trk.active_note[t_idx] = out_note;
        static const uint8_t GP[4] = {50u, 25u, 75u, 100u}; uint32_t g_pct = GP[st->gate_q & 3u];
        uint32_t t_len = (tr->length >= 1u && tr->length <= TRK_MAX_STEPS) ? tr->length : 16u;
        trk_step_t *nxt = &tr->steps[(step_idx + 1u) % t_len];
        int next_is_tie = (!nxt->active && nxt->tie);
        g_trk.gate_samples_left[t_idx] = next_is_tie ? 0xFFFFFFFFu : (st->glide ? (step_samples + 64u) : ((step_samples * g_pct) / 100u));
    }

    if (!is_ratchet && st->ratchet > 1u && st->ratchet <= 4u) {
        g_trk.ratchet_rem[t_idx] = (uint8_t)(st->ratchet - 1u);
        g_trk.ratchet_interval[t_idx] = step_samples / st->ratchet;
        g_trk.ratchet_acc[t_idx] = 0;
        if (tr->type == TRK_TYPE_NOTE) g_trk.gate_samples_left[t_idx] = g_trk.ratchet_interval[t_idx] / 2u;
    }
}

void trk_tick(uint32_t samples, uint32_t sample_rate)
{
    uint32_t t;
    trk_song_file_t *s = cur_song();
    trk_pattern_t *pat = cur_pattern();

    for (t = 0; t < s->active_tracks && t < TRK_MAX_TRACKS; t++) {
        if (pat->tracks[t].type == TRK_TYPE_CVMOD && g_trk.cv_slew[t] > 0u) {
            uint8_t sw = g_trk.cv_slew[t] & 3u;
            int div = (sw == 1u) ? 2 : (sw == 2u ? 5 : 12);
            int cur = (int)g_trk.cv_cur[t], tgt = (int)g_trk.cv_target[t];
            if (cur != tgt) {
                int step = (tgt - cur) / div;
                if (step == 0) step = (tgt > cur) ? 1 : -1;
                cur += step; g_trk.cv_cur[t] = (uint16_t)cur;
                int d = cur - (int)g_trk.cv_last_tx[t];
                if (g_trk.cv_last_tx[t] == 0xFFFFu || d >= 16 || d <= -16 || cur == tgt) {
                    g_trk.cv_last_tx[t] = (uint16_t)cur;
                    send_pitch_bend(pat->tracks[t].midi_ch, (uint16_t)cur);
                }
            }
        }
        if (pat->tracks[t].env_ad > 0u && g_trk.env_val[t] > 0u) {
            static const uint16_t DEC[4] = {0u, 900u, 320u, 110u};
            uint16_t step_d = DEC[pat->tracks[t].env_ad & 3u];
            g_trk.env_val[t] = (g_trk.env_val[t] > step_d) ? (uint16_t)(g_trk.env_val[t] - step_d) : 0u;
            uint8_t cc_v = (uint8_t)(g_trk.env_val[t] >> 8);
            if (cc_v != g_trk.env_last_cc[t]) { g_trk.env_last_cc[t] = cc_v; send_cc(pat->tracks[t].midi_ch & 0x0Fu, 74u, cc_v); if (g_trk.aftertouch_out[t]) send_aftertouch(pat->tracks[t].midi_ch, cc_v); }
        }
        if (g_trk.active_note[t] != 0xFFu && g_trk.gate_samples_left[t] > 0) {
            if (g_trk.gate_samples_left[t] <= samples) {
                send_note_off(pat->tracks[t].midi_ch & 0x0Fu, g_trk.active_note[t]);
                for (uint8_t ci = 0u; ci < 3u; ci++) if (g_trk.active_chord[t][ci]) { send_note_off(pat->tracks[t].midi_ch & 0x0Fu, g_trk.active_chord[t][ci]); g_trk.active_chord[t][ci] = 0u; }
                g_trk.active_note[t] = 0xFFu;
                g_trk.gate_samples_left[t] = 0;
            } else {
                g_trk.gate_samples_left[t] -= samples;
            }
        }
    }
    if (!g_trk.playing) return;

    uint32_t bpm = s->bpm >= 40u ? s->bpm : 120u;
    uint32_t base_16th = (sample_rate * 15u) / bpm;

    for (t = 0; t < s->active_tracks && t < TRK_MAX_TRACKS; t++) {
        trk_track_t *tr = &pat->tracks[t];
        uint32_t div = tr->clk_div ? tr->clk_div : 1u;
        uint32_t len = (tr->length >= 1u && tr->length <= TRK_MAX_STEPS) ? tr->length : 16u;
        uint32_t straight_len = (div > 128u) ? (base_16th / (div - 128u)) : (base_16th * div);
        if (straight_len < 32u) straight_len = 32u;
        static const uint8_t TGRV[5] = {0u, 50u, 58u, 66u, 72u}; uint8_t eff_sw = (tr->trk_groove > 0u && tr->trk_groove < 5u) ? TGRV[tr->trk_groove] : s->swing; int32_t sw_offset = ((int32_t)((int)eff_sw - 50) * (int32_t)straight_len) / 50;
        if (s->humanize > 0u) {
            int32_t jit = ((int32_t)(trk_rand100() % 21u) - 10) * (int32_t)s->humanize * (int32_t)(straight_len / 200u);
            sw_offset += jit / 100;
        }
        uint16_t cur_s = g_trk.cur_step[t], next_s = 0u; int wrapped = 0;
        if (cur_s == 0xFFFFu) { next_s = (tr->play_dir == TRK_DIR_REV) ? (uint16_t)(len - 1u) : 0u; g_trk.ping_dir[t] = 1; }
        else if (tr->play_dir == TRK_DIR_REV) { next_s = (cur_s == 0u) ? (uint16_t)(len - 1u) : (uint16_t)(cur_s - 1u); wrapped = (cur_s == 0u); }
        else if (tr->play_dir == TRK_DIR_PING && len > 1u) {
            int32_t d = g_trk.ping_dir[t] < 0 ? -1 : 1, cand = (int32_t)cur_s + d;
            if (cand >= (int32_t)len) { g_trk.ping_dir[t] = -1; next_s = (uint16_t)(len - 2u); }
            else if (cand < 0) { g_trk.ping_dir[t] = 1; next_s = 1u; wrapped = 1; }
            else next_s = (uint16_t)cand;
        } else if (tr->play_dir == TRK_DIR_RND) { next_s = (uint16_t)(trk_rand100() % len); wrapped = (next_s == 0u); }
        else { next_s = (uint16_t)((cur_s + 1u) % len); wrapped = (next_s == 0u); }
        int32_t clk_off_smp = ((int32_t)s->clk_offset_ms * (int32_t)sample_rate) / 1000;
        uint32_t cur_step_len = (uint32_t)((int32_t)straight_len + ((g_trk.cur_step[t] & 1u) ? -sw_offset : sw_offset) + (g_trk.cur_step[t] == 0xFFFFu ? clk_off_smp : 0));
        if (cur_step_len < 32u) cur_step_len = 32u;

        if (g_trk.delay_samples[t] > 0) {
            if (g_trk.delay_samples[t] <= samples) {
                g_trk.delay_samples[t] = 0;
                trigger_track_step((uint8_t)t, tr, g_trk.cur_step[t], g_trk.delay_step_len[t], 0);
            } else {
                g_trk.delay_samples[t] -= samples;
            }
        }
        if (g_trk.ratchet_rem[t] > 0) {
            g_trk.ratchet_acc[t] += samples;
            if (g_trk.ratchet_acc[t] >= g_trk.ratchet_interval[t]) {
                g_trk.ratchet_acc[t] -= g_trk.ratchet_interval[t];
                g_trk.ratchet_rem[t]--;
                trigger_track_step((uint8_t)t, tr, g_trk.cur_step[t], g_trk.ratchet_interval[t], 1);
            }
        }
        g_trk.step_sample_acc[t] += samples;
        if (tr->arp_xy > 0u && g_trk.active_note[t] != 0xFFu && tr->type == TRK_TYPE_NOTE && g_trk.cur_step[t] != 0xFFFFu) {
            static const uint8_t ARP_IV[8][3] = {{0,0,0},{0,3,7},{0,4,7},{0,3,10},{0,4,11},{0,5,7},{0,7,12},{0,12,0}};
            uint32_t phase = ((g_trk.step_sample_acc[t] * 25u) / (sample_rate ? sample_rate : 44100u)) % 3u;
            uint8_t base = tr->steps[g_trk.cur_step[t]].note & 0x7Fu;
            uint8_t anote = (uint8_t)((base + ARP_IV[tr->arp_xy & 7u][phase]) & 0x7Fu);
            if (anote != g_trk.active_note[t]) {
                send_note_off(tr->midi_ch & 0x0Fu, g_trk.active_note[t]);
                send_note_on_vel(tr->midi_ch & 0x0Fu, anote, 100u);
                g_trk.active_note[t] = anote;
            }
        }
        if (tr->cv_curve > 0u && g_trk.active_note[t] != 0xFFu && cur_step_len > 0u && g_trk.cur_step[t] != 0xFFFFu) {
            uint32_t pos = g_trk.step_sample_acc[t] < cur_step_len ? g_trk.step_sample_acc[t] : cur_step_len;
            uint32_t norm = (pos * 1024u) / cur_step_len;
            uint32_t shaped = norm;
            if (tr->cv_curve == 2u) { uint32_t inv = 1024u - norm; shaped = (inv * inv) >> 10; }
            else if (tr->cv_curve == 3u) { uint32_t inv = 1024u - norm; shaped = 1024u - ((inv * inv) >> 10); }
            uint16_t v14 = (uint16_t)((shaped * 16383u) >> 10);
            if (v14 != g_trk.cv_last_tx[t]) { g_trk.cv_last_tx[t] = v14; send_pitch_bend(tr->midi_ch & 0x0Fu, v14); if (g_trk.aftertouch_out[t]) send_aftertouch(tr->midi_ch, (uint8_t)(v14 >> 7)); }
        }
        if (g_trk.cur_step[t] == 0xFFFFu || g_trk.step_sample_acc[t] >= cur_step_len) {
            if (g_trk.cur_step[t] == 0xFFFFu) {
                g_trk.step_sample_acc[t] = 0;
                g_trk.cur_step[t] = next_s;
            } else {
                g_trk.step_sample_acc[t] -= cur_step_len;
                if (wrapped) {
                    g_trk.loop_cnt[t]++;
                    if (tr->turing_lock < 100u && tr->type == TRK_TYPE_NOTE) {
                        uint8_t mut_chance = (uint8_t)(100u - tr->turing_lock);
                        for (uint32_t si = 0; si < len; si++) {
                            if (tr->steps[si].active && trk_rand100() < mut_chance) {
                                int32_t nn = (int32_t)tr->steps[si].note;
                                if (g_trk.turing_scale_step && tr->scale > 0u) {
                                    int dir = (trk_rand100() & 1u) ? 1 : -1;
                                    uint8_t degs = (uint8_t)((trk_rand100() % 2u) + 1u);
                                    for (uint8_t d = 0u; d < degs; d++) {
                                        uint8_t prev = (uint8_t)nn;
                                        for (int tries = 0; tries < 12; tries++) {
                                            nn += dir;
                                            if (nn < 24) { nn = 24; break; }
                                            if (nn > 108) { nn = 108; break; }
                                            uint8_t sn = trk_snap_to_scale((uint8_t)nn, tr->root_note, tr->scale);
                                            if (sn != prev) { nn = (int32_t)sn; break; }
                                        }
                                    }
                                    tr->steps[si].note = (uint8_t)nn;
                                } else {
                                    int32_t delta = (int32_t)(trk_rand100() % 15u) - 7;
                                    nn += delta;
                                    if (nn < 24) nn = 24;
                                    if (nn > 108) nn = 108;
                                    tr->steps[si].note = trk_snap_to_scale((uint8_t)nn, tr->root_note, tr->scale);
                                }
                            }
                        }
                    }
                }
                g_trk.cur_step[t] = next_s;
                if (t == 0u && wrapped && g_trk.morph_target_scene >= 1u && g_trk.morph_target_scene <= 8u) {
                    uint16_t tgt_mask = s->mute_scenes[g_trk.morph_target_scene - 1u];
                    uint8_t changed = 0u;
                    for (uint32_t k = 0u; k < TRK_MAX_TRACKS && changed < 2u; k++) {
                        uint8_t want_m = (uint8_t)((tgt_mask >> k) & 1u);
                        if (pat->tracks[k].mute != want_m) {
                            pat->tracks[k].mute = want_m;
                            changed++;
                        }
                    }
                    uint8_t rem = 0u;
                    for (uint32_t k = 0u; k < TRK_MAX_TRACKS; k++) {
                        if (pat->tracks[k].mute != (uint8_t)((tgt_mask >> k) & 1u)) rem++;
                    }
                    if (rem == 0u) g_trk.morph_target_scene = 0u;
                }
                if (t == 0u) {
                    uint8_t blen = (s->chain_len > 0u) ? g_trk.chain_block_len[g_trk.chain_pos % TRK_CHAIN_MAX] : 0u;
                    g_trk.chain_step_cnt++;
                    int blk_done = (blen > 0u) ? (g_trk.chain_step_cnt >= blen) : (g_trk.cur_step[0] == 0u);
                    if (g_trk.cur_step[0] == 0u && g_trk.queued_pattern != 0xFFu) {
                        g_trk.sel_pattern = g_trk.queued_pattern % TRK_PATTERNS_MAX; g_trk.queued_pattern = 0xFFu; g_trk.chain_step_cnt = 0u;
                        trk_emit_pattern_pc(); pat = cur_pattern(); tr = &pat->tracks[t];
                    } else if (s->chain_len > 0u && blk_done) {
                        g_trk.chain_step_cnt = 0u; g_trk.chain_rep_cnt++;
                        if (g_trk.chain_rep_cnt >= (s->chain[g_trk.chain_pos].repeats & 0x0Fu)) {
                            g_trk.chain_rep_cnt = 0u;
                            if (g_trk.chain_pos + 1u >= s->chain_len) {
                                #if defined(__PI32V2__)
                                trk_song_file_t *other = &g_trk.slot_a;
#else
                                trk_song_file_t *other = g_trk.active_slot ? &g_trk.slot_a : &g_trk.slot_b;
#endif
                                if (other->chain_len > 0u) { g_trk.active_slot ^= 1u; s = other; }
                                g_trk.chain_pos = 0u;
                            } else { g_trk.chain_pos++; }
                            g_trk.sel_pattern = s->chain[g_trk.chain_pos].pattern_idx % TRK_PATTERNS_MAX;
                            uint8_t msc = (s->chain[g_trk.chain_pos].repeats >> 4) & 0x0Fu;
                            if (msc >= 1u && msc <= 8u) { uint16_t mask = s->mute_scenes[msc - 1u]; for (uint32_t k = 0; k < TRK_MAX_TRACKS; k++) pat->tracks[k].mute = (uint8_t)((mask >> k) & 1u); }
                            for (uint32_t k = 0; k < TRK_MAX_TRACKS; k++) g_trk.cur_step[k] = 0u;
                            trk_emit_pattern_pc(); pat = cur_pattern(); tr = &pat->tracks[t];
                        }
                    }
                }
            }
            if (t == 0u && g_trk.cur_step[0] == 0u && g_trk.queued_pattern != 0xFFu) {
                g_trk.sel_pattern = g_trk.queued_pattern % TRK_PATTERNS_MAX;
                g_trk.queued_pattern = 0xFFu;
                trk_emit_pattern_pc();
                pat = cur_pattern();
                tr = &pat->tracks[t];
            }
            trk_step_t *dst = &tr->steps[g_trk.cur_step[t]];
            if (dst->active && dst->delay > 0u && dst->delay <= 5u && tr->type != TRK_TYPE_CLK) {
                g_trk.delay_samples[t] = (cur_step_len * dst->delay) / 6u;
                g_trk.delay_step_len[t] = straight_len;
            } else {
                g_trk.delay_samples[t] = 0;
                trigger_track_step((uint8_t)t, tr, g_trk.cur_step[t], straight_len, 0);
            }
        }
    }
}
void trk_midi_rx_realtime(uint8_t status, uint32_t now_ms)
{
    trk_song_file_t *s = cur_song();
    if (status == 0xFAu) {
        g_trk.ext_clk_active = 1u;
        g_trk.ext_clk_last_ms = now_ms;
        g_trk.ext_clk_pulses = 0u;
        g_trk.ext_clk_prev_pulse_ms = 0u;
        if (!g_trk.playing) trk_play();
    } else if (status == 0xFCu) {
        if (g_trk.ext_clk_active && g_trk.playing) trk_stop(now_ms);
        g_trk.ext_clk_active = 0u;
    } else if (status == 0xF8u) {
        g_trk.ext_clk_active = 1u;
        g_trk.ext_clk_last_ms = now_ms;
        if (g_trk.ext_clk_prev_pulse_ms != 0u && now_ms > g_trk.ext_clk_prev_pulse_ms) {
            uint32_t dt = now_ms - g_trk.ext_clk_prev_pulse_ms;
            if (dt >= 5u && dt <= 100u) {
                uint32_t est_bpm = 2500u / dt;
                if (est_bpm < 40u) est_bpm = 40u;
                if (est_bpm > 240u) est_bpm = 240u;
                s->bpm = (uint16_t)est_bpm;
            }
        }
        g_trk.ext_clk_prev_pulse_ms = now_ms;
        g_trk.ext_clk_pulses++;
    }
}

void trk_set_active_tracks(uint8_t count)
{
    trk_song_file_t *s = cur_song();
    if (count < 1u) count = 1u;
    if (count > TRK_MAX_TRACKS) count = TRK_MAX_TRACKS;
    s->active_tracks = count;
    if (g_trk.sel_track >= count) g_trk.sel_track = (uint8_t)(count - 1u);
}

void trk_switch_slot(uint8_t slot_idx)
{
    uint8_t next = slot_idx ? 1u : 0u;
    if (g_trk.active_slot != next) { trk_midi_panic(); g_trk.active_slot = next; trk_emit_pattern_pc(); }
}

#if defined(__PI32V2__)
static trk_pattern_t trk_pat_clip __attribute__((section(".pool")));
#else
static trk_pattern_t trk_pat_clip;
#endif
static uint8_t trk_pat_clip_ok;
void trk_copy_pattern(void) { trk_pat_clip = *cur_pattern(); trk_pat_clip_ok = 1u; }
void trk_paste_pattern(void) { if (trk_pat_clip_ok) *cur_pattern() = trk_pat_clip; }
void trk_queue_pattern(uint8_t p) { g_trk.queued_pattern = (uint8_t)(p % TRK_PATTERNS_MAX); }
void trk_copy_track(void) { g_trk.clip_track = *cur_track(); g_trk.has_clip_track = 1u; }
void trk_paste_track(void) { if (!g_trk.has_clip_track) return; trk_save_undo(); *cur_track() = g_trk.clip_track; }
#if defined(__PI32V2__)
void trk_save_undo(void) { g_trk.undo_buf = *cur_pattern(); g_trk.has_undo = 1u; }
void trk_tool_undo(void) { if (!g_trk.has_undo) return; *cur_pattern() = g_trk.undo_buf; g_trk.has_undo = 0u; }
#else
void trk_save_undo(void) { g_trk.undo_buf = *cur_song(); g_trk.has_undo = 1u; }
void trk_tool_undo(void) { if (!g_trk.has_undo) return; *cur_song() = g_trk.undo_buf; g_trk.has_undo = 0u; }
#endif

uint8_t trk_snap_to_scale(uint8_t note, uint8_t root, uint8_t scale)
{
    static const uint16_t MASKS[TRK_SCALE_COUNT] = {0x0FFFu, 0x0AB5u, 0x05ADu, 0x0295u, 0x06ADu, 0x06B5u, 0x05ABu};
    if (scale >= TRK_SCALE_COUNT || scale == TRK_SCALE_CHROMATIC) return note > 127u ? 127u : note;
    uint16_t m = MASKS[scale];
    int32_t n = note > 127u ? 127 : note;
    uint32_t guard = 12u;
    while (guard-- && n > 0 && !((m >> ((uint32_t)(n - (root % 12u) + 120) % 12u)) & 1u)) n--;
    return (uint8_t)n;
}

int trk_input_key(uint8_t key_idx, uint8_t is_down)
{
    trk_track_t *tr = cur_track();
    uint8_t raw_note = (uint8_t)(48 + g_trk.octave * 12 + (key_idx % 16u));
    uint8_t note = trk_snap_to_scale(raw_note, tr->root_note, tr->scale);
    uint8_t ch = tr->midi_ch & 0x0Fu;
    if (is_down) {
        trk_save_undo();
        uint8_t st_idx = g_trk.sel_step % TRK_MAX_STEPS;
        if (tr->steps[st_idx].active && tr->steps[st_idx].note == note) {
            tr->steps[st_idx].active = 0u;
            tr->steps[st_idx].tie = 0u;
            return 0;
        }
        tr->steps[st_idx].note = note;
        tr->steps[st_idx].active = 1u;
        tr->steps[st_idx].tie = 0u;
        if (g_trk.note_preview) {
            if (g_trk.active_note[g_trk.sel_track] != 0xFFu) send_note_off(ch, g_trk.active_note[g_trk.sel_track]);
            send_note_on(ch, note);
            g_trk.active_note[g_trk.sel_track] = note;
            g_trk.gate_samples_left[g_trk.sel_track] = 6615u;
        }
        return 1;
    } else if (tr->type == TRK_TYPE_NOTE) {
        send_note_off(ch, note);
    }
    return 0;
}

void trk_enter_tie(void)
{
    trk_track_t *tr = cur_track();
    uint8_t st_idx = g_trk.sel_step % TRK_MAX_STEPS;
    trk_save_undo();
    tr->steps[st_idx].active = 0u;
    tr->steps[st_idx].tie = 1u;
    tr->steps[st_idx].note = 0u;
}

void trk_tool_velocity(uint8_t step, uint8_t vel) {
    uint8_t ti = g_trk.sel_track % TRK_MAX_TRACKS, si = step % TRK_MAX_STEPS;
    g_trk.step_vel[ti][si] = (vel > 127u) ? 127u : vel;
}

void trk_tool_macro(uint8_t val) {
    if (val > 127u) val = 127u;
    g_trk.macro_val = val;
    trk_song_file_t *s = cur_song();
    trk_pattern_t *pat = cur_pattern();
    uint8_t cc74 = val;
    uint8_t cc71 = (uint8_t)(20u + ((uint32_t)val * 82u) / 127u);
    uint8_t cc73 = (uint8_t)(64u - ((uint32_t)val * 64u) / 127u);
    uint8_t cc72 = (uint8_t)(15u + ((uint32_t)val * 101u) / 127u);
    for (uint8_t t = 0u; t < s->active_tracks && t < TRK_MAX_TRACKS; t++) {
        uint8_t ch = pat->tracks[t].midi_ch & 0x0Fu;
        send_cc(ch, 74u, cc74);
        send_cc(ch, 71u, cc71);
        send_cc(ch, 73u, cc73);
        send_cc(ch, 72u, cc72);
    }
}

void trk_scene_morph_start(uint8_t scene_idx) {
    g_trk.morph_target_scene = (uint8_t)((scene_idx & 7u) + 1u);
}

void trk_scene_randomize(void) {
    trk_song_file_t *s = cur_song();
    trk_pattern_t *pat = cur_pattern();
    uint8_t lim = s->active_tracks ? s->active_tracks : 16u;
    if (lim > TRK_MAX_TRACKS) lim = TRK_MAX_TRACKS;
    uint8_t unmuted = 0u;
    for (uint8_t t = 0u; t < lim; t++) {
        uint8_t m = (trk_rand100() < 45u) ? 1u : 0u;
        pat->tracks[t].mute = m;
        if (!m) unmuted++;
    }
    if (lim >= 2u && pat->tracks[0].mute && pat->tracks[1].mute) {
        pat->tracks[trk_rand100() & 1u].mute = 0u;
        unmuted++;
    }
    for (uint8_t t = 0u; unmuted < 3u && t < lim; t++) {
        if (pat->tracks[t].mute) { pat->tracks[t].mute = 0u; unmuted++; }
    }
}

void trk_tool_logic(uint8_t op, uint8_t src_a, uint8_t src_b) {
    uint8_t ti = g_trk.sel_track % TRK_MAX_TRACKS;
    g_trk.logic_op[ti] = (uint8_t)(op % 5u);
    g_trk.logic_src[ti] = (uint8_t)((src_a & 0x0Fu) | ((src_b & 0x0Fu) << 4));
}

void trk_tool_transpose(int8_t semitones)
{
    trk_track_t *tr = cur_track();
    trk_save_undo();
    for (uint32_t i = 0; i < tr->length && i < TRK_MAX_STEPS; i++) {
        if (tr->steps[i].active) {
            int32_t n = (int32_t)tr->steps[i].note + semitones;
            if (n < 0) n = 0;
            if (n > 127) n = 127;
            tr->steps[i].note = trk_snap_to_scale((uint8_t)n, tr->root_note, tr->scale);
        }
    }
}

void trk_tool_rotate(int8_t dir)
{
    trk_track_t *tr = cur_track();
    uint8_t len = tr->length ? tr->length : 16u;
    trk_save_undo();
    if (dir > 0) {
        trk_step_t last = tr->steps[len - 1u];
        trk_memmove(&tr->steps[1], &tr->steps[0], (len - 1u) * sizeof(trk_step_t));
        tr->steps[0] = last;
    } else if (dir < 0) {
        trk_step_t first = tr->steps[0];
        trk_memmove(&tr->steps[0], &tr->steps[1], (len - 1u) * sizeof(trk_step_t));
        tr->steps[len - 1u] = first;
    }
}

void trk_tool_euclidean(uint8_t pulses, uint8_t steps, uint8_t note)
{
    trk_track_t *tr = cur_track();
    if (steps < 1u) steps = 1u;
    if (steps > TRK_MAX_STEPS) steps = TRK_MAX_STEPS;
    if (pulses > steps) pulses = steps;
    trk_save_undo();
    tr->length = steps;
    uint32_t bucket = 0;
    for (uint32_t i = 0; i < steps; i++) {
        bucket += pulses;
        if (bucket >= steps) {
            bucket -= steps;
            tr->steps[i].active = 1u;
            tr->steps[i].note = trk_snap_to_scale(note, tr->root_note, tr->scale);
        } else tr->steps[i].active = 0u;
    }
}

void trk_tool_fill(uint8_t repeat_div, uint8_t note)
{
    trk_track_t *tr = cur_track();
    uint8_t div = repeat_div ? repeat_div : 2u;
    uint8_t start = g_trk.sel_step < tr->length ? g_trk.sel_step : 0u;
    uint8_t use_note = tr->steps[start].active ? tr->steps[start].note : note;
    trk_save_undo();
    for (uint32_t i = start; i < tr->length && i < TRK_MAX_STEPS; i++) {
        if (((i - start) % div) == 0u) {
            tr->steps[i].active = 1u;
            tr->steps[i].note = trk_snap_to_scale(use_note, tr->root_note, tr->scale);
        }
    }
}

void trk_tool_probability(uint8_t step_idx, uint8_t prob_pct, int apply_all)
{
    trk_track_t *tr = cur_track();
    uint8_t p2 = (prob_pct > 100u ? 100u : prob_pct) / 2u;
    trk_save_undo();
    if (apply_all) {
        for (uint32_t i = 0; i < tr->length && i < TRK_MAX_STEPS; i++) tr->steps[i].prob_2pct = p2;
    } else if (step_idx < TRK_MAX_STEPS) tr->steps[step_idx].prob_2pct = p2;
}

void trk_tool_ratchet(uint8_t step_idx, uint8_t count)
{
    trk_track_t *tr = cur_track();
    if (step_idx >= TRK_MAX_STEPS) return;
    trk_save_undo();
    tr->steps[step_idx].ratchet = (count < 1u) ? 1u : (count > 4u ? 4u : count);
}

void trk_tool_swing(uint8_t swing_pct)
{
    trk_song_file_t *s = cur_song();
    trk_save_undo();
    s->swing = (swing_pct < 50u) ? 50u : (swing_pct > 75u ? 75u : swing_pct);
}

void trk_tool_reverse(void)
{
    trk_track_t *tr = cur_track();
    uint8_t len = tr->length ? tr->length : 16u;
    trk_save_undo();
    for (uint32_t i = 0; i < len / 2u; i++) {
        trk_step_t tmp = tr->steps[i];
        tr->steps[i] = tr->steps[len - 1u - i];
        tr->steps[len - 1u - i] = tmp;
    }
}

void trk_tool_invert(void)
{
    trk_track_t *tr = cur_track();
    uint8_t len = tr->length ? tr->length : 16u;
    int32_t pivot = -1;
    trk_save_undo();
    for (uint32_t i = 0; i < len; i++) {
        if (tr->steps[i].active) {
            if (pivot < 0) pivot = tr->steps[i].note;
            int32_t inv = 2 * pivot - (int32_t)tr->steps[i].note;
            if (inv < 0) inv = 0;
            if (inv > 127) inv = 127;
            tr->steps[i].note = trk_snap_to_scale((uint8_t)inv, tr->root_note, tr->scale);
        }
    }
}

void trk_tool_glide(uint8_t step_idx, uint8_t enable)
{
    trk_track_t *tr = cur_track();
    if (step_idx >= TRK_MAX_STEPS) return;
    trk_save_undo();
    tr->steps[step_idx].glide = enable ? 1u : 0u;
}

int trk_validate_header(const void *buf, size_t len)
{
    const uint8_t *p = (const uint8_t *)buf;
#if defined(__PI32V2__)
    if (!p || len < sizeof(trk_song_file_t)) return 0;
#else
    if (!p || len < offsetof(trk_song_file_t, patterns) + sizeof(trk_pattern_t) * 2u) return 0;
#endif
    return p[0] == TRK_MAGIC_0 && p[1] == TRK_MAGIC_1 && p[2] == TRK_MAGIC_2 && p[3] == TRK_MAGIC_3;
}

int trk_next_version_name(const char *cur_name, char out_name[9])
{
    if (!cur_name || trk_strlen(cur_name) < 6) return 0;
    memcpy(out_name, cur_name, 6);
    out_name[6] = '\0';
    int num = (cur_name[3] - '0') * 100 + (cur_name[4] - '0') * 10 + (cur_name[5] - '0');
    if (num < 1 || num >= 999) {
        if (out_name[2] < 'Z') { out_name[2]++; out_name[3] = '0'; out_name[4] = '0'; out_name[5] = '1'; return 1; }
        return 0;
    }
    num++;
    out_name[3] = (char)('0' + (num / 100) % 10);
    out_name[4] = (char)('0' + (num / 10) % 10);
    out_name[5] = (char)('0' + (num % 10));
    return 1;
}

int trk_next_song_name(const char *cur_name, char out_name[9])
{
    char b[3] = {'A', 'A', 'A'};
    if (cur_name && trk_strlen(cur_name) >= 3) {
        for (int i = 0; i < 3; i++) {
            char c = cur_name[i];
            if (c >= 'a' && c <= 'z') c = (char)(c - 32);
            b[i] = (c >= 'A' && c <= 'Z') ? c : 'A';
        }
    }
    for (int i = 2; i >= 0; i--) {
        if (b[i] < 'Z') { b[i]++; break; }
        b[i] = 'A';
    }
    out_name[0]=b[0]; out_name[1]=b[1]; out_name[2]=b[2];
    out_name[3]='0'; out_name[4]='0'; out_name[5]='1';
    out_name[6]=0; out_name[7]=0; out_name[8]=0;
    return 1;
}

#define TRK_HDR_BYTES (offsetof(trk_song_file_t, chain) + sizeof(((trk_song_file_t *)0)->chain))
size_t trk_serialize_song(uint8_t *dst, size_t max_len) {
    trk_song_file_t *s = cur_song();
    size_t raw_len = TRK_HDR_BYTES + (size_t)TRK_PATTERNS_MAX * sizeof(trk_pattern_t), out = 8u;
    if (!dst || max_len < 16u) return 0u;
    s->magic[0] = TRK_MAGIC_0; s->magic[1] = TRK_MAGIC_1; s->magic[2] = TRK_MAGIC_2; s->magic[3] = TRK_MAGIC_3;
    dst[0] = 'T'; dst[1] = 'R'; dst[2] = 'K'; dst[3] = '4';
    dst[4] = (uint8_t)raw_len; dst[5] = (uint8_t)(raw_len >> 8); dst[6] = (uint8_t)(raw_len >> 16); dst[7] = (uint8_t)(raw_len >> 24);
    size_t h_out = trk_rle_pack_raw((const uint8_t *)s, TRK_HDR_BYTES, dst + out, max_len - out);
    if (!h_out) return 0u;
    out += h_out;
    for (uint8_t p = 0u; p < TRK_PATTERNS_MAX; p++) {
        size_t p_out = trk_rle_pack_raw((const uint8_t *)trk_pat(s, p), sizeof(trk_pattern_t), dst + out, max_len - out);
        if (!p_out) return 0u;
        out += p_out;
    }
    return out;
}
int trk_deserialize_song(const uint8_t *src, size_t len) {
    trk_song_file_t *dst = cur_song();
    if (!src || len < 16u) return 0;
    if (src[0] == 'T' && src[1] == 'R' && src[2] == 'K' && (src[3] == '3' || src[3] == '4')) {
        uint32_t orig = (uint32_t)src[4] | ((uint32_t)src[5] << 8) | ((uint32_t)src[6] << 16) | ((uint32_t)src[7] << 24);
        size_t max_orig = TRK_HDR_BYTES + (size_t)TRK_PATTERNS_MAX * sizeof(trk_pattern_t);
        if (orig < 64u || orig > max_orig) return 0;
        trk_midi_panic(); init_song_defaults(dst, "AAA001");
        size_t sp = 8u, dp = 0u, pat_off = 0u;
        size_t hdr_bytes = (src[3] == '3') ? (TRK_HDR_BYTES - (48u + 32u * sizeof(trk_chain_step_t))) : TRK_HDR_BYTES;
        uint8_t *hdr_out = (uint8_t *)dst, cur_p = 0u;
        static trk_pattern_t tmp_pat;
        while (sp < len && dp < orig) {
            uint8_t tag = src[sp++], mode = 0u, fill_b = 0u, lit4[4] = {0};
            size_t run = 0u;
            if ((tag & 0xC0u) == 0xC0u) { run = ((size_t)(tag & 0x3Fu) + 1u) * 4u; if (sp + 4u > len) return 0; memcpy(lit4, src + sp, 4u); sp += 4u; mode = 2u; }
            else if (tag & 0x80u) { run = (size_t)(tag & 0x3Fu) + 1u; if (sp >= len) return 0; fill_b = src[sp++]; mode = 1u; }
            else { run = (size_t)(tag & 0x7Fu) + 1u; if (sp + run > len) return 0; }
            if (dp + run > orig) run = orig - dp;
            for (size_t b = 0u; b < run; b++) {
                uint8_t val = (mode == 2u) ? lit4[b & 3u] : (mode == 1u ? fill_b : src[sp + b]);
                if (dp < hdr_bytes) {
                    if (src[3] == '3') {
                        size_t off_pc = offsetof(trk_song_file_t, prog_change), off_ms = offsetof(trk_song_file_t, mute_scenes), off_ch = offsetof(trk_song_file_t, chain);
                        if (dp < off_pc + 16u) hdr_out[dp] = val;
                        else if (dp < off_pc + 33u) hdr_out[off_ms + (dp - (off_pc + 16u))] = val;
                        else hdr_out[off_ch + (dp - (off_pc + 33u))] = val;
                    } else hdr_out[dp] = val;
                } else if (cur_p < TRK_PATTERNS_MAX) {
                    ((uint8_t *)&tmp_pat)[pat_off++] = val;
                    if (pat_off == sizeof(trk_pattern_t)) { *trk_pat(dst, cur_p++) = tmp_pat; pat_off = 0u; }
                }
                dp++;
            }
            if (mode == 0u) sp += run;
        }
        dst->magic[0] = TRK_MAGIC_0; dst->magic[1] = TRK_MAGIC_1; dst->magic[2] = TRK_MAGIC_2; dst->magic[3] = TRK_MAGIC_3;
        trk_emit_pattern_pc();
        return 1;
    }
    if (!trk_validate_header(src, len)) return 0;
    trk_midi_panic();
#if defined(__PI32V2__)
    memcpy(dst, src, sizeof(trk_song_file_t));
#else
    init_song_defaults(dst, "AAA001");
    size_t cp = len < sizeof(trk_song_file_t) ? len : sizeof(trk_song_file_t);
    memcpy(dst, src, cp);
#endif
    trk_emit_pattern_pc();
    return 1;
}

void trk_tool_gate(uint8_t step_idx, uint8_t pct)
{
    trk_track_t *tr = &cur_pattern()->tracks[g_trk.sel_track];
    trk_save_undo();
    if (pct < 10u) pct = 10u;
    if (pct > 100u) pct = 100u;
    tr->steps[step_idx % TRK_MAX_STEPS].gate_q = (pct <= 30u) ? 1u : (pct <= 60u) ? 0u : (pct <= 85u) ? 2u : 3u;
}

void trk_tool_humanize(uint8_t amt)
{
    cur_song()->humanize = amt > 100u ? 100u : amt;
}

void trk_tool_cc_mod(uint8_t step_idx, uint8_t level)
{
    trk_track_t *tr = &cur_pattern()->tracks[g_trk.sel_track];
    trk_save_undo();
    tr->steps[step_idx % TRK_MAX_STEPS].cc_mod = (uint8_t)(level & 3u);
}

void trk_tool_arp_dir(uint8_t chord_type, uint8_t dir)
{
    static const uint8_t CH[5][4] = {{0,4,7,12},{0,3,7,12},{0,5,7,12},{0,4,7,10},{0,12,24,12}};
    static const uint8_t UD[6] = {0,1,2,3,2,1};
    trk_track_t *tr = &cur_pattern()->tracks[g_trk.sel_track];
    trk_save_undo();
    uint8_t base = tr->steps[0].active ? tr->steps[0].note : 60u;
    const uint8_t *iv = CH[chord_type % 5u];
    uint8_t d = dir % 4u;
    for (uint8_t i = 0; i < tr->length && i < TRK_MAX_STEPS; i++) {
        uint8_t idx = (d==0u)?(i&3u):(d==1u)?(3u-(i&3u)):(d==2u)?UD[i%6u]:(trk_rand100()&3u);
        uint16_t n = (uint16_t)base + iv[idx];
        tr->steps[i].active = 1u; tr->steps[i].tie = 0u;
        tr->steps[i].note = (uint8_t)(n > 127u ? 127u : n);
        tr->steps[i].prob_2pct = 50u;
    }
}

void trk_tool_clear(uint8_t clear_pattern)
{
    trk_pattern_t *pat = cur_pattern();
    trk_save_undo();
    uint8_t s = clear_pattern ? 0u : g_trk.sel_track;
    uint8_t e = clear_pattern ? TRK_MAX_TRACKS : (uint8_t)(g_trk.sel_track + 1u);
    for (uint8_t t = s; t < e && t < TRK_MAX_TRACKS; t++)
        for (uint32_t i = 0; i < TRK_MAX_STEPS; i++) {
            trk_step_t empty = {0}; empty.prob_2pct = 50u; empty.ratchet = 1u;
            pat->tracks[t].steps[i] = empty;
        }
}

void trk_tool_chain_preset(uint8_t mode)
{
    trk_song_file_t *s = cur_song();
    if (mode == 0u) { s->chain_len = 0u; return; } /* OFF (loop active pattern) */
    s->chain_len = 2u;
    s->chain[0].pattern_idx = 0u; s->chain[0].repeats = (mode == 2u) ? 2u : 1u;
    s->chain[1].pattern_idx = 1u; s->chain[1].repeats = 1u;
    g_trk.chain_pos = 0u; g_trk.chain_rep_cnt = 0u;
}

void trk_tool_delay(uint8_t step_idx, uint8_t ticks)
{
    trk_track_t *tr = &cur_pattern()->tracks[g_trk.sel_track];
    if (step_idx >= TRK_MAX_STEPS) return;
    trk_save_undo();
    tr->steps[step_idx].delay = ticks > 5u ? 5u : ticks;
}

void trk_tool_octavize(uint8_t mode)
{
    trk_track_t *tr = cur_track();
    trk_save_undo();
    uint8_t base = (uint8_t)(48u + (tr->root_note % 12u));
    for (uint32_t i = 0; i < tr->length && i < TRK_MAX_STEPS; i++) {
        if (!tr->steps[i].active) continue;
        uint32_t r = trk_rand100();
        int32_t n = tr->steps[i].note;
        if (mode == 0u) {
            int32_t shift = (r < 30u) ? -12 : (r > 70u ? 12 : 0);
            n += shift;
            if (n < 24) n += 12;
            if (n > 108) n -= 12;
        } else {
            n = (int32_t)base + (int32_t)(r % 13u);
        }
        tr->steps[i].note = trk_snap_to_scale((uint8_t)n, tr->root_note, tr->scale);
    }
}

void trk_tool_auto_lfo(uint8_t wave)
{
    trk_track_t *tr = cur_track();
    uint8_t len = tr->length ? tr->length : 16u;
    uint8_t w = wave % 4u;
    trk_save_undo();
    for (uint32_t i = 0; i < len && i < TRK_MAX_STEPS; i++) {
        uint32_t ph = (i * 8u) / len; /* 0..7 over en cykel */
        uint8_t lvl = 0;
        if (w == 0u) lvl = (uint8_t)(ph <= 3u ? ph : (7u - ph));        /* Triangle/Sine */
        else if (w == 1u) lvl = (uint8_t)((i * 4u) / len);              /* Ramp Up */
        else if (w == 2u) lvl = (uint8_t)(3u - ((i * 4u) / len));       /* Ramp Down */
        else lvl = (uint8_t)(trk_rand100() & 3u);                       /* Random S&H */
        tr->steps[i].cc_mod = (uint8_t)(lvl & 3u);
    }
}

void trk_tool_prog_change(int16_t pc)
{
    trk_song_file_t *s = cur_song();
    uint8_t p = g_trk.sel_pattern % TRK_PATTERNS_MAX;
    trk_save_undo();
    if (pc < 0) s->prog_change[p] = 0u;
    else s->prog_change[p] = (uint8_t)((pc > 127 ? 127 : pc) + 1);
    trk_emit_pattern_pc();
}

void trk_chain_set_len(uint8_t pos, uint8_t steps) { g_trk.chain_block_len[pos % TRK_CHAIN_MAX] = steps > TRK_MAX_STEPS ? TRK_MAX_STEPS : steps; }
void trk_chain_edit(uint8_t pos, uint8_t pat_idx, uint8_t reps, uint8_t new_len)
{
    trk_song_file_t *s = cur_song();
    uint8_t idx = pos % TRK_CHAIN_MAX;
    trk_save_undo();
    s->chain[idx].pattern_idx = (uint8_t)(pat_idx % TRK_PATTERNS_MAX);
    s->chain[idx].repeats = (reps < 1u) ? 1u : (reps > 16u ? 16u : reps);
    s->chain_len = new_len > TRK_CHAIN_MAX ? TRK_CHAIN_MAX : new_len;
    if (s->chain_len > 0u && g_trk.chain_pos >= s->chain_len) {
        g_trk.chain_pos = 0u; g_trk.chain_rep_cnt = 0u;
    }
}

void trk_tool_cond(uint8_t step_idx, uint8_t cond)
{
    trk_track_t *tr = &cur_pattern()->tracks[g_trk.sel_track];
    if (step_idx >= TRK_MAX_STEPS) return;
    trk_save_undo();
    tr->steps[step_idx].cond = cond % TRK_COND_COUNT;
}

void trk_tool_accent(uint8_t step_idx, uint8_t acc)
{
    trk_track_t *tr = &cur_pattern()->tracks[g_trk.sel_track];
    if (step_idx >= TRK_MAX_STEPS) return;
    trk_save_undo();
    tr->steps[step_idx].accent = acc & 3u;
}
void trk_tool_play_dir(uint8_t dir) { cur_track()->play_dir = dir % TRK_DIR_COUNT; }
void trk_tool_turing(uint8_t lock_pct) { cur_track()->turing_lock = lock_pct > 100u ? 100u : lock_pct; }
void trk_mute_scene_save(uint8_t sc) {
    trk_song_file_t *s = cur_song(); trk_pattern_t *pat = cur_pattern(); uint16_t mask = 0u;
    for (uint8_t t = 0; t < TRK_MAX_TRACKS; t++) if (pat->tracks[t].mute) mask |= (uint16_t)(1u << t);
    s->mute_scenes[sc & 7u] = mask;
}
void trk_tool_chord_mode(uint8_t m) { cur_track()->chord_mode = m % 5u; }
void trk_tool_clk_reset(uint8_t en) { cur_track()->clk_reset = en ? 1u : 0u; }
void trk_tool_mod_mode(uint8_t m) { cur_track()->mod_mode = m % 3u; }
void trk_tool_env_ad(uint8_t m) { cur_track()->env_ad = m % 4u; }
void trk_tool_preset(uint8_t id) {
    static const uint16_t PATS[4] = {0x1111u, 0xA492u, 0x4924u, 0xB56Au};
    trk_track_t *tr = cur_track(); uint16_t m = PATS[id & 3u]; trk_save_undo();
    for (uint32_t i = 0; i < tr->length && i < TRK_MAX_STEPS; i++) {
        tr->steps[i].active = (uint8_t)((m >> (i & 15u)) & 1u);
        if (tr->steps[i].active && tr->steps[i].note == 0u) tr->steps[i].note = tr->clk_note ? tr->clk_note : 60u;
    }
}
void trk_tool_clk_offset(int8_t ms) { cur_song()->clk_offset_ms = ms < -20 ? -20 : (ms > 20 ? 20 : ms); }
static int ci_has(const char *h, const char *n) {
    if (!h || !n) return 0;
    for (; *h; h++) {
        const char *a = h, *b = n;
        while (*a && *b) {
            char ca = (*a >= 'a' && *a <= 'z') ? (char)(*a - 32) : *a;
            char cb = (*b >= 'a' && *b <= 'z') ? (char)(*b - 32) : *b;
            if (ca != cb) break;
            a++; b++;
        }
        if (!*b) return 1;
    }
    return 0;
}
uint8_t trk_easter_egg_name(const char *name) {
    if (ci_has(name, "CHIPTRK") || ci_has(name, "SID6581")) { g_trk.c64_unlocked = 1u; g_trk.ui_theme = 3u; return 1u; }
    return 0u;
}
uint8_t trk_easter_egg_konami(uint8_t dir) {
    static const uint8_t SEQ[8] = {0u, 0u, 1u, 1u, 2u, 3u, 2u, 3u};
    if (dir == SEQ[g_trk.konami_pos & 7u]) {
        g_trk.konami_pos++;
        if (g_trk.konami_pos >= 8u) { g_trk.konami_pos = 0u; g_trk.c64_unlocked = 1u; g_trk.ui_theme = 3u; return 1u; }
    } else g_trk.konami_pos = (dir == 0u) ? 1u : 0u;
    return 0u;
}
#if defined(__PI32V2__)
void trk_pattern_snapshot(void) { g_trk.pat_snap = *cur_pattern(); g_trk.has_pat_snap = 1u; }
void trk_pattern_reload(void) { if (g_trk.has_pat_snap) { trk_save_undo(); *cur_pattern() = g_trk.pat_snap; } }
#else
void trk_pattern_snapshot(void) { uint8_t p=g_trk.sel_pattern%TRK_PATTERNS_MAX; g_trk.pat_snap[p]=cur_song()->patterns[p]; g_trk.has_pat_snap[p]=1u; }
void trk_pattern_reload(void) { uint8_t p=g_trk.sel_pattern%TRK_PATTERNS_MAX; if (g_trk.has_pat_snap[p]) { trk_save_undo(); cur_song()->patterns[p]=g_trk.pat_snap[p]; } }
#endif
void trk_tool_step_rec(uint8_t en) { g_trk.step_rec = en ? 1u : 0u; }
void trk_midi_rx_note(uint8_t note, uint8_t vel) {
    if (!g_trk.step_rec || vel == 0u) return;
    trk_track_t *tr = cur_track(); uint8_t len = tr->length ? tr->length : 16u;
    uint8_t st = g_trk.sel_step % len; trk_save_undo();
    tr->steps[st].active = 1u; tr->steps[st].tie = 0u; tr->steps[st].prob_2pct = 50u;
    tr->steps[st].note = trk_snap_to_scale(note & 0x7Fu, tr->root_note, tr->scale);
    g_trk.step_vel[g_trk.sel_track % TRK_MAX_TRACKS][st] = (vel > 127u) ? 127u : vel;
    g_trk.sel_step = (uint8_t)((st + 1u) % len);
}
uint32_t trk_export_mid(uint8_t *dst, uint32_t max_len) {
    if (!dst || max_len < 64u) return 0u;
    trk_song_file_t *s = cur_song(); trk_pattern_t *pat = cur_pattern();
    static const uint8_t HDR[22] = {'M','T','h','d',0,0,0,6,0,0,0,1,0,96,'M','T','r','k',0,0,0,0};
    memcpy(dst, HDR, 22u); uint32_t pos = 22u, last_tick = 0u;
    uint32_t us_beat = 60000000u / (s->bpm >= 40u ? s->bpm : 120u);
    dst[pos++]=0; dst[pos++]=0xFF; dst[pos++]=0x51; dst[pos++]=3;
    dst[pos++]=(uint8_t)(us_beat>>16); dst[pos++]=(uint8_t)(us_beat>>8); dst[pos++]=(uint8_t)us_beat;
    for (uint32_t step = 0; step < 16u && pos + 32u < max_len; step++) {
        uint32_t tk = step * 24u;
        for (uint8_t t = 0; t < s->active_tracks && t < TRK_MAX_TRACKS; t++) {
            trk_track_t *tr = &pat->tracks[t];
            if (!tr->mute && step < tr->length && tr->steps[step].active && tr->type != TRK_TYPE_CVMOD) {
                uint32_t dt = tk - last_tick; last_tick = tk;
                if (dt >= 128u) dst[pos++] = (uint8_t)(0x80u | ((dt >> 7) & 0x7Fu));
                dst[pos++] = (uint8_t)(dt & 0x7Fu);
                uint8_t n = tr->type == TRK_TYPE_TRIG ? (tr->clk_note & 0x7Fu) : (tr->steps[step].note & 0x7Fu);
                dst[pos++] = (uint8_t)(0x90u | (tr->midi_ch & 0x0Fu)); dst[pos++] = n; dst[pos++] = 110u;
                dst[pos++] = 12u; last_tick += 12u;
                dst[pos++] = (uint8_t)(0x80u | (tr->midi_ch & 0x0Fu)); dst[pos++] = n; dst[pos++] = 0u;
            }
        }
    }
    dst[pos++]=0; dst[pos++]=0xFF; dst[pos++]=0x2F; dst[pos++]=0;
    uint32_t tlen = pos - 22u;
    dst[18]=(uint8_t)(tlen>>24); dst[19]=(uint8_t)(tlen>>16); dst[20]=(uint8_t)(tlen>>8); dst[21]=(uint8_t)tlen;
    return pos;
}
void trk_tool_cv_pol(uint8_t pol) { g_trk.cv_pol[g_trk.sel_track % TRK_MAX_TRACKS] = pol % 3u; }
void trk_tool_cv_slew(uint8_t slew) { g_trk.cv_slew[g_trk.sel_track % TRK_MAX_TRACKS] = slew & 3u; }
void trk_tool_vel_groove(uint8_t style) {
    trk_track_t *tr = cur_track();
    uint8_t len = tr->length ? tr->length : 16u, st = style & 3u;
    static const uint8_t G44[4] = {0u, 3u, 2u, 1u}; /* 100, 1, 127, 64 */
    static const uint8_t G34[3] = {2u, 1u, 3u};     /* 127, 64, 1 */
    static const uint8_t GP5[5] = {2u, 1u, 0u, 3u, 1u};
    static const uint8_t TRI[6] = {3u, 1u, 0u, 2u, 0u, 1u};
    trk_save_undo();
    for (uint32_t i = 0; i < len && i < TRK_MAX_STEPS; i++) {
        uint8_t a = 0u;
        if (st == 0u) a = G44[i & 3u];
        else if (st == 1u) a = G34[i % 3u];
        else if (st == 2u) a = TRI[((i * 6u) / len) % 6u];
        else a = GP5[i % 5u];
        tr->steps[i].accent = a;
    }
}
void trk_mute_scene_load(uint8_t sc) {
    trk_song_file_t *s = cur_song(); trk_pattern_t *pat = cur_pattern(); uint16_t mask = s->mute_scenes[sc & 7u];
    for (uint8_t t = 0; t < TRK_MAX_TRACKS; t++) {
        uint8_t m = (uint8_t)((mask >> t) & 1u);
        pat->tracks[t].mute = m;
        if (m && g_trk.active_note[t] != 0xFFu) { send_note_off(pat->tracks[t].midi_ch & 0x0Fu, g_trk.active_note[t]); g_trk.active_note[t] = 0xFFu; }
    }
}

void trk_copy_block(uint8_t start_step, uint8_t count) {
    trk_track_t *tr = &(*cur_pattern()).tracks[g_trk.sel_track];
    uint8_t len = tr->length ? tr->length : 16u;
    if (count > TRK_MAX_STEPS) count = TRK_MAX_STEPS;
    for (uint8_t i = 0; i < count; i++) g_trk.clip_steps[i] = tr->steps[(start_step + i) % len];
    g_trk.clip_step_count = count;
}

void trk_paste_block(uint8_t target_step) {
    if (!g_trk.clip_step_count) return;
    trk_track_t *tr = &(*cur_pattern()).tracks[g_trk.sel_track];
    uint8_t len = tr->length ? tr->length : 16u;
    for (uint8_t i = 0; i < g_trk.clip_step_count; i++) tr->steps[(target_step + i) % len] = g_trk.clip_steps[i];
}

static uint32_t m_be32(const uint8_t *p){return((uint32_t)p[0]<<24)|((uint32_t)p[1]<<16)|((uint32_t)p[2]<<8)|p[3];}
static uint16_t m_be16(const uint8_t *p){return(uint16_t)(((uint16_t)p[0]<<8)|p[1]);}
static uint32_t m_vlq(const uint8_t *b,size_t e,size_t *p){uint32_t v=0;for(int i=0;i<4&&*p<e;i++){uint8_t c=b[(*p)++];v=(v<<7)|(c&0x7Fu);if(!(c&0x80u))break;}return v;}
int trk_import_mid(const uint8_t *buf, size_t fsize) {
    if (!buf || fsize < 14 || memcmp(buf, "MThd", 4) != 0) return 0;
    uint32_t hl = m_be32(buf + 4); uint16_t div = m_be16(buf + 12);
    if (!div || (div & 0x8000u)) div = 480;
    uint32_t tp16 = (div / 4u) ? (div / 4u) : 1u;
    trk_midi_panic(); trk_save_undo();
    g_trk.active_slot = 0u; g_trk.sel_pattern = 0u; g_trk.chain_pos = 0u; g_trk.chain_rep_cnt = 0u; g_trk.chain_step_cnt = 0u;
    for (uint32_t ci = 0; ci < TRK_CHAIN_MAX; ci++) g_trk.chain_block_len[ci] = 0u;

    trk_song_file_t *s = &g_trk.slot_a;
    init_song_defaults(s, "MID001");
    s->active_tracks = 16u;
    for (uint32_t p = 0; p < TRK_PATTERNS_MAX; p++) {
        for (uint8_t t = 0; t < TRK_MAX_TRACKS; t++) {
            trk_track_t *tr = &(*trk_pat(s, (uint8_t)p)).tracks[t];
            memset(tr, 0, sizeof(trk_track_t));
            tr->length = 128u;
            tr->midi_ch = t; tr->clk_div = 1u; tr->clk_note = 60u; tr->turing_lock = 100u;
            for (uint32_t i = 0; i < TRK_MAX_STEPS; i++) {
                tr->steps[i].prob_2pct = 50u;
                tr->steps[i].ratchet = 1u;
            }
        }
    }

    uint8_t an[16]; uint32_t ss[16]; int got_tempo = 0;
    memset(an, 0xFF, 16); memset(ss, 0, sizeof(ss));
    size_t pos = 8 + hl; uint8_t mc = 4; uint32_t ms = 16;
    const uint32_t MAXS = TRK_MAX_STEPS * TRK_PATTERNS_MAX; // 16 x 128 = 2048 steg!

    while (pos + 8 <= fsize) {
        uint32_t cl = m_be32(buf + pos + 4); pos += 8;
        if (pos + cl > fsize) break;
        if (memcmp(buf + pos - 8, "MTrk", 4) == 0) {
            size_t tp = pos, te = pos + cl; uint32_t tk = 0; uint8_t rs = 0;
            while (tp < te) {
                tk += m_vlq(buf, te, &tp); if (tp >= te) break;
                uint8_t st = buf[tp];
                if (st & 0x80u) { tp++; if (st < 0xF0u) rs = st; } else st = rs;
                if (st == 0xFFu) {
                    if (tp >= te) break;
                    uint8_t mt = buf[tp++]; uint32_t ml = m_vlq(buf, te, &tp);
                    if (mt == 0x51u && ml == 3 && tp + 3 <= te && !got_tempo) {
                        uint32_t us = ((uint32_t)buf[tp]<<16)|((uint32_t)buf[tp+1]<<8)|buf[tp+2];
                        if (us > 0) { uint32_t b = 60000000u / us; if (b >= 40 && b <= 240) { s->bpm = (uint16_t)b; got_tempo = 1; } }
                    }
                    tp += ml;
                } else if (st == 0xF0u || st == 0xF7u) tp += m_vlq(buf, te, &tp);
                else {
                    uint8_t cm = st & 0xF0u, ch = st & 0x0Fu;
                    uint8_t d1 = (tp < te) ? buf[tp++] : 0;
                    uint8_t d2 = (cm != 0xC0u && cm != 0xD0u && tp < te) ? buf[tp++] : 0;
                    uint32_t step = (tk + tp16 / 2u) / tp16;
                    if (cm == 0x90u && d2 > 0 && step < MAXS) {
                        trk_step_t *ts = &(*trk_pat(s, (uint8_t)(step / TRK_MAX_STEPS))).tracks[ch].steps[step % TRK_MAX_STEPS];
                        ts->active = 1u; ts->tie = 0u; ts->note = d1 & 0x7Fu;
                        ts->accent = (d2 >= 115) ? 2u : (d2 <= 75 ? 1u : 0u);
                        an[ch] = d1 & 0x7Fu; ss[ch] = step;
                        if (ch + 1 > mc) mc = (uint8_t)(ch + 1);
                        if (step + 1 > ms) ms = step + 1;
                    } else if ((cm == 0x80u || (cm == 0x90u && d2 == 0)) && an[ch] == (d1 & 0x7Fu)) {
                        uint32_t end = step < MAXS ? step : MAXS;
                        for (uint32_t k = ss[ch] + 1; k < end; k++)
                            if (!(*trk_pat(s, (uint8_t)(k / TRK_MAX_STEPS))).tracks[ch].steps[k % TRK_MAX_STEPS].active)
                                (*trk_pat(s, (uint8_t)(k / TRK_MAX_STEPS))).tracks[ch].steps[k % TRK_MAX_STEPS].tie = 1u;
                        an[ch] = 0xFFu;
                    }
                }
            }
        }
        pos += cl;
    }

    int npats = (int)((ms + TRK_MAX_STEPS - 1u) / TRK_MAX_STEPS);
    if (npats < 1) npats = 1;
    if (npats > (int)TRK_PATTERNS_MAX) npats = (int)TRK_PATTERNS_MAX;

    s->active_tracks = (mc > TRK_MAX_TRACKS) ? TRK_MAX_TRACKS : mc;
    for (int p = 0; p < npats; p++) {
        uint32_t ps = (uint32_t)p * TRK_MAX_STEPS;
        uint32_t rm = (ms > ps) ? (ms - ps) : 16u;
        uint8_t sl = (rm <= 16u) ? 16u : (rm <= 32u ? 32u : (rm <= 64u ? 64u : 128u));
        for (uint8_t t = 0; t < TRK_MAX_TRACKS; t++) (*trk_pat(s, (uint8_t)p)).tracks[t].length = sl;
    }

    // Bygg Song Order-kedjan automatiskt (P01 -> P02 -> ... -> Pnpats)
    if (npats > 1) {
        s->chain_len = (uint8_t)(npats > (int)TRK_CHAIN_MAX ? (int)TRK_CHAIN_MAX : npats);
        for (uint8_t i = 0; i < s->chain_len; i++) {
            s->chain[i].pattern_idx = i;
            s->chain[i].repeats = 1u;
        }
    } else {
        s->chain_len = 0u;
    }
    return npats;
}


void trk_preview_cursor(void) {
    if (!g_trk.note_preview || g_trk.playing) return;
    trk_track_t *tr = cur_track();
    uint8_t st_idx = g_trk.sel_step % TRK_MAX_STEPS;
    trk_step_t *st = &tr->steps[st_idx];
    uint8_t ch = tr->midi_ch & 0x0Fu, ti = g_trk.sel_track % TRK_MAX_TRACKS;
    if (g_trk.active_note[ti] != 0xFFu) { send_note_off(ch, g_trk.active_note[ti]); g_trk.active_note[ti] = 0xFFu; }
    if (st->active && tr->type != TRK_TYPE_CVMOD && tr->type != TRK_TYPE_CLK) {
        uint8_t n = (tr->type == TRK_TYPE_TRIG) ? (tr->clk_note & 0x7Fu) : (st->note & 0x7Fu);
        send_note_on(ch, n);
        g_trk.active_note[ti] = n;
        g_trk.gate_samples_left[ti] = 6615u;
    }
}

void trk_step_cursor(int delta) {
    trk_song_file_t *s = cur_song();
    int maxP = (s->chain_len > 1u) ? (int)s->chain_len : 1;
    int curP = (int)(g_trk.sel_pattern % TRK_PATTERNS_MAX);
    int cIdx = 0;
    if (s->chain_len > 1u) {
        for (int i = 0; i < s->chain_len; i++)
            if ((int)(s->chain[i].pattern_idx % TRK_PATTERNS_MAX) == curP) { cIdx = i; break; }
    }
    int ns = (int)(g_trk.sel_step & 127u) + delta;
    if (ns >= 128) {
        ns = 0;
        if (s->chain_len > 1u) { cIdx = (cIdx + 1) % maxP; g_trk.sel_pattern = s->chain[cIdx].pattern_idx % TRK_PATTERNS_MAX; }
        else if (curP + 1 < (int)TRK_PATTERNS_MAX) { g_trk.sel_pattern = (uint8_t)(curP + 1); }
    } else if (ns < 0) {
        ns = 127;
        if (s->chain_len > 1u) { cIdx = (cIdx + maxP - 1) % maxP; g_trk.sel_pattern = s->chain[cIdx].pattern_idx % TRK_PATTERNS_MAX; }
        else if (curP > 0) { g_trk.sel_pattern = (uint8_t)(curP - 1); }
    }
    g_trk.sel_step = (uint8_t)ns;
}

const char* trk_load_demo_preset(uint8_t idx) {
    static const char* NAMES[4] = {"ACID TECHNO (132 BPM)", "AMEN BREAK (165 BPM)", "IDM POLYRHYTHM (118 BPM)", "DUB ELECTRO (124 BPM)"};
    static const uint16_t BPMS[4] = {132u, 165u, 118u, 124u};
    static const uint8_t BASS[4][16] = {
        {36,0,48,0, 36,0,39,0, 36,0,48,46, 36,43,39,41},
        {36,0,0,36, 0,0,36,0, 41,0,0,41, 0,39,0,36},
        {36,48,0,43, 0,39,46,0, 36,0,51,0, 43,0,41,39},
        {36,0,0,36, 0,0,43,0, 36,0,0,0, 41,0,39,0}
    };
    static const uint8_t LEAD[4][16] = {
        {60,0,63,0, 67,0,65,63, 60,0,72,0, 70,67,63,65},
        {72,0,75,0, 79,0,77,0, 75,0,72,0, 70,0,67,0},
        {60,67,72,0, 63,70,75,0, 65,72,77,0, 67,74,79,0},
        {0,0,63,0, 0,0,67,0, 0,0,65,0, 0,0,62,0}
    };
    uint8_t p = idx & 3u;
    trk_midi_panic(); trk_save_undo();
    trk_song_file_t *s = cur_song();
    s->bpm = BPMS[p]; s->chain_len = 0u; g_trk.sel_pattern = 0u;
    trk_pattern_t *pat = &(*trk_pat(s, 0u));
    for (uint8_t t = 0; t < 4; t++) {
        pat->tracks[t].length = 16u; pat->tracks[t].midi_ch = t; pat->tracks[t].type = TRK_TYPE_NOTE;
        for (uint32_t i = 0; i < 16; i++) {
            memset(&pat->tracks[t].steps[i], 0, sizeof(trk_step_t));
            pat->tracks[t].steps[i].prob_2pct = 50u; pat->tracks[t].steps[i].ratchet = 1u;
        }
    }
    for (uint32_t i = 0; i < 16; i++) {
        if ((i % 4u) == 0u || (p == 1u && i == 10u)) { pat->tracks[0].steps[i].active = 1u; pat->tracks[0].steps[i].note = 36u; pat->tracks[0].steps[i].accent = 2u; }
        if ((i % 8u) == 4u || (p == 1u && (i == 7u || i == 9u || i == 14u))) { pat->tracks[1].steps[i].active = 1u; pat->tracks[1].steps[i].note = 38u; }
        if (BASS[p][i]) { pat->tracks[2].steps[i].active = 1u; pat->tracks[2].steps[i].note = BASS[p][i]; pat->tracks[2].steps[i].accent = (i % 4u == 0u) ? 2u : 0u; }
        if (LEAD[p][i]) { pat->tracks[3].steps[i].active = 1u; pat->tracks[3].steps[i].note = LEAD[p][i]; }
    }
    return NAMES[p];
}


void trk_midi_thru(uint8_t status, uint8_t d1, uint8_t d2) {
    if (!g_trk.midi_thru) return;
    uint8_t cmd = status & 0xF0u;
    if (cmd < 0x80u || cmd >= 0xF0u) return;
    trk_track_t *tr = cur_track();
    uint8_t ch = tr->midi_ch & 0x0Fu;
    if (cmd == 0x90u || cmd == 0x80u) {
        uint8_t qn = trk_snap_to_scale(d1 & 0x7Fu, tr->root_note, tr->scale);
        trk_hw_midi_send((uint8_t)(cmd | ch), qn, d2 & 0x7Fu);
    } else {
        trk_hw_midi_send((uint8_t)(cmd | ch), d1 & 0x7Fu, d2 & 0x7Fu);
    }
}

void trk_tool_pitch_follow(uint8_t src_track) {
    trk_track_t *tr = cur_track();
    trk_save_undo();
    tr->pitch_follow = (src_track <= TRK_MAX_TRACKS) ? src_track : 0u;
}

const char* trk_tool_rhythm_preset(uint8_t style) {
    static const char* NAMES[4] = {"SON CLAVE (3-2)", "RUMBA CLAVE", "16TH FILTER PULSE", "OFF-BEAT PUMP"};
    static const uint8_t PAT[4][16] = {
        {2,0,0,2, 0,0,2,0, 0,0,2,0, 2,0,0,0},
        {2,0,0,2, 0,0,0,2, 0,0,2,0, 2,0,0,0},
        {2,1,2,1, 2,1,2,1, 2,1,2,1, 2,1,2,1},
        {1,0,2,0, 1,0,2,0, 1,0,2,0, 1,0,2,0}
    };
    static const uint8_t CCM[4][16] = {
        {3,1,0,3, 1,0,3,1, 0,1,3,1, 3,1,0,0},
        {3,1,0,3, 1,0,1,3, 0,1,3,1, 3,1,0,0},
        {3,1,2,0, 3,1,2,0, 3,1,2,0, 3,1,2,0},
        {0,1,3,2, 0,1,3,2, 0,1,3,2, 0,1,3,2}
    };
    uint8_t st = style & 3u;
    trk_track_t *tr = cur_track();
    uint8_t len = tr->length ? tr->length : 16u;
    trk_save_undo();
    for (uint32_t i = 0; i < len && i < TRK_MAX_STEPS; i++) {
        uint8_t p = PAT[st][i & 15u];
        tr->steps[i].cc_mod = CCM[st][i & 15u];
        if (p > 0u) {
            tr->steps[i].active = 1u; tr->steps[i].tie = 0u; tr->steps[i].accent = p;
            if (tr->steps[i].note == 0u) tr->steps[i].note = tr->clk_note ? tr->clk_note : 60u;
        }
    }
    return NAMES[st];
}
