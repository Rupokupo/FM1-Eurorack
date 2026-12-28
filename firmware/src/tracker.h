/* SPDX-License-Identifier: GPL-3.0-only */
/* M-VAVE FM-1 Renodlad Eurorack MIDI-Tracker (v7 - Pass 2) */
#ifndef FM1_TRACKER_H
#define FM1_TRACKER_H

#include <stdint.h>
#include <stddef.h>
#if defined(__PI32V2__)
static inline void *trk_memmove(void *dst, const void *src, size_t n) {
    uint8_t *d = (uint8_t *)dst; const uint8_t *s = (const uint8_t *)src;
    if (d < s) { while (n--) *d++ = *s++; }
    else if (d > s) { d += n; s += n; while (n--) *--d = *--s; }
    return dst;
}
static inline size_t trk_strlen(const char *s) { size_t n = 0; while (s && s[n]) n++; return n; }
static inline char *trk_strcpy(char *d, const char *s) { char *r = d; while ((*d++ = *s++)) {} return r; }
#else
#include <string.h>
#include <stdio.h>
#define trk_memmove memmove
#define trk_strlen strlen
#define trk_strcpy strcpy
#endif

#define TRK_MAX_TRACKS   16u
#define TRK_MAX_STEPS    128u
#define TRK_CHAIN_MAX    64u
#define TRK_PATTERNS_MAX 64u
#define TRK_MAGIC_0      'T'
#define TRK_MAGIC_1      'R'
#define TRK_MAGIC_2      'K'
#define TRK_MAGIC_3      '2'
#define TRK_NOTE_TIE     0xFEu

enum { TRK_TYPE_NOTE = 0, TRK_TYPE_TRIG = 1, TRK_TYPE_CLK = 2, TRK_TYPE_CVMOD = 3 };
enum { TRK_DIR_FWD = 0, TRK_DIR_REV = 1, TRK_DIR_PING = 2, TRK_DIR_RND = 3, TRK_DIR_COUNT = 4 };
enum {
    TRK_SCALE_CHROMATIC = 0, TRK_SCALE_MAJOR, TRK_SCALE_MINOR,
    TRK_SCALE_PENTATONIC, TRK_SCALE_DORIAN, TRK_SCALE_MIXOLYDIAN,
    TRK_SCALE_PHRYGIAN, TRK_SCALE_COUNT
};

enum { TRK_COND_ALWAYS=0, TRK_COND_1_2, TRK_COND_2_2, TRK_COND_1_4, TRK_COND_4_4, TRK_COND_1ST, TRK_COND_NOT_1ST, TRK_COND_FILL, TRK_COND_NOT_FILL, TRK_COND_PRE, TRK_COND_NOT_PRE, TRK_COND_COUNT };
typedef struct __attribute__((packed)) {
    uint32_t note : 7; uint32_t active : 1; uint32_t prob_2pct : 6; uint32_t tie : 1;
    uint32_t glide : 1; uint32_t ratchet : 3; uint32_t cc_mod : 2; uint32_t gate_q : 2;
    uint32_t delay : 3; uint32_t cond : 4; uint32_t accent : 2;
} trk_step_t;
#ifdef __cplusplus
static_assert(sizeof(trk_step_t) == 4, "trk_step_t must be 4 bytes");
#else
_Static_assert(sizeof(trk_step_t) == 4, "trk_step_t must be 4 bytes");
#endif

typedef struct {
    uint8_t type;
    uint8_t midi_ch;
    uint8_t length;
    uint8_t clk_div;
    uint8_t clk_note;
    uint8_t mute : 1;
    uint8_t play_dir : 2;
    uint8_t chord_mode : 3;
    uint8_t clk_reset : 1;
    uint8_t mod_mode : 2;
    uint8_t env_ad : 2;
    uint8_t arp_xy : 3;
    uint8_t cv_curve : 2;
    uint8_t trk_groove : 3;
    uint8_t rr_voices : 2;
    uint8_t root_note;
    uint8_t scale;
    uint8_t turing_lock;
    uint8_t pitch_follow;
    trk_step_t steps[TRK_MAX_STEPS];
} trk_track_t;

typedef struct { trk_track_t tracks[TRK_MAX_TRACKS]; } trk_pattern_t;
typedef struct { uint8_t pattern_idx; uint8_t repeats; } trk_chain_step_t;
typedef struct {
    char magic[4];
    char name[9];
    uint8_t active_tracks;
    uint16_t bpm;
    uint8_t swing;
    uint8_t send_midi_clock;
    uint8_t chain_len;
    uint8_t humanize;
    uint8_t prog_change[TRK_PATTERNS_MAX]; /* 0=OFF, 1..128 => PC 0..127 */
    uint16_t mute_scenes[8];
    int8_t clk_offset_ms;
    trk_chain_step_t chain[TRK_CHAIN_MAX];
#if !defined(__PI32V2__)
    trk_pattern_t patterns[TRK_PATTERNS_MAX];
#endif
} trk_song_file_t;

