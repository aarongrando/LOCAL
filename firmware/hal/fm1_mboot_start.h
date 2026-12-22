/* SPDX-License-Identifier: GPL-3.0-only */
/* Early boot only. Called after the retained supply intent is verified,
 * with CPU1 held, IRQs masked and the watchdog armed. */
#pragma once
#include "fm1_mboot_rails.h"

#ifndef FM1_MBOOT_START_HOST_MODEL
#include "fm1_mboot_clock_ram.h"
#include "fm1_mboot_guard.h"
static int fm1_mboot_cache_idle(void)
{
    for (uint32_t polls = 0; polls != 250000u; ++polls)
        if (CACHE_CON & 0x4000u) return 1;
    return 0;
}

static int fm1_mboot_load_leaf(void)
{
    extern uint32_t _data_load[], _data_start[], _mboot_clock_end[];
    uintptr_t start = (uintptr_t)_data_start, end = (uintptr_t)_mboot_clock_end;
    const volatile uint32_t *src = _data_load;
    volatile uint32_t *dst = _data_start;
    /* Word-aligned, resident at the start of .data. Link and boot both
     * check the bounds before this pre-BSS copy. */
    if (start != 0x01c08000u ||
        end <= start || end > 0x01c20000u || ((start | end) & 3u)) return 0;
    if (!fm1_mboot_leaf_writable(start, end) || !fm1_mboot_leaf_executable(start, end))
        return 0;
    for (size_t i = 0; i < (end - start) / 4u; ++i) dst[i] = src[i];
    fl_csync();
    if (!fm1_mboot_cache_idle()) return 0;
    for (uintptr_t line = start; line < end; line += 32u) {
        __asm__ volatile("csync\n\tflushinv [%0]\n\tcsync" :: "r"(line) : "memory");
        if (!fm1_mboot_cache_idle()) return 0;
    }
    for (size_t i = 0; i < (end - start) / 4u; ++i)
        if (dst[i] != src[i]) return 0;
    return 1;
}
#endif

/* One gate covers 131072 crystal cycles. With HSB /2 and LSB /3 the
 * expected raw counts are exact. Check the raw count as well as the
 * scaled result, so an overflowing conversion cannot pass. */
static int fm1_mboot_measured(uint32_t mhz)
{
    uint32_t lsb, sys, count;
    const uint32_t expected = mhz == 360u ? 327680u : 360448u;
    if (fm1_clock_measure_once_target(&lsb, &sys, &count) != FM1_CM_OK) return 0;
    return count >= expected - expected / 100u && count <= expected + expected / 100u &&
           sys >= mhz * 990000u && sys <= mhz * 1010000u;
}

static uint32_t fm1_mboot_before_supply(const fm1_vp_io_t *io, uint32_t source,
                                        uint32_t *writes)
{
    fm1_vp_report_t ramp;
    uint32_t rc = fm1_vp_guard(io);
    *writes = 0;
    if (rc != FM1_VP_OK) return rc;
    if (!io->timer_ready(io->ctx)) return FM1_VP_WAIT_ERROR;
    if (source == 6u) {
        if (!fm1_mboot_clock_is_360() || !fm1_mboot_measured(360u))
            return FM1_VP_INELIGIBLE;
        if (!fm1_mboot_load_leaf()) return FM1_VP_READBACK_ERROR;
        rc = fm1_mboot_prepare_rails(io, &ramp);
        *writes = ramp.write_count;
        if (rc != FM1_VP_OK) return rc;
        rc = fm1_vp_guard(io);
        if (rc != FM1_VP_OK) return rc;
        if (!FL_FAR(fm1_mboot_clock_switch_ram)()) return FM1_VP_INELIGIBLE;
        ++*writes; /* A completed clock switch makes a subsequent failure sticky. */
    } else if (source != 7u) return FM1_VP_INELIGIBLE;
    if (!fm1_vp_target_clock_ok() || !fm1_mboot_measured(396u)) return FM1_VP_INELIGIBLE;
    return FM1_VP_OK;
}
