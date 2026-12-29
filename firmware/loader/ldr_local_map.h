/* SPDX-License-Identifier: GPL-3.0-only */
#ifndef LDR_LOCAL_MAP_H
#define LDR_LOCAL_MAP_H
#define LL_SECTOR   0x01000u
#define LL_PAGE     0x00100u
#define LL_SHARED   0x94000u
#ifdef LOCAL_RETURN_9386
#define LL_A        0x93000u
#define LL_SPLIT    0x04000u
#define LL_BYTES    SG_AMB_BYTES
#define LL_FILES    3u
#else
#define LL_A        LL_SHARED
#define LL_SPLIT    0x03000u
#define LL_BYTES    SG_MEDIA_BYTES
#define LL_FILES    4u
#endif
#define LL_B        0xB1000u
#define LL_SONGS    0xDE000u
#define LL_RECORD   0xE4F00u
#define LL_STAGE    0xE0000u
#define LL_INTENT   0xE4E80u    /* after the maximum loader (0xe4e20), before the record */
#define LL_STARTED  0xFEu       /* ordinary app replacement */
#define LL_MIGRATING 0xFDu      /* verified previous bank, before unmounting the old app */
/* The app ends at 0x93000. Only the separate 9386 return loader can
 * program anything in the following sector. Neither loader erases it. */
#define LDR_LOCAL_WRITE_OK(off,n) (FL_IN(off,n,0x4000u,0x93000u) || \
    FL_IN(off,n,LL_A,LL_A+LL_SPLIT) || FL_IN(off,n,LL_B,LL_SONGS) || \
    FL_IN(off,n,0xE4000u,0xE5000u))
#endif
