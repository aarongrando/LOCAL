/* SPDX-License-Identifier: GPL-3.0-only */
/* AC791N runtime clock switch. Register values come from the observed
 * JamesOS source-7 boot profile and m-bootloader's source-6 profile. No PLL0,
 * main-clock mux (CLK_CON0), divider, peripheral-clock, flash, or regulator
 * register is written here.
 * Caller: qualify supply, park CPU1, mask IRQs, arm the watchdog, commit the
 * retained attempt record and copy this leaf to executable SRAM before entry.
 * TIMER4 must be free-running at 24 MHz. All waits and readbacks after the
 * first clock-source write stay in RAM, including the failure path. */
#pragma once
#include <stdint.h>

enum {
    MBC_DIV = 0x10008u, MBC_MUX = 0x1000cu, MBC_SOURCE = 0x10014u,
    MBC_T4_CTL = 0x10800u, MBC_T4_CNT = 0x10804u, MBC_T4_PERIOD = 0x10808u,
    MBC_PLL0_CTL = 0x119a0u, MBC_PLL0_CONFIG = 0x119a4u,
    MBC_PLL1_CTL = 0x119a8u, MBC_PLL1_CONFIG = 0x119acu,
    MBC_SFC_CTL = 0x40200u, MBC_SFC_DIV = 0x40204u, MBC_CACHE_CTL = 0x1eee008u
};

#ifndef FM1_MBOOT_CLOCK_HOST
#define MBC_READ(address) (*(volatile uint32_t *)(uintptr_t)(address))
#define MBC_WRITE(address, value) (MBC_READ(address) = (value))
#define MBC_SYNC() __asm__ volatile("csync" ::: "memory")
/* The watchdog returns to the bootloader. Returning through XIP here would
 * trust the very clock/flash path whose qualification just failed. */
#define MBC_HALT() do { for (;;) __asm__ volatile("" ::: "memory"); } while (0)
#define MBC_RAM_LEAF __attribute__((section(".mboot_clock"), used, noinline))
#endif
#define MBC_INLINE static inline __attribute__((always_inline))

MBC_INLINE int fm1_mboot_clock_is_360(void)
{
    return MBC_READ(MBC_DIV) == 0x00010200u && MBC_READ(MBC_MUX) == 0x1c1u &&
           (MBC_READ(MBC_SOURCE) & 0xffu) == 6u &&
           MBC_READ(MBC_PLL1_CTL) == 0x0940022bu && MBC_READ(MBC_PLL1_CONFIG) == 0x0750310cu &&
           MBC_READ(MBC_PLL0_CTL) == 0x45400203u && MBC_READ(MBC_PLL0_CONFIG) == 0x3f503026u &&
           MBC_READ(MBC_SFC_DIV) == 1u;
}

MBC_INLINE int mbc_wait_ticks(uint32_t ticks)
{
    uint32_t start = MBC_READ(MBC_T4_CNT);
    for (uint32_t tries = 0; tries < 250000u; ++tries)
        if ((uint32_t)(MBC_READ(MBC_T4_CNT) - start) >= ticks) return 1;
    return 0;
}

MBC_INLINE void mbc_write_checked(uint32_t address, uint32_t value)
{
    MBC_WRITE(address, value);
    MBC_SYNC();
    if (MBC_READ(address) != value) MBC_HALT();
}

static MBC_RAM_LEAF int fm1_mboot_clock_switch_ram(void)
{
    if (!fm1_mboot_clock_is_360() ||
        (MBC_READ(MBC_T4_CTL) & 0xffu) != 9u || MBC_READ(MBC_T4_PERIOD) != UINT32_MAX ||
        !mbc_wait_ticks(24u)) return 0;

    /* XIP may have prefetched the caller. Let outstanding work drain before
     * changing the clock that serves the serial flash controller. */
    uint32_t tries = 250000u;
    while (!(MBC_READ(MBC_CACHE_CTL) & 0x4000u) || (MBC_READ(MBC_SFC_CTL) & 0x80000000u))
        if (!--tries) return 0;

    uint32_t source = MBC_READ(MBC_SOURCE);
    if ((source & 0xffu) != 6u) return 0;
    uint32_t target_source = (source & ~0xffu) | 7u;
    /* Never write CLK_CON0 (MBC_MUX). Selecting the crystal there (0x1c1 -> 0x101) can halt
     * the CPU before the next instruction on an FM-1 with m-bootloader 2.4 and flash
     * 0x856014. Park on the main PLL at CLK_CON2 low byte 0x40, the tap used by
     * m-bootloader's hal_clock_b. USB also depends on this PLL. Retune PLL1, then select
     * source 7 for 396 MHz. Keep the bus dividers at 0x00010200 throughout. */
    uint32_t park_source = (source & ~0xffu) | 0x40u;
    mbc_write_checked(MBC_SOURCE, park_source);
    if (!mbc_wait_ticks(20u * 24u)) MBC_HALT();
    mbc_write_checked(MBC_PLL1_CTL, 0x09400228u);     /* PLL1 stopped */
    mbc_write_checked(MBC_PLL1_CONFIG, 0x075030c4u);  /* 2 MHz * 198 */
    mbc_write_checked(MBC_PLL1_CTL, 0x09400229u);     /* enable */
    if (!mbc_wait_ticks(100u * 24u)) MBC_HALT();
    mbc_write_checked(MBC_PLL1_CTL, 0x0940022bu);     /* run; allow settling */
    if (!mbc_wait_ticks(900u * 24u)) MBC_HALT();
    mbc_write_checked(MBC_SOURCE, target_source);     /* source 7: direct PLL1 */
    if (!mbc_wait_ticks(20u * 24u) ||
        MBC_READ(MBC_PLL1_CONFIG) != 0x075030c4u || MBC_READ(MBC_PLL1_CTL) != 0x0940022bu ||
        MBC_READ(MBC_SOURCE) != target_source || MBC_READ(MBC_MUX) != 0x1c1u ||
        MBC_READ(MBC_DIV) != 0x00010200u || MBC_READ(MBC_SFC_DIV) != 1u)
        MBC_HALT();
    return 1;
}
#undef MBC_INLINE
