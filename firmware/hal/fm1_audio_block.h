/* SPDX-License-Identifier: GPL-3.0-only */
#ifndef FM1_AUDIO_BLOCK_H
#define FM1_AUDIO_BLOCK_H
#include "fm1_audio_rate.h"

/* The engine block: 256 frames on both products. Physical DMA geometry is
 * separate; all engine consumers include this header. */

#define BR_AUDIO_BLOCK_FRAMES 256u

#endif
