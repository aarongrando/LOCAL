/* SPDX-License-Identifier: GPL-3.0-only */
/* Some V15 instruments still have settings at the beginning of the
 * otherwise empty sound area. Never erase that sector or program its
 * first page. Use the padding in the existing file instead. Keep the
 * same encoded streams, art, models, fonts and file boundaries.
 *
 * These eight sectors are the only ones that move. The temporary space
 * is in loader BSS, never on flash. Check the original package AND the
 * rearranged bytes against their respective layouts before any write. */
_Static_assert(SG_PRESERVE_BYTES == LL_PAGE && LL_SECTOR == 4096u &&
               LL_SPLIT == 0x4000u && SG_AMB_DIR == 0xdded0u, "LOCAL media layout");
#define LL_MIDDLE (0xce000u - LL_B + LL_SPLIT)
#define LL_END    (SG_AMB_BYTES - LL_SECTOR)
#define LL_GAP    64u
static uint8_t ll_first[LL_SPLIT], ll_middle[3*LL_SECTOR], ll_end[LL_SECTOR];
static unsigned ll_skip;

static uint8_t *ll_prepared(uint32_t i)
{
    if (!ll_skip) return 0;
    if (i < LL_SPLIT) return ll_first+i;
    if (i >= LL_MIDDLE && i < LL_MIDDLE+sizeof ll_middle) return ll_middle+(i-LL_MIDDLE);
    return i == LL_END ? ll_end : 0;
}
static int ll_layout(uint32_t offset, uint8_t *cur)
{
    ll_skip = 0;
    if (ldr_fread(LL_A, cur, LL_PAGE+LL_GAP)) return -1;
    /* This signature can only reserve space. Never count it as evidence
     * that LOCAL owns the page, the sector or anything after it. */
    if (ota_rd32(cur) != 0x55aaaa55u) return 0;
    /* Require a continuous blank interval across the page boundary.
     * A full page, a bare tag or a continuation is ambiguous. Keep
     * the entire interval erased, including on an interrupted retry. */
    if (ll_blank(cur+4, LL_PAGE-4) || !ll_blank(cur+LL_PAGE-16, 16+LL_GAP)) return -1;
    ll_skip = LL_PAGE;
    for (uint32_t i = 0; i < SG_AMB_BYTES; i += LL_SECTOR) {
        uint8_t *part = ll_prepared(i);
        if (part && ll_read_sector(offset+i, part)) return -1;
    }
    /* Keep each stream contiguous so playback needs no special case.
     * Tern and motor move together to the old chirp and platform area.
     * Chirp fits after the title. Platform and robin fit after page 0. */
    static uint8_t pair[0x0b41+0x10b1];
    memcpy(pair, ll_first, 0x0b41);
    memcpy(pair+0x0b41, ll_first+0x258f, 0x10b1);
    memcpy(ll_end+0x700, ll_middle+0xc94, 0x74b);
    memmove(ll_first+0x1beb, ll_first+0x0b41, 0x1a4e);
    memcpy(ll_first+LL_PAGE+LL_GAP, ll_middle+0x13df, 0x1aab);
    memcpy(ll_first, cur, LL_PAGE+LL_GAP);
    memset(ll_first+0x3639, 255, 0x3640-0x3639);
    memcpy(ll_middle+0xc94, pair, sizeof pair);
    memset(ll_middle+0x2886, 255, 0x2e8a-0x2886);

    uint8_t *dir = ll_end + SG_AMB_DIR % LL_SECTOR;
    ota_wr32(dir+16*SA_TERN,     0xcec94u);
    ota_wr32(dir+16*SA_ROBIN,    0x94bebu);
    ota_wr32(dir+16*SA_CHIRP,    0xdd700u);
    ota_wr32(dir+16*SA_PLATFORM, 0x93140u);
    ota_wr32(dir+16*SA_MOTOR,    0xcf7d5u);
    ota_wr32(ll_end+LL_SECTOR-12, SG_PRESERVE_ID);
    return 0;
}
