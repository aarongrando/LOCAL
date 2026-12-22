/* SPDX-License-Identifier: GPL-3.0-only */
/* JamesOS text cell metrics.
 *
 * The width in pixels, at scale 1, of each printable character's cell; a
 * character advances by its cell plus a gap of one pixel, times the scale,
 * and sits in eight rows. These are the measures the screens were laid out
 * with. The letterforms themselves are Chakra Petch (james_font_hd.h,
 * drawn by gfx_hd_text.h), fitted inside these cells by tools/gen_hd_font.py,
 * which reads the table below. There is no bitmap font. */
#pragma once
#include <stdint.h>
static const uint8_t james_font_cell[95] = {
    3,1,3,5,5,8,5,1,3,3,5,5,2,3,1,5,   /* U+0020.. */
    5,5,5,5,5,5,5,5,5,5,1,2,5,3,5,5,   /* U+0030.. */
    5,5,5,5,5,5,5,5,5,5,5,5,5,6,5,5,   /* U+0040.. */
    5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,   /* U+0050.. */
    5,4,4,4,4,4,3,4,4,1,3,4,2,5,4,4,   /* U+0060.. */
    4,4,3,4,4,4,4,5,4,4,3,5,5,5,5,   /* U+0070.. */
};
/* Cell width of ch; 5 for anything outside printable ASCII. */
static uint32_t james_font_width(uint8_t ch)
{
    return ch >= 32u && ch <= 126u ? james_font_cell[ch - 32u] : 5u;
}
