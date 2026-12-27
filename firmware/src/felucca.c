#ifndef FELUCCA_FLASH
#define FELUCCA_FLASH 1
#endif
#ifndef FELUCCA_OTA
#define FELUCCA_OTA 1
#endif
#ifndef FELUCCA_OTA_DRYRUN
#define FELUCCA_OTA_DRYRUN 0
#endif
#ifndef FELUCCA_CDC
#define FELUCCA_CDC 0
#endif
#ifndef FELUCCA_UAC
#define FELUCCA_UAC 0
#endif
#ifndef FELUCCA_UAC_TONE
#define FELUCCA_UAC_TONE 0
#endif
#ifndef FELUCCA_UART
#define FELUCCA_UART 1
#endif
#ifndef FELUCCA_ID
#define FELUCCA_ID "FM-1_900"
#endif
#ifndef FELUCCA_VERSION
#define FELUCCA_VERSION "v2.5.1"
#endif

#include <stdint.h>
#include "fm1_time.h"
#include "fm1_sys.h"
#include "fm1_irq.h"
#include "fm1_guard.h"
#include "fm1_input.h"
#include "fm1_timer.h"
#include "fm1_audio.h"
#include "fm1_adc.h"
#include "fm1_lcd_hw.h"
#include "felucca_tables.h"

#include "libc.c"
#include "lcd.c"
#include "gfx.c"

#define RING_PUBLISH() __asm__ volatile("" ::: "memory")
static uint8_t fx_lowcut;
static uint8_t ui_prefs;

#include "panel.c"
#include "usb.c"
#if FELUCCA_UART
#include "midi_uart.c"
#endif
#include "tracker.c"
#include "tracker_ui.c"

static int16_t abuf[4];
#if FELUCCA_FLASH
#include "fm1_flash.h"
#include "storage_hw.c"
#include "storage.c"
#endif

#include "fm1_stubs.c"

#if FELUCCA_OTA
#include "ota.c"
#include "ota_hw.c"
#endif
#include "tracker_hw.c"
#include "main.c"