#if defined(__PI32V2__)
#define TRK_RLE_POOL_SIZE (96u * 1024u)
#endif

typedef struct {
    trk_song_file_t slot_a;
    #if !defined(__PI32V2__)
    trk_song_file_t slot_b;
#endif
    #if defined(__PI32V2__)
    trk_pattern_t undo_buf;
#else
    trk_song_file_t undo_buf;
#endif
    uint8_t has_undo;
    uint8_t active_slot;
    trk_track_t clip_track;
    uint8_t has_clip_track;
    trk_step_t clip_steps[TRK_MAX_STEPS];
    uint8_t clip_step_count;
    uint8_t sel_track;
    uint8_t sel_step;
    uint8_t sel_pattern;
    int8_t octave;
    uint8_t playing;
    uint32_t last_stop_ms;
    uint8_t chain_pos;
    uint8_t chain_rep_cnt;
    uint16_t chain_step_cnt;
    uint8_t chain_block_len[TRK_CHAIN_MAX];
    uint32_t step_sample_acc[TRK_MAX_TRACKS];
    uint16_t cur_step[TRK_MAX_TRACKS];
    uint16_t loop_cnt[TRK_MAX_TRACKS];
    uint32_t gate_samples_left[TRK_MAX_TRACKS];
    uint8_t active_note[TRK_MAX_TRACKS];
    uint8_t glide_state[TRK_MAX_TRACKS];
    uint8_t ratchet_rem[TRK_MAX_TRACKS];
    uint32_t ratchet_interval[TRK_MAX_TRACKS];
    uint32_t ratchet_acc[TRK_MAX_TRACKS];
    uint32_t delay_samples[TRK_MAX_TRACKS];
    uint32_t delay_step_len[TRK_MAX_TRACKS];
    uint8_t ext_clk_active;
    uint32_t ext_clk_last_ms;
    uint32_t ext_clk_pulses;
    uint32_t ext_clk_prev_pulse_ms;
    uint8_t momentary_fill;
    uint8_t queued_pattern;
    uint8_t prev_step_fired[TRK_MAX_TRACKS];
    int8_t ping_dir[TRK_MAX_TRACKS];
    uint8_t active_chord[TRK_MAX_TRACKS][3];
    uint16_t env_val[TRK_MAX_TRACKS];
    uint8_t env_last_cc[TRK_MAX_TRACKS];
    uint8_t cv_pol[TRK_MAX_TRACKS];
    uint8_t cv_slew[TRK_MAX_TRACKS];
    uint16_t cv_target[TRK_MAX_TRACKS];
    uint16_t cv_cur[TRK_MAX_TRACKS];
    uint16_t cv_last_tx[TRK_MAX_TRACKS];
    #if defined(__PI32V2__)
    trk_pattern_t pat_snap;
    uint8_t has_pat_snap;
    trk_pattern_t win_pats[3];
    uint8_t win_idx[3];
    uint8_t win_dirty[3];
    uint8_t rle_pool[TRK_RLE_POOL_SIZE];
    uint32_t rle_off[TRK_PATTERNS_MAX];
    uint16_t rle_len[TRK_PATTERNS_MAX];
    uint32_t rle_used;
#else
    trk_pattern_t pat_snap[TRK_PATTERNS_MAX];
    uint8_t has_pat_snap[TRK_PATTERNS_MAX];
#endif
    uint8_t step_rec;
    uint8_t c64_unlocked;
    uint8_t ui_theme;
    uint8_t konami_pos;
    uint8_t midi_thru;
    uint8_t ram_warn;
    uint8_t note_preview;
    uint8_t logic_op[TRK_MAX_TRACKS];
    uint8_t logic_src[TRK_MAX_TRACKS];
    uint8_t turing_scale_step;
    uint8_t macro_val;
    uint8_t step_vel[TRK_MAX_TRACKS][TRK_MAX_STEPS];
    uint8_t aftertouch_out[TRK_MAX_TRACKS];
    uint8_t morph_target_scene;
} trk_engine_t;

extern trk_engine_t g_trk;

#define TRK_CLK_DIV_COUNT 17u
uint8_t trk_step_clk_div(uint8_t cur_div, int dir);

void trk_hw_midi_send(uint8_t status, uint8_t d1, uint8_t d2);
void trk_hw_midi_realtime(uint8_t msg);
trk_pattern_t *trk_pat(trk_song_file_t *s, uint8_t p);
uint8_t trk_ram_usage_pct(void);
void trk_init(void);
void trk_play(void);
void trk_stop(uint32_t now_ms);
void trk_midi_panic(void);
void trk_tick(uint32_t samples, uint32_t sample_rate);
void trk_midi_rx_realtime(uint8_t status, uint32_t now_ms);

