/* SPDX-License-Identifier: GPL-3.0-only */
#ifndef FM1_TRACKER_UI_H
#define FM1_TRACKER_UI_H

#include <stdint.h>
#include "tracker.h"

#define TRK_LCD_W 240
#define TRK_LCD_H 240

#define C_BG        0x2125u
#define C_SURF      0x31C7u
#define C_GRID_ALT  0x2966u
#define C_WHITE     0xFFFFu
#define C_SILVER    0x9D15u
#define C_DARK_INK  0x18C3u
#define C_ACCENT    0xAF7Fu
#define C_WARN_YEL  0xFFE0u
#define C_WARN_RED  0xF800u

enum {
    VIEW_TRACKER = 0,
    VIEW_TOOLS   = 1,
    VIEW_FILES   = 2,
    VIEW_HELP    = 3,
    VIEW_CHAIN   = 4,
    VIEW_PERFORM = 5
};

#define TRK_FLASH_SLOTS 32u

typedef struct {
    uint8_t view;
    uint8_t tool_sel;
    int16_t tool_val[32];
    uint8_t arp_dir;
    uint8_t chain_sel;
    uint8_t file_sel;
    uint8_t help_page;
    uint8_t screen_dimmed;
    uint8_t flash_slot_sel;
    int8_t loaded_slot[2];
    uint8_t confirm_save_mode;
    uint8_t confirm_target_slot;
    char confirm_name[9];
    uint8_t col_offset;
    char flash_names[TRK_FLASH_SLOTS][9];
    uint8_t flash_valid[TRK_FLASH_SLOTS];
    uint16_t flash_slot_kb[TRK_FLASH_SLOTS];
    uint8_t flash_used_pct;
    uint8_t flash_warn;
    char status_msg[32];
} trk_ui_state_t;

extern trk_ui_state_t g_trk_ui;

void trk_ui_init(void);
void trk_ui_render(uint16_t fb[TRK_LCD_H][TRK_LCD_W]);

#endif
