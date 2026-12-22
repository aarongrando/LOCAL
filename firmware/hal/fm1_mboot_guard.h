/* SPDX-License-Identifier: GPL-3.0-only */
/* Read-only checks before copying and executing the pre-BSS clock leaf.
 * WL82 debug.c programs two inclusive PC windows by writing their bounds;
 * C0's write slots have a separate enable mask. See also fm1_guard.h. */
#pragma once
#include <stdint.h>

#ifndef FM1_MBOOT_GUARD_READ
#define FM1_MBOOT_GUARD_READ(addr) (*(volatile const uint32_t *)(uintptr_t)(addr))
#endif

static inline int fm1_mboot_leaf_span(uintptr_t start, uintptr_t end)
{
    return start >= 0x01c08000u && start < end && end <= 0x01c20000u;
}

static inline int fm1_mboot_leaf_writable(uintptr_t start, uintptr_t end)
{
    if (!fm1_mboot_leaf_span(start, end)) return 0;
    /* The copy writes words and the following flushinv touches whole lines. */
    const uint32_t first = (uint32_t)start & ~31u;
    const uint32_t last = (uint32_t)(end - 1u) | 31u;
    const uint32_t enabled = FM1_MBOOT_GUARD_READ(0x01eee348u);
    if (enabled & ~0xffu) return 0;
    for (unsigned slot = 0; slot < 8; ++slot) {
        if (!(enabled & (1u << slot))) continue;
        const uint32_t low = FM1_MBOOT_GUARD_READ(0x01eee2c0u + 4u * slot);
        const uint32_t high = FM1_MBOOT_GUARD_READ(0x01eee280u + 4u * slot);
        if (low > high || (low <= last && first <= high)) return 0;
    }
    return 1;
}

static inline int fm1_mboot_leaf_executable(uintptr_t start, uintptr_t end)
{
    if (!fm1_mboot_leaf_span(start, end)) return 0;
    const uint32_t high0 = FM1_MBOOT_GUARD_READ(0x01eee380u);
    const uint32_t low0 = FM1_MBOOT_GUARD_READ(0x01eee384u);
    const uint32_t high1 = FM1_MBOOT_GUARD_READ(0x01eee388u);
    const uint32_t low1 = FM1_MBOOT_GUARD_READ(0x01eee38cu);
    /* Treat four zero limits as unprogrammed. Verify this cold-entry assumption per board.
     * DBG_MSG bit 12 reports CPU0 violations and cannot be relied on as a PC-window enable
     * bit. */
    if (!(low0 | high0 | low1 | high1)) return 1;
    if (low0 > high0 || low1 > high1) return 0;
    return (low0 <= start && end - 1u <= high0) ||
           (low1 <= start && end - 1u <= high1);
}
