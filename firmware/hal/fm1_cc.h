/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
/* FM1_INLINE: register helpers that must inline into their caller, so the
 * SFR access sequence (and its timing, in ISRs and IRQ-off sections) is the
 * one written at the call site; -Os would otherwise out-line a helper with
 * several callers. RAM-resident code (.ram_text) may only use these, never
 * a called helper (build.py checks .ram_text for calls). */
#pragma once

#define FM1_INLINE static inline __attribute__((always_inline))

/* Keep the result of one multiplication in a register for a rotate.
 * Otherwise the size pass can distribute the product over both shifts
 * and outline one of them. This barrier emits no instruction. */
FM1_INLINE unsigned fm1_keep_product(unsigned x)
{
    __asm__("" : "+r"(x));
    return x;
}
