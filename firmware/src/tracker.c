/* SPDX-License-Identifier: GPL-3.0-only */
#include "tracker.h"
#if !defined(__PI32V2__)
#include <string.h>
#endif

trk_engine_t g_trk __attribute__((section(".pool")));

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
__attribute__((weak)) void trk_hw_midi_send(uint8_t status, uint8_t d1, uint8_t d2)
{
    (void)status; (void)d1; (void)d2;
}

__attribute__((weak)) void trk_hw_midi_realtime(uint8_t msg)
{
    (void)msg;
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
    return g_trk.active_slot ? &g_trk.slot_b : &g_trk.slot_a;
}

static trk_pattern_t *cur_pattern(void)
{
    trk_song_file_t *s = cur_song();
    uint8_t p = g_trk.sel_pattern < TRK_PATTERNS_MAX ? g_trk.sel_pattern : 0;
    return &s->patterns[p];
}

static trk_track_t *cur_track(void)
{
    trk_song_file_t *s = cur_song();
    uint8_t t = g_trk.sel_track < s->active_tracks ? g_trk.sel_track : 0;
    return &cur_pattern()->tracks[t];
}

static void send_note_on(uint8_t ch, uint8_t note)
{
    if (ch < 16u && note < 128u)
        trk_hw_midi_send((uint8_t)(0x90u | ch), note, 127u);
}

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
static void init_song_defaults(trk_song_file_t *s, const char *name)
{
    uint32_t p, t, i;
    memset(s, 0, sizeof(*s));
    s->magic[0] = TRK_MAGIC_0;
    s->magic[1] = TRK_MAGIC_1;
    s->magic[2] = TRK_MAGIC_2;
    s->magic[3] = TRK_MAGIC_3;
    memcpy(s->name, name, 8);
    s->name[8] = '\0';
    s->active_tracks = 4u;
    s->bpm = 120u;
    s->swing = 50u;
    s->send_midi_clock = 1u;
    s->chain_len = 0u;
    for (p = 0; p < TRK_PATTERNS_MAX; p++) {
        for (t = 0; t < TRK_MAX_TRACKS; t++) {
            trk_track_t *tr = &s->patterns[p].tracks[t];
            tr->type = TRK_TYPE_NOTE;
            tr->midi_ch = (uint8_t)(t & 0x0Fu);
            tr->length = 16u;
            tr->clk_div = 1u;
            tr->clk_note = 60u;
            tr->mute = 0u;
            tr->root_note = 0u;
            tr->scale = TRK_SCALE_CHROMATIC;
            for (i = 0; i < TRK_MAX_STEPS; i++) {
                tr->steps[i].probability = 100u;
                tr->steps[i].ratchet = 1u;
                tr->steps[i].gate_q = 0u;
                tr->steps[i].glide = 0u;
            }
        }
    }
}

