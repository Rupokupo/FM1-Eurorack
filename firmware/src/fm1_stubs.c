/* Minimal system stubs replacing the retired Felucca synth, audio, and UI engines */
#define BOOTGUARD_MAGIC 0x42474431u
#define DBG_MAGIC 0x464C4447u

struct { uint32_t magic, failed, pending; } bootguard __attribute__((section(".noinit")));
struct {
    uint32_t magic, boots, max_us, in_audio, timer_irqs, nested, ui_frames, prev_frames;
    uint8_t prev_stage, prev_page, prev_home, prev_rst, stage, page, home;
} felucca_dbg __attribute__((section(".noinit")));

static uint32_t t5_nested_ticks;
static uint8_t kb_boot_hold;
static uint8_t panic_req;

enum { PREF_ANIM_OFF = 1u };
static struct { uint8_t page, home, force, uboot; } ui;
static struct { uint32_t idle; } scrn;

static void scr_wake_now(void) {}
static void ui_message(const char *s) { (void)s; }
static void ui_leds(void) {}
static void settings_save(void) {}
static void settings_poll(void) {}
static void panel_setup(void) {}
static void usb_serial_apply(void) {}

static void persist_boot(void)
{
#if FELUCCA_FLASH
    uint32_t f = irq_save();
    flash_ok = FL_FAR(fl_jedec_ram)() == 0x856014u;
    irq_restore(f);
    if (!flash_ok)
        return;
    fl_plain_window_init();
#endif
}
void fm1_alnk0_irq(void) {}
