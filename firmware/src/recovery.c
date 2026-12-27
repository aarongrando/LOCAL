/* SPDX-License-Identifier: GPL-3.0-only */
/* Origin: SLOOP (isod89), built on Felucca (Leo Kuroshita, Hügelton Instruments), by way of Dinghy (zvenson);
 * modified for JamesOS. GPL-3.0-only. See docs/legal/THIRD-PARTY-NOTICES.md. */
/* Application-level recovery, not a second firmware bank. The intact app's
 * startup, RAM flash driver and USB stack are still required. TIMER5, audio,
 * settings, samples, projects, editor and normal UI are never started here.
 * Both products identify flash at rescue entry, including early power-step failures. */
#include "../product.h"
static uint32_t recovery_last, recovery_fraction, recovery_usb_last;

static void recovery_poll(void)
{
    uint32_t now = fm1_ticks(), elapsed = now - recovery_last;
    recovery_last = now;
    /* Split before adding: also safe across the 32-bit TIMER4 wrap. */
    fm1_ms += elapsed / (1000u * FM1_TICKS_PER_US);
    recovery_fraction += elapsed % (1000u * FM1_TICKS_PER_US);
    fm1_ms += recovery_fraction / (1000u * FM1_TICKS_PER_US);
    recovery_fraction %= 1000u * FM1_TICKS_PER_US;
    fm1_wdt_feed();
    if (now - recovery_usb_last >= 500u * FM1_TICKS_PER_US) {
        recovery_usb_last = now;
        usb_poll();
    }
}

static void recovery_step(void)
{
    recovery_poll();
    usb_retry(fm1_ms);
    if (usb.uboot_req) {
        if (flash_worker_park()) return;
        usb_detach();
        fm1_delay_ms(30);
        bootguard_clear(&bootguard);
        fm1_enter_uboot();
        return;
    }
    ota_service();
    if (usb.ota_req) {
        usb.ota_req = 0;
        if (flash_ok) ota_session();         /* same validated updater as normal mode */
    }
}

static int recovery_key(void)
{
    uint32_t start = fm1_ticks();
    fm1_input_init();
    do {
        fm1_wdt_feed();
        fm1_input_scan();
    } while ((uint32_t)(fm1_ticks() - start) < 50u * 1000u * FM1_TICKS_PER_US);
    return bootguard_manual(fm1_in.buttons);
}

static void recovery_main(void)
{
    recovery_active = 1;
    bootguard.pending = 2;                   /* WDT/exception here falls back to ROM */
    recovery_last = recovery_usb_last = fm1_ticks();
    recovery_fraction = fm1_ms = 0;
    /* Detect here as power-step rescue precedes the normal SMK flash probe.
     * This is read-only: do not claim or erase project storage in rescue. */
    if (flash_worker_park() == 0) {
        uint8_t known = (uint8_t)fl_jedec_known(FL_FAR(fl_jedec_ram)());
        if (flash_worker_resume()) known = 0u;
        flash_ok = known;
    } else {
        flash_ok = 0u;
    }
    lcd_init();
    lcd_fill(0, 0, 240, 240, C_BLACK);
    draw_text_box(0, 64, 240, 2u, APP_NAME " USB RESCUE", C_WHITE, 1);
#ifdef BR_SIGNE
    if (fm1_start_note.rescue == FM1_START_RESCUE_LOCAL || fm1_start_note.rescue == FM1_START_RESCUE_SONGS) {
        draw_text_box(0, 96, 240, 2u, "CAN'T VERIFY", C_WHITE, 1);
        draw_text_box(0, 124, 240, 2u, !flash_ok ? "FM-1 STORAGE" :
            fm1_start_note.rescue == FM1_START_RESCUE_SONGS ? "SAVED SONGS" : "LOCATION SOUNDS", C_WHITE, 1);
        draw_text_box(0, 164, 240, 1u, "GJELLY.COM/LOCAL/INSTALL", C_WHITE, 1);
    } else
#endif
    {
        draw_text_box(0, 96, 240, 2u, "CONNECT USB", C_WHITE, 1);
        draw_text_box(0, 124, 240, 2u,
                      flash_ok ? "OPEN THE INSTALLER" : "UNKNOWN FLASH", C_WHITE, 1);
        draw_text_box(0, 164, 240, 2u, "AUDIO OFF", C_WHITE, 1);
    }
    {   /* why: one line of reason, one of codes, one of supply registers (start_note.h) */
        char why[40], codes[40], regs[40];
        fm1_start_note_lines(&fm1_start_note, why, codes, regs);
        draw_text_box(0, 192, 240, 1u, why, C_WHITE, 1);
        draw_text_box(0, 204, 240, 1u, codes, C_WHITE, 1);
        draw_text_box(0, 216, 240, 1u, regs, C_WHITE, 1);
    }
    lcd_sync();
    usb_start();
    for (;;) recovery_step();
}