void trk_init(void)
{
    uint32_t t;
    memset(&g_trk, 0, sizeof(g_trk));
    init_song_defaults(&g_trk.slot_a, "AAA001");
    init_song_defaults(&g_trk.slot_b, "BBB001");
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
    if (s->chain_len > 0)
        g_trk.sel_pattern = s->chain[0].pattern_idx % TRK_PATTERNS_MAX;
    for (t = 0; t < TRK_MAX_TRACKS; t++) {
        g_trk.cur_step[t] = 0xFFFFu;
        g_trk.step_sample_acc[t] = 0x7FFFFFFFu;
        g_trk.gate_samples_left[t] = 0;
        g_trk.active_note[t] = 0xFFu;
        g_trk.glide_state[t] = 0xFFu;
        g_trk.ratchet_rem[t] = 0;
    }
    g_trk.playing = 1u;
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
        for (ch = 0; ch < 16u; ch++) {
            send_cc((uint8_t)ch, 65u, 0u);
            for (n = 0; n < 128u; n++)
                send_note_off((uint8_t)ch, (uint8_t)n);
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
        send_note_on(ch, tr->clk_note);
        g_trk.active_note[t_idx] = tr->clk_note;
        g_trk.gate_samples_left[t_idx] = step_samples / 2u;
        return;
    }

    trk_step_t *st = &tr->steps[step_idx];
    trk_step_t fill_st;
    if (g_trk.momentary_fill && tr->type != TRK_TYPE_CLK) {
        fill_st = *st; fill_st.active = 1u; fill_st.probability = 100u;
        fill_st.note = (tr->type == TRK_TYPE_TRIG) ? tr->clk_note : (st->active ? st->note : (uint8_t)(60u + (step_idx & 7u)));
        fill_st.ratchet = (step_idx & 1u) ? 2u : 1u;
        st = &fill_st;
    }
    if (!st->active) {
        if (!st->tie && g_trk.active_note[t_idx] != 0xFFu) {
            send_note_off(ch, g_trk.active_note[t_idx]);
            g_trk.active_note[t_idx] = 0xFFu;
        }
        return;
    }

    if (!is_ratchet && st->probability < 100u) {
        if (st->probability == 0u || trk_rand100() >= st->probability) {
            if (g_trk.active_note[t_idx] != 0xFFu) {
                send_note_off(ch, g_trk.active_note[t_idx]);
                g_trk.active_note[t_idx] = 0xFFu;
            }
            return;
        }
    }

    if (st->cc_mod > 0u) {
        static const uint8_t CC_VALS[4] = {0u, 42u, 88u, 127u};
        send_cc(ch, 74u, CC_VALS[st->cc_mod & 3u]);
    }
    uint8_t out_note = trk_snap_to_scale(st->note, tr->root_note, tr->scale);
    if (tr->type == TRK_TYPE_TRIG) {
        send_note_on(ch, tr->clk_note & 0x7Fu);
    } else {
        uint8_t want_glide = st->glide ? 127u : 0u;
        if (g_trk.glide_state[t_idx] != want_glide) {
            send_cc(ch, 65u, want_glide);
            g_trk.glide_state[t_idx] = want_glide;
        }
        if (st->glide) {
            uint8_t prev_note = g_trk.active_note[t_idx];
            send_note_on(ch, out_note);
            if (prev_note != 0xFFu && prev_note != out_note) send_note_off(ch, prev_note);
        } else {
            if (g_trk.active_note[t_idx] != 0xFFu) send_note_off(ch, g_trk.active_note[t_idx]);
            send_note_on(ch, out_note);
        }
        g_trk.active_note[t_idx] = out_note;
        static const uint8_t GP[4] = {50u, 25u, 75u, 100u}; uint32_t g_pct = GP[st->gate_q & 3u];
        g_trk.gate_samples_left[t_idx] = st->glide ? (step_samples + 64u) : ((step_samples * g_pct) / 100u);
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
        if (g_trk.active_note[t] != 0xFFu && g_trk.gate_samples_left[t] > 0) {
            if (g_trk.gate_samples_left[t] <= samples) {
                send_note_off(pat->tracks[t].midi_ch & 0x0Fu, g_trk.active_note[t]);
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
        int32_t sw_offset = ((int32_t)(s->swing - 50) * (int32_t)straight_len) / 50;
        if (s->humanize > 0u) {
            int32_t jit = ((int32_t)(trk_rand100() % 21u) - 10) * (int32_t)s->humanize * (int32_t)(straight_len / 200u);
            sw_offset += jit / 100;
        }
        uint16_t next_s = (g_trk.cur_step[t] == 0xFFFFu) ? 0u : (uint16_t)((g_trk.cur_step[t] + 1u) % len);
        uint32_t cur_step_len = (uint32_t)((int32_t)straight_len + ((g_trk.cur_step[t] & 1u) ? -sw_offset : sw_offset));
        if (cur_step_len < 32u) cur_step_len = 32u;

        if (g_trk.ratchet_rem[t] > 0) {
            g_trk.ratchet_acc[t] += samples;
            if (g_trk.ratchet_acc[t] >= g_trk.ratchet_interval[t]) {
                g_trk.ratchet_acc[t] -= g_trk.ratchet_interval[t];
                g_trk.ratchet_rem[t]--;
                trigger_track_step((uint8_t)t, tr, g_trk.cur_step[t], g_trk.ratchet_interval[t], 1);
            }
        }
        g_trk.step_sample_acc[t] += samples;
        if (g_trk.cur_step[t] == 0xFFFFu || g_trk.step_sample_acc[t] >= cur_step_len) {
            if (g_trk.cur_step[t] == 0xFFFFu) {
                g_trk.step_sample_acc[t] = 0;
                g_trk.cur_step[t] = 0;
            } else {
                g_trk.step_sample_acc[t] -= cur_step_len;
                g_trk.cur_step[t] = next_s;
                if (t == 0 && g_trk.cur_step[0] == 0 && g_trk.queued_pattern != 0xFFu) { g_trk.sel_pattern = g_trk.queued_pattern % TRK_PATTERNS_MAX; g_trk.queued_pattern = 0xFFu; pat = cur_pattern(); tr = &pat->tracks[t]; } else if (t == 0 && g_trk.cur_step[0] == 0 && s->chain_len > 0) {
                    g_trk.chain_rep_cnt++;
                    if (g_trk.chain_rep_cnt >= s->chain[g_trk.chain_pos].repeats) {
                        g_trk.chain_rep_cnt = 0;
                        g_trk.chain_pos = (uint8_t)((g_trk.chain_pos + 1u) % s->chain_len);
                        g_trk.sel_pattern = s->chain[g_trk.chain_pos].pattern_idx % TRK_PATTERNS_MAX;
                        pat = cur_pattern();
                        tr = &pat->tracks[t];
                    }
                }
            }
            trigger_track_step((uint8_t)t, tr, g_trk.cur_step[t], straight_len, 0);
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
    if (g_trk.active_slot != next) { trk_midi_panic(); g_trk.active_slot = next; }
}

static trk_pattern_t trk_pat_clip __attribute__((section(".pool")));
static uint8_t trk_pat_clip_ok;
void trk_copy_pattern(void) { trk_pat_clip = cur_song()->patterns[g_trk.sel_pattern % TRK_PATTERNS_MAX]; trk_pat_clip_ok = 1u; }
void trk_paste_pattern(void) { if (trk_pat_clip_ok) cur_song()->patterns[g_trk.sel_pattern % TRK_PATTERNS_MAX] = trk_pat_clip; }
void trk_queue_pattern(uint8_t p) { g_trk.queued_pattern = (uint8_t)(p % TRK_PATTERNS_MAX); }
void trk_copy_track(void) { g_trk.clip_track = *cur_track(); g_trk.has_clip_track = 1u; }
void trk_paste_track(void) { if (!g_trk.has_clip_track) return; trk_save_undo(); *cur_track() = g_trk.clip_track; }
void trk_save_undo(void) { g_trk.undo_buf = *cur_song(); g_trk.has_undo = 1u; }
void trk_tool_undo(void) { if (!g_trk.has_undo) return; *cur_song() = g_trk.undo_buf; g_trk.has_undo = 0u; }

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

void trk_input_key(uint8_t key_idx, uint8_t is_down)
{
    trk_track_t *tr = cur_track();
    uint8_t raw_note = (uint8_t)(48 + g_trk.octave * 12 + (key_idx % 16u));
    uint8_t note = trk_snap_to_scale(raw_note, tr->root_note, tr->scale);
    uint8_t ch = tr->midi_ch & 0x0Fu;
    if (is_down) {
        trk_save_undo();
        uint8_t st_idx = g_trk.sel_step % TRK_MAX_STEPS;
        tr->steps[st_idx].note = note;
        tr->steps[st_idx].active = 1u;
        send_note_on(ch, note);
        g_trk.active_note[g_trk.sel_track] = note;
        g_trk.gate_samples_left[g_trk.sel_track] = 8820u;
    } else if (tr->type == TRK_TYPE_NOTE) send_note_off(ch, note);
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
    uint8_t p = prob_pct > 100u ? 100u : prob_pct;
    trk_save_undo();
    if (apply_all) {
        for (uint32_t i = 0; i < tr->length && i < TRK_MAX_STEPS; i++) tr->steps[i].probability = p;
    } else if (step_idx < TRK_MAX_STEPS) tr->steps[step_idx].probability = p;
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
    if (!p || len < sizeof(trk_song_file_t)) return 0;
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

size_t trk_serialize_song(uint8_t *dst, size_t max_len)
{
    trk_song_file_t *s = cur_song();
    if (!dst || max_len < sizeof(trk_song_file_t)) return 0;
    s->magic[0] = TRK_MAGIC_0; s->magic[1] = TRK_MAGIC_1; s->magic[2] = TRK_MAGIC_2; s->magic[3] = TRK_MAGIC_3;
    memcpy(dst, s, sizeof(trk_song_file_t));
    return sizeof(trk_song_file_t);
}

int trk_deserialize_song(const uint8_t *src, size_t len)
{
    if (!trk_validate_header(src, len)) return 0;
    trk_midi_panic();
    memcpy(cur_song(), src, sizeof(trk_song_file_t));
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

void trk_tool_arp(uint8_t chord_type)
{
    static const uint8_t CHORDS[5][4] = {
        {0, 4, 7, 12}, /* Major */
        {0, 3, 7, 12}, /* Minor */
        {0, 5, 7, 12}, /* Sus4 */
        {0, 4, 7, 10}, /* Dom7 */
        {0, 12, 24, 12} /* Octave */
    };
    trk_track_t *tr = &cur_pattern()->tracks[g_trk.sel_track];
    trk_save_undo();
    uint8_t base = (uint8_t)(60u + tr->root_note);
    const uint8_t *iv = CHORDS[chord_type % 5u];
    for (uint8_t i = 0; i < tr->length && i < TRK_MAX_STEPS; i++) {
        tr->steps[i].active = 1u;
        tr->steps[i].note = (uint8_t)(base + iv[i & 3u]);
        tr->steps[i].probability = 100u;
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
