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
static int fl_read_ram(uint32_t at, uint8_t *p, uint32_t n)
{
    assert(at == 0xddff0 && n == sizeof spi);
    ++reads;
    if (reads <= fail) return -1;
    memcpy(p, spi, sizeof spi);
    return 0;
}
static void fl_plain_window_init(void) { ++maps; }
static const uint8_t *fm1_xip_ptr(uint32_t off)
{
    assert(maps && (off == 0xddff0 || off == 0x93000 || off == 0xb1000));
    return flash + off;
}
static uint32_t crc32(const uint8_t *p, uint32_t n)
{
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
    reads = maps = 0;
    assert(sg_amb_boot() == (state == SA_VALID));
    assert(sg_amb_here() == (state == SA_VALID));
    assert(sg_amb_status() == state && reads == attempts);
}
int main(int argc, char **argv)
{
    int keep = argc == 3 && !strcmp(argv[2],"--preserved");
    assert(argc == 2 || keep);
    FILE *file = fopen(argv[1], "rb");
    assert(file);
    assert(fread(flash+0x93000, 1, 0x4000, file) == 0x4000);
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
    uint32_t expected = keep ? SG_PRESERVE_ID : SG_AMB_ID;
    assert(!memcmp(spi+4, &expected, sizeof expected));
    if (keep) {
        flash[0x93000] ^= 1; flash[0x930ff] ^= 2; check(SA_VALID, 1);
        uint32_t other = SG_AMB_ID;
        memcpy(spi+4, &other, sizeof other);
        check(SA_BAD_WINDOW, 2);
        memcpy(spi+4, &expected, sizeof expected);
    }
    const unsigned damage[] = {keep ? 0x93100u : 0x93000u,0x96fff,0xb1000,0xcec94,0xdd700,
        SG_ART_0,SG_ART_1,SG_ART_2,
        SG_ART_3, SG_FONT_1, SG_TITLE, SG_AMB_DIR, SG_AMB_TAIL-1};
    for (unsigned i = 0; i < sizeof damage/sizeof *damage; i++) {
        flash[damage[i]] ^= 8;
        check(damage[i] < 0x97000 ? SA_BAD_A : SA_BAD_B, 2);
        flash[damage[i]] ^= 8;
    }
    check(SA_VALID, 1);
    puts("LOCAL startup: all nine media states, both regions, four pictures, font, title and directory, transient faults");
}
