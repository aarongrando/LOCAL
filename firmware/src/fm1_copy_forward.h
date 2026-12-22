/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
#ifndef FM1_COPY_FORWARD_H
#define FM1_COPY_FORWARD_H

#include <stddef.h>
#include <stdint.h>

/* Ordinary RAM only, as required by these non-volatile libc interfaces.
 * Never form an unaligned word access or read outside the requested span. */
typedef uint32_t fm1_alias_word_t __attribute__((__may_alias__));
static void fm1_copy_forward(unsigned char *p, const unsigned char *q, size_t n)
{
    if (n >= 16u && (((uintptr_t)p ^ (uintptr_t)q) & 3u) == 0u) {
        while ((uintptr_t)p & 3u) { *p++ = *q++; --n; }
        fm1_alias_word_t *w = (fm1_alias_word_t *)p;
        const fm1_alias_word_t *v = (const fm1_alias_word_t *)q;
        while (n >= 16u) {
            w[0] = v[0]; w[1] = v[1]; w[2] = v[2]; w[3] = v[3];
            w += 4; v += 4; n -= 16u;
        }
        while (n >= 4u) { *w++ = *v++; n -= 4u; }
        p = (unsigned char *)w; q = (const unsigned char *)v;
    }
    while (n--) *p++ = *q++;
}
#endif
