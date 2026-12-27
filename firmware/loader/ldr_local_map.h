/* SPDX-License-Identifier: GPL-3.0-only */
#ifndef LDR_LOCAL_MAP_H
#define LDR_LOCAL_MAP_H
#define LL_A        0x93000u
#define LL_SPLIT    0x04000u
#define LL_B        0xB1000u
#define LL_SONGS    0xDE000u
#define LL_SECTOR   0x01000u
#define LL_PAGE     0x00100u
#define LL_RECORD   0xE4F00u
#define LL_STAGE 0xE0000u
#define LL_INTENT 0xE4E80u      /* after the maximum loader (0xe4e20), before the record */
#define LL_STARTED 0xFEu        /* one bit, written and checked before erasing any app byte */
/* Exclude JamesOS projects, the LOCAL journal, settings and all other data.
 * The only staging sector ever erased is the one with the update record. */
#define LDR_LOCAL_WRITE_OK(off,n) (FL_IN(off,n,0x4000u,LL_A) || \
    FL_IN(off,n,LL_A,LL_A+LL_SPLIT) || FL_IN(off,n,LL_B,LL_SONGS) || \
    FL_IN(off,n,0xE4000u,0xE5000u))
#endif
