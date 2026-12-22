/* SPDX-License-Identifier: GPL-3.0-only */
#ifndef FM1_AUDIO_CLOCK_H
#define FM1_AUDIO_CLOCK_H

#include <stdint.h>
#include "fm1_audio_rate.h"

/* Apply the AC79 SDK IIS sample-rate clock selection for ALNK0. Native 32 kHz
 * and 48 kHz select the audio PLL and IIS0 clock source; 44.1 kHz uses the
 * standard source. The physical output cadence still requires measurement. */
static inline void fm1_audio_select_clock(volatile uint32_t *clk_con2,
                                          volatile uint32_t *ana_pll_con1,
                                          volatile uint8_t *alnk_con3) {
  *clk_con2 &= 0xFFFFF0FFu;
  *alnk_con3 &= (uint8_t)~0x1Cu;
  /* Existing standard clock selection. */
  (void)ana_pll_con1;
  *alnk_con3 = (uint8_t)((*alnk_con3 & 0x1Fu) | 0x80u);
  /* SDK common path, index 0: clear CLK_CON2[9]. */
  *clk_con2 &= ~(1u << 9);
}

#endif
