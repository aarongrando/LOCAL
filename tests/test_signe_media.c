/* SPDX-License-Identifier: GPL-3.0-only */
/* The actual device probe, with SPI and memory mapping modelled independently. */
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#define FL_FAR(name) name
static uint8_t flash[0x100000] __attribute__((aligned(4)));
static uint8_t spi[16];
static int reads, maps, fail, corrupt;
static unsigned checked;
static int fl_read_ram(uint32_t at, uint8_t *p, uint32_t n)
{
    assert(at == 0xddff0 && n == sizeof spi);
    ++reads;
    if (reads <= fail) return -1;
    memcpy(p, spi, sizeof spi);
    return 0;
}
/* Exercise the actual plain-window boundary and cache invalidation on
 * every probe. A transient failure must reread the models below it. */
#define FL_XIP(off) (0x02000000u+(off)-0x4000u)
static uint32_t SFCENC_CON, SFCENC_UNENC_L, SFCENC_UNENC_H;
static uint32_t irq_save(void) { return 42; }
static void irq_restore(uint32_t saved) { assert(saved==42); }
static void fl_csync(void) {}
static void fl_inval(uint32_t off, uint32_t n)
{
    assert(SFCENC_CON & 2u);
    assert(SFCENC_UNENC_L == FL_XIP(0x93000u) && SFCENC_UNENC_H >= FL_XIP(0xddfff));
    assert(off <= 0x92600u && off+n >= 0xde000u);
    ++maps;
}
#include "media-window.h"
static const uint8_t *fm1_xip_ptr(uint32_t off)
{
    assert(maps && (off == 0xddff0 || off == 0x94000 || off == 0xb1000 || off == 0x92600));
    return flash + off;
}
static uint32_t crc32(const uint8_t *p, uint32_t n)
{
    /* Exactly the three regions. The settings sector at 0x93000 is not ours to read. */
    uint32_t at = (uint32_t)(p-flash);
    if (at == 0x94000) { assert(n == 0x3000); checked |= 1; }
    else if (at == 0xb1000) { assert(n == 0x2cff0); checked |= 2; }
    else { assert(at == 0x92600 && n == 0x900); checked |= 4; }
    uint32_t c = ~0u;
    while (n--) {
        c ^= *p++;
        for (unsigned k = 0; k < 8; k++) c = (c >> 1) ^ ((c & 1) ? 0xedb88320u : 0);
    }
    return ~c ^ (maps <= corrupt);
}
#include "../firmware/src/signe_media_probe.h"
static void check(unsigned state, int attempts)
{
    reads = maps = 0; checked = 0;
    assert(sg_amb_boot() == (state == SA_VALID));
    assert(sg_amb_here() == (state == SA_VALID));
    assert(sg_amb_status() == state && reads == attempts);
    if (state == SA_VALID) assert(checked == 7);
}
int main(int argc, char **argv)
{
    _Static_assert(SG_AMB_BYTES == 0x31000 && SG_MEDIA_BYTES == 0x30000 &&
                   SG_SOUND_MODELS == 0x92600 && SG_SOUND_MODELS_BYTES == 0x900 &&
                   SG_AMB_DIR == 0xdded0 && SG_AMB_TAIL == 0xddff0, "LOCAL media layout");
    static uint8_t sector[0x1000];
    assert(argc == 2);
    FILE *file = fopen(argv[1], "rb");
    assert(file);
    assert(fread(sector, 1, sizeof sector, file) == sizeof sector);
    for (unsigned i = 0; i < sizeof sector; i++)
        assert((i >= 0x600 && i < 0xf00) || sector[i] == 0xff);
    memcpy(flash+SG_SOUND_MODELS, sector+0x600, SG_SOUND_MODELS_BYTES);
    for (unsigned i = 0; i < 0x1000; i++) flash[0x93000+i] = i*29;   /* somebody's settings */
    assert(fread(flash+0x94000, 1, 0x3000, file) == 0x3000);
    assert(fread(flash+0xb1000, 1, 0x2d000, file) == 0x2d000);
    assert(fgetc(file) == EOF && !fclose(file));
    memcpy(spi, flash+SG_AMB_TAIL, sizeof spi);
    check(SA_VALID, 1);
    fail = 2; check(SA_UNREAD, 2); assert(!maps);
    fail = 1; check(SA_VALID, 2); fail = 0;
    corrupt = 1; check(SA_VALID, 2); corrupt = 0;
    memset(spi, 0xff, sizeof spi); check(SA_BLANK, 2);
    memcpy(spi,"SGAW",4); check(SA_PENDING, 2);
    memset(spi,0,sizeof spi); check(SA_OTHER, 2);
    for (unsigned i = 4; i < 16; i += 4) {
        memcpy(spi, flash+SG_AMB_TAIL, sizeof spi);
        spi[i] ^= 2; check(SA_OLD, 2);
    }
    memcpy(spi, flash+SG_AMB_TAIL, sizeof spi);
    flash[SG_AMB_TAIL] ^= 1; check(SA_BAD_WINDOW, 2); flash[SG_AMB_TAIL] ^= 1;
    /* Both layouts used up to 9386 keep their models elsewhere. */
    static const uint32_t older[] = {0xaf142780u, 0x9eb97b63u};
    for (unsigned i = 0; i < 2; i++) {
        memcpy(spi+4, older+i, 4); check(SA_OLD, 2); assert(!maps);
    }
    memcpy(spi, flash+SG_AMB_TAIL, sizeof spi);
    const unsigned damage[] = {SG_SOUND_MODELS, SG_SOUND_MODELS+18*64,
        SG_SOUND_MODELS+SG_SOUND_MODELS_BYTES-1, 0x94000,0x96fff,0xb1000,0xcec94,0xdd700,
        SG_ART_0,SG_ART_1,SG_ART_2,
        SG_ART_3, SG_FONT_1, SG_TITLE, SG_AMB_DIR, SG_AMB_TAIL-1};
    for (unsigned i = 0; i < sizeof damage/sizeof *damage; i++) {
        flash[damage[i]] ^= 8;
        check(damage[i] < 0x93000 ? SA_BAD_MODELS : damage[i] < 0x97000 ? SA_BAD_A : SA_BAD_B, 2);
        flash[damage[i]] ^= 8;
    }
    check(SA_VALID, 1);
    puts("LOCAL startup: all ten media states, both regions, sound models, four pictures, font, title and directory, transient faults");
}