void trk_set_active_tracks(uint8_t count);
int trk_input_key(uint8_t key_idx, uint8_t is_down);
void trk_enter_tie(void);
void trk_switch_slot(uint8_t slot_idx);
void trk_copy_track(void);
void trk_paste_track(void);
void trk_copy_pattern(void);
void trk_paste_pattern(void);
void trk_queue_pattern(uint8_t pat_idx);
void trk_copy_block(uint8_t start_step, uint8_t count);
void trk_paste_block(uint8_t target_step);

void trk_save_undo(void);
void trk_tool_undo(void);
void trk_tool_transpose(int8_t semitones);
void trk_tool_rotate(int8_t dir);
void trk_tool_euclidean(uint8_t pulses, uint8_t steps, uint8_t note);
void trk_tool_fill(uint8_t repeat_div, uint8_t note);
void trk_tool_probability(uint8_t step_idx, uint8_t prob_pct, int apply_all);
uint8_t trk_snap_to_scale(uint8_t note, uint8_t root, uint8_t scale);
void trk_tool_ratchet(uint8_t step_idx, uint8_t count);
void trk_tool_swing(uint8_t swing_pct);
void trk_tool_reverse(void);
void trk_tool_invert(void);
void trk_tool_glide(uint8_t step_idx, uint8_t enable);

int trk_validate_header(const void *buf, size_t len);
int trk_next_version_name(const char *cur_name, char out_name[9]);
int trk_next_song_name(const char *cur_name, char out_name[9]);
size_t trk_serialize_song(uint8_t *dst, size_t max_len);
int trk_deserialize_song(const uint8_t *src, size_t len);

#ifdef EMU_TEST_MODE
int trk_run_emu_verification(const char *out_trk_path, const char *out_midi_log_path);
#endif


void trk_tool_gate(uint8_t step_idx, uint8_t pct);
void trk_tool_humanize(uint8_t amt);
void trk_tool_cc_mod(uint8_t step_idx, uint8_t level);
void trk_tool_arp_dir(uint8_t c, uint8_t d);
#define trk_tool_arp(c) trk_tool_arp_dir((c), 0u)
void trk_tool_clear(uint8_t pat);
void trk_tool_delay(uint8_t step_idx, uint8_t ticks);
void trk_tool_octavize(uint8_t mode);
void trk_tool_auto_lfo(uint8_t wave);
void trk_tool_prog_change(int16_t pc);
void trk_chain_edit(uint8_t pos, uint8_t pat_idx, uint8_t reps, uint8_t new_len);
void trk_chain_set_len(uint8_t pos, uint8_t steps);
void trk_tool_cond(uint8_t step_idx, uint8_t cond);
void trk_tool_accent(uint8_t step_idx, uint8_t acc);
void trk_tool_chain_preset(uint8_t mode);
void trk_tool_play_dir(uint8_t dir);
void trk_tool_turing(uint8_t lock_pct);
void trk_mute_scene_save(uint8_t scene_idx);
void trk_mute_scene_load(uint8_t scene_idx);
void trk_tool_chord_mode(uint8_t mode);
void trk_tool_clk_reset(uint8_t en);
void trk_tool_mod_mode(uint8_t m);
void trk_tool_env_ad(uint8_t m);
void trk_tool_preset(uint8_t id);
void trk_tool_clk_offset(int8_t ms);
void trk_tool_vel_groove(uint8_t style);
void trk_tool_cv_pol(uint8_t pol);
void trk_tool_cv_slew(uint8_t slew);
void trk_pattern_snapshot(void);
void trk_pattern_reload(void);
void trk_tool_step_rec(uint8_t en);
void trk_midi_rx_note(uint8_t note, uint8_t vel);
uint32_t trk_export_mid(uint8_t *dst, uint32_t max_len);
uint8_t trk_easter_egg_name(const char *name);
uint8_t trk_easter_egg_konami(uint8_t dir);
#endif /* FM1_TRACKER_H */
int trk_import_mid(const uint8_t *buf, size_t fsize);
void trk_step_cursor(int delta);
void trk_preview_cursor(void);
void trk_tool_logic(uint8_t op, uint8_t src_a, uint8_t src_b);
void trk_tool_macro(uint8_t val);
void trk_scene_randomize(void);
void trk_scene_morph_start(uint8_t scene_idx);
void trk_tool_velocity(uint8_t step, uint8_t vel);
const char* trk_load_demo_preset(uint8_t idx);
void trk_midi_thru(uint8_t status, uint8_t d1, uint8_t d2);
void trk_tool_pitch_follow(uint8_t src_track);
const char* trk_tool_rhythm_preset(uint8_t style);
