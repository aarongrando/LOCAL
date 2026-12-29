/* SPDX-License-Identifier: GPL-3.0-only */
/* The FM-1 needs both media regions, including the pictures and lettering,
 * and the sound models at the end of the program image.
 * Host renderers can still supply a sample file explicitly. */
#include "signe_ambience_map.h"
#ifdef SIGNE_HOST
static const uint8_t *sg_amb_flash;             /* the sample file, when a test or a render supplies it */
/* The host file has one sector for the models, then the two regions. The
 * settings sector at 0x93000 belongs to neither and is never in the file. */
static const uint8_t *sg_amb_ptr(uint32_t off)
{
    return sg_amb_flash+(off<0x93000u?off-0x92000u:
                         off<0x97000u?off-0x93000u:off-0xb1000u+0x4000u);
}
#else
static const uint8_t *sg_amb_ptr(uint32_t off) { return fm1_xip_ptr(off); }
#endif
/* The journal reads through SPI. The audio engine needs direct, cached
 * reads instead. Only enable these after the chip and bank are identified. */
enum { SA_UNREAD, SA_BLANK, SA_OTHER, SA_PENDING, SA_OLD, SA_BAD_WINDOW, SA_BAD_A, SA_BAD_B, SA_VALID,
       SA_BAD_MODELS };                         /* last, so USB keeps the older numbers */
static unsigned sg_amb_tag(const uint32_t *tail)
{
    if(tail[0]==0x57414753u) return SA_PENDING;
    if((tail[0]&tail[1]&tail[2]&tail[3])==0xffffffffu) return SA_BLANK;
    if(tail[0]!=0x4d414753u) return SA_OTHER;
    return tail[1]==SG_AMB_ID &&
        tail[2]==SA_ITEMS && tail[3]==SG_AMB_DIR?SA_VALID:SA_OLD;
}
#ifdef SIGNE_HOST
static unsigned sg_amb_status(void)
{
    return sg_amb_flash?sg_amb_tag((const uint32_t *)sg_amb_ptr(SG_AMB_TAIL)):SA_UNREAD;
}
#else
static uint8_t sg_amb_bank;
static unsigned sg_amb_status(void) { return sg_amb_bank; }
/* Once at boot with the worker parked and before audio starts. The
 * signature is read through SPI, independently of the memory mapping.
 * Validate both regions, including the sample directory, and the models
 * before decoding. The models are below the plain window, so they are read
 * decrypted, like the program. */
static void sg_amb_probe(void)
{
    uint32_t tail[4];
    sg_amb_bank=SA_UNREAD;
    if(FL_FAR(fl_read_ram)(SG_AMB_TAIL,(uint8_t *)tail,sizeof tail)) return;
    sg_amb_bank=sg_amb_tag(tail);
    if(sg_amb_bank!=SA_VALID) return;
    fl_plain_window_init();
    if(memcmp(tail,sg_amb_ptr(SG_AMB_TAIL),sizeof tail))
        sg_amb_bank=SA_BAD_WINDOW;
    else if(FL_FAR(crc32)(sg_amb_ptr(0x94000u),0x3000u)!=SG_AMB_CRC_A)
        sg_amb_bank=SA_BAD_A;
    else if(FL_FAR(crc32)(sg_amb_ptr(0xb1000u),SG_AMB_TAIL-0xb1000u)!=SG_AMB_CRC_B)
        sg_amb_bank=SA_BAD_B;
    else if(FL_FAR(crc32)(sg_amb_ptr(SG_SOUND_MODELS),SG_SOUND_MODELS_BYTES)!=SG_SOUND_MODELS_CRC)
        sg_amb_bank=SA_BAD_MODELS;
}
static int sg_amb_boot(void)
{
    /* Retry a failed read once without touching flash. Never enable the
     * instrument on a label alone, or on the result of a previous probe. */
    sg_amb_probe();
    if(sg_amb_bank!=SA_VALID) sg_amb_probe();
    return sg_amb_bank==SA_VALID;
}
#endif
static int sg_amb_here(void) { return sg_amb_status()==SA_VALID; }
