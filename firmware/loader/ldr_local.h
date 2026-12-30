/* SPDX-License-Identifier: GPL-3.0-only */
/* LOCAL on FM-1. For a fresh install verify the media before touching
 * the app. When replacing a known bank, durably record the transition
 * and unmount the old app first. Publish the mount header last. */
#include "ldr_local_map.h"
#include "ldr_local_history.h"
#include "../src/signe_ambience_map.h"
#include "../src/signe_preserved_map.h"
#include "../src/signe_store_format.h"

#ifdef LOCAL_RETURN_9386
#define LL_TARGET_ID SG_PREVIOUS_ID
#define LL_CRC_A SG_PREVIOUS_CRC_A
#define LL_CRC_B SG_PREVIOUS_CRC_B
#else
#define LL_TARGET_ID SG_AMB_ID
#define LL_CRC_A SG_AMB_CRC_A
#define LL_CRC_B SG_AMB_CRC_B
_Static_assert(SG_SOUND_MODELS >= LDR_APP_HI - LL_SECTOR &&
               SG_SOUND_MODELS + SG_SOUND_MODELS_BYTES <= LDR_APP_HI,
               "LOCAL models must be in the last sector of the program image");
#endif

#define LDR_LOCAL_REFUSED (-15) /* old app still in place; restart without a success frame */
#define LL_RETRY (-16)          /* keep the update record; the entire pass is repeatable */
_Static_assert(LDR_APP_HI == 0x93000u && LL_A + LL_SPLIT == 0x97000u &&
               LL_B + LL_BYTES - LL_SPLIT == LL_SONGS &&
               SG_AMB_TAIL + 16u == LL_SONGS && LL_SONGS + SG_ENTRY * SG_ENTRIES == LL_STAGE,
               "LOCAL media must avoid both song stores");
_Static_assert(LL_INTENT >= LL_STAGE + 32u + 0x5000u - 0x200u && LL_INTENT < LL_RECORD,
               "LOCAL intent must not overlap staged loader or record");

static uint32_t ll_media_at(uint32_t i)
{
    return i < LL_SPLIT ? LL_A + i : LL_B + i - LL_SPLIT;
}
static int ll_blank(const uint8_t *p, uint32_t n)
{
    while (n--) if (*p++ != 0xFFu) return 0;
    return 1;
}
static uint32_t ll_crc(uint32_t c, const uint8_t *p, uint32_t n)
{
    c = ~c;
    while (n--) {
        c ^= *p++;
        for (unsigned k = 0; k < 8u; ++k) c = (c >> 1) ^ ((c & 1u) ? 0xEDB88320u : 0u);
    }
    return ~c;
}
/* The first stage erases all five staging sectors and verifies its record.
 * A partial app never gets a rollback just because the next file is bad. */
static int ll_record(uint8_t *intent)
{
    uint8_t r[80];
    return !ldr_fread(LL_RECORD, r, sizeof r) && ota_rd16(r) &&
           ota_rd16(r) == ota_crc16(r+2, 78, 0) && ota_rd16(r+6) == 0x5441u &&
           ota_rd32(r+72) == LL_STAGE && !ldr_fread(LL_INTENT, intent, 1) &&
           (*intent == 0xFFu || *intent == LL_STARTED || *intent == LL_MIGRATING);
}
static int ll_finish(int success)
{
    uint8_t state, record[80];
    if (!ll_record(&state) || (success ? state == 0xFFu : state != 0xFFu)) return LL_RETRY;
    if (ldr_erase(LL_RECORD & ~(LL_SECTOR-1u)) || ldr_fread(LL_RECORD, record, sizeof record) ||
        !ll_blank(record, sizeof record)) return LL_RETRY;
    ldr_record_clear();
    return success ? 0 : LDR_LOCAL_REFUSED;
}
static int ll_song_space(uint8_t *p)
{
    sg_scan scan = {0};
    int ours = 0;
    for (unsigned i = 0; i < SG_ENTRIES; ++i) {
        if (ldr_fread(LL_SONGS+i*SG_ENTRY, p, SG_ENTRY)) return 0;
        if (ll_blank(p, SG_ENTRY)) continue;
        uint32_t magic = ota_rd32(p), format = ota_rd32(p+4), done = ota_rd32(p+SG_ENTRY-4);
        ours |= sg_trace(magic, done);
        if (sg_known_format(magic, format)) {
            if (sg_draft(done)) continue;
            uint32_t crc = ota_rd32(p+12);
            for (unsigned j = 12; j < 16; j++) p[j] = 0;
            if (sg_published(done, format) && ll_crc(0, p, SG_ENTRY-4) == crc) {
                sg_consider(&scan, i, format, ota_rd32(p+8), done);
                continue;
            }
        } else if (sg_torn_header(p, magic, format)) continue;
        scan.bad |= 1u << (i/SG_PER_SECTOR);
    }
    /* Another firmware's data stays put. LOCAL starts without saving. */
#ifdef LOCAL_RETURN_9386
    ours = 1;  /* 9386 itself would refuse to start over it */
#endif
    return !ours || sg_admissible(&scan);
}
static int ll_read_sector(uint32_t off, uint8_t *p)
{
    for (unsigned i = 0; i < LL_SECTOR; i += 512u)
        if (ota_read(off+i, p+i, 512u)) return -1;
    return 0;
}
#ifdef LOCAL_RETURN_9386
#include "ldr_local_layout.h"
#else
#define ll_skip 0u
#define LL_GAP 0u
static const uint8_t *ll_prepared(uint32_t i) { (void)i; return 0; }
#endif
static int ll_tail(const uint8_t *p, uint32_t id)
{
    return ota_rd32(p) == 0x4D414753u && ota_rd32(p+4) == id &&
           ota_rd32(p+8) == SA_ITEMS && ota_rd32(p+12) == SG_AMB_DIR;
}
/* The host can resend different bytes on a retry. Pin each sector to
 * the checked first pass before programming it, then verify the flash. */
static uint32_t ll_app_crc[LDR_APP_HI/LL_SECTOR], ll_media_crc[LL_BYTES/LL_SECTOR];
/* Every differing page must be proven safe before writing the first.
 * A NOR write can only clear bits. Permit one interrupted page, with
 * corroborating target bytes. A lone compatible byte is not ownership. */
static int ll_compatible(const uint8_t *cur, const uint8_t *want)
{
    for (unsigned j = 0; j < LL_PAGE; ++j)
        if ((cur[j] & want[j]) != want[j]) return 0;
    return 1;
}
static int ll_legacy_page(const uint8_t *p)
{
    /* The entire last page left by the older 904 updater, not just its tag. */
    return ll_blank(p, LL_PAGE-16) && ota_memeq(p+LL_PAGE-16, (const uint8_t *)"SGAW", 4) &&
           !ota_rd32(p+LL_PAGE-12) && !ota_rd32(p+LL_PAGE-8) && !ota_rd32(p+LL_PAGE-4);
}
/* A cut during the very first page leaves no neighbouring data to
 * corroborate it. Only accept an exact prefix at byte zero with the
 * entire remainder erased. This never authorizes an erase. */
static int ll_first_prefix(const uint8_t *cur, const uint8_t *want)
{
    uint32_t n = 0;
    while (n < LL_PAGE && cur[n] == want[n]) ++n;
    return n && ll_blank(cur+n, LL_PAGE-n);
}
/* An interrupted sector erase can only turn zeros into ones. A repair
 * of a one-bit fault can therefore leave at most one unexpected zero.
 * A legacy marker has its own exact layout before its erase. */
static int ll_erasing_legacy(const uint8_t *cur)
{
    if (!ll_blank(cur, LL_SECTOR-16)) return 0;
    for (unsigned i = 0; i < 4; ++i)
        if ((cur[LL_SECTOR-16+i] & "SGAW"[i]) != "SGAW"[i]) return 0;
    return 1;
}
static uint32_t ll_repair, ll_prior_crc[LL_BYTES/LL_SECTOR];
#ifndef LOCAL_RETURN_9386
/* M-Flasher can leave its new app in rescue after erasing a run of
 * sectors, then writing only part of it. Account for EVERY nonblank
 * block against the same predecessor or the incoming file. A single
 * foreign byte anywhere in a block invalidates it. */
static uint8_t ll_stock[LL_BYTES/LL_SECTOR];
static unsigned ll_stock_blocks(unsigned k, const uint8_t *cur, const uint8_t *want)
{
    unsigned ok = 3;
    for (unsigned j = 0; ok && j < LL_SECTOR; j += 512) {
        if (ll_blank(cur+j, 512) || ota_memeq(cur+j, want+j, 512)) continue;
        uint32_t crc = ll_crc(0, cur+j, 512);
        if (crc != ll_blocks[ll_block_index[k]][j/512]) ok &= ~1u;
        if (crc != ll_blocks[ll_block_index[k+48]][j/512]) ok &= ~2u;
    }
    return ok;
}
#endif
/* Require the complete predecessor unless the entire new program is
 * already present (M-Flasher). After a recorded transition, only the
 * first incomplete sector may be mid-erase/program. All later sectors
 * must still be accounted for, even on a second power cut. */
static int ll_migration(uint8_t state, uint8_t *cur)
{
    const uint32_t *old = ll_previous;
    const unsigned first = (LL_SHARED-LL_A)/LL_SECTOR;
    if (state == LL_STARTED) return 0;
#ifdef LOCAL_RETURN_9386
    (void)cur;
#else
    if (ldr_fread(0x93000u, cur, LL_SECTOR)) return -1;
    if (ll_crc(0, cur, LL_SECTOR) != LL_PREVIOUS_FIRST) {
        if (ota_rd32(cur) != 0x55aaaa55u ||
            ll_crc(0, cur+LL_PAGE, LL_SECTOR-LL_PAGE) != LL_SETTINGS_FIRST)
            return state == LL_MIGRATING ? -1 : 0;
        old = ll_settings;
    }
#endif
    unsigned k = first;
    if (state == LL_MIGRATING) {
        while (k < LL_BYTES/LL_SECTOR && ll_prior_crc[k] == ll_media_crc[k]) ++k;
        if (k < LL_BYTES/LL_SECTOR) ++k;
    }
    for (; k < LL_BYTES/LL_SECTOR; ++k) {
        if (ll_prior_crc[k] == old[k-first]) continue;
#ifndef LOCAL_RETURN_9386
        if (ll_stock[k] & (old == ll_previous ? 1u : 2u)) continue;
#endif
        return state == LL_MIGRATING ? -1 : 0;
    }
    return 1;
}

static int ll_preflight(const uint8_t *hdr, uint8_t *p, uint8_t *cur, uint8_t state)
{
    const uint8_t *app = hdr+0x40, *ota = app+0x50, *media = ota+0x50;
    uint32_t total = ota_rd32(hdr+4), base = ota_rd32(app+8), length = ota_rd32(ota+12);
    uint32_t offset = ota_rd32(media+8), loader = ota_rd32(ota+8);
    if (ota_rd16(hdr+8) != LL_FILES || ota_rd16(app) || ota_rd16(ota) != 100u || ota_rd16(media) != 101u ||
        base != 0x400u || ota_rd32(app+12) != LDR_APP_HI || loader != base+LDR_APP_HI ||
        length < 512u || length > 0x4E20u || offset != ((loader+length+255u)&~255u) ||
        total != offset+LL_BYTES) return -1;
    for (unsigned i = 0; i < LL_FILES; ++i)
        if (ota_rd16(app+i*0x50+2) != i) return -1;
#ifdef LOCAL_RETURN_9386
    if (ota_rd32(media+12) != LL_BYTES || ota_rd32(media+20) ||
        !ota_memeq(media+64, (const uint8_t *)"ambience.bin", 13)) return -1;
    uint32_t flash_crc = 0;
#else
    int same_app = 1;
    const uint8_t *second = media+0x50;
    if (ota_rd32(media+12) != LL_SPLIT || ota_rd32(media+20) != LL_A ||
        ota_rd16(second) != 101u || ota_rd32(second+8) != offset+LL_SPLIT ||
        ota_rd32(second+12) != LL_BYTES-LL_SPLIT || ota_rd32(second+20) != LL_B ||
        !ota_memeq(media+64, (const uint8_t *)"ambience-a.bin", 15) ||
        !ota_memeq(second+64, (const uint8_t *)"ambience-b.bin", 15)) return -1;
#endif
    uint32_t key;
    if (ldr_chip_key(&key) || ota_read(base+LDR_APP_LO, p, 32)) return -1;
    ldr_sfc(p, 32, 0, key);
    if (ota_crc16(p+2, 30, 0) != ota_rd16(p)) return -1;
    /* Only this exact staged updater can resume. The first 32 bytes of
     * ota.bin are its package wrapper, replaced by LOADER.BIN on device. */
    if (ldr_fread(LL_STAGE, cur, 32) || ota_rd16(cur) != ota_crc16(cur+2, 30, 0) ||
        ota_rd32(cur+4) != LL_STAGE || ota_rd32(cur+8) != length) return -1;
    uint32_t crc = 0;
    for (uint32_t i = 0; i < length; i += 512u) {
        uint32_t n = length-i < 512u ? length-i : 512u, skip = i ? 0 : 32u;
        if (ota_read(loader+i, p, n) || ldr_fread(LL_STAGE+i+skip, cur, n-skip) ||
            !ota_memeq(p+skip, cur, n-skip)) return -1;
        crc = ota_crc16(p, n, crc);
    }
    if (crc != ota_rd16(ota+4) || !ll_song_space(cur)) return -1;
    crc = 0;
    for (uint32_t i = 0; i < LDR_APP_HI; i += LL_SECTOR) {
        if (ll_read_sector(base+i, p) || ldr_fread(i, cur, LL_SECTOR)) return -1;
        crc = ota_crc16(p, LL_SECTOR, crc);
        ll_app_crc[i/LL_SECTOR] = ll_crc(0, p, LL_SECTOR);
#ifdef LOCAL_RETURN_9386
        flash_crc = ll_crc(flash_crc, p, LL_SECTOR);
#else
        if (i >= LDR_APP_LO && !ota_memeq(cur, p, LL_SECTOR)) same_app = 0;
        if (i == LDR_APP_HI-LL_SECTOR) {
            uint8_t *models = p+(SG_SOUND_MODELS%LL_SECTOR);
            ldr_sfc(models, SG_SOUND_MODELS_BYTES, SG_SOUND_MODELS-LDR_APP_LO, key);
            if (ll_crc(0, models, SG_SOUND_MODELS_BYTES) != SG_SOUND_MODELS_CRC) return -1;
        }
#endif
        ldr_progress(0, 0);
    }
    if (crc != ota_rd16(app+4)) return -1;
#ifdef LOCAL_RETURN_9386
    if (flash_crc != 0x21e46d81u || ll_layout(offset, cur)) return -1;
#endif
    uint32_t region = 0, placed = 0;
    unsigned torn = 0, matches = 0, missing_bits = 0, changed = 0, occupied = 0;
    int legacy = 0, partial_legacy = 0, prefix = 0;
    ll_repair = 0;
    crc = 0;
    for (uint32_t i = 0; i < LL_BYTES; i += LL_SECTOR) {
        if (ll_read_sector(offset+i, p) || ldr_fread(ll_media_at(i), cur, LL_SECTOR)) return -1;
        ll_prior_crc[i/LL_SECTOR] = ll_crc(0, cur, LL_SECTOR);
        int last = i+LL_SECTOR == LL_BYTES;
        crc = ota_crc16(p, LL_SECTOR, crc);
        uint32_t span = last ? LL_SECTOR-16 : LL_SECTOR;
        region = ll_crc(region, p, span);
        if (last && (region != LL_CRC_B || !ll_tail(p+span, LL_TARGET_ID))) return -1;
        unsigned skip = i ? 0 : ll_skip;
        if (ll_skip) {
            const uint8_t *part = ll_prepared(i);
            if (part) memcpy(p, part, LL_SECTOR);
            if (skip && !ota_memeq(cur, p, skip+LL_GAP)) return -1;
            placed = ll_crc(placed, p+skip, span-skip);
            if (last && (placed != SG_PRESERVE_CRC_B || !ll_tail(p+span, SG_PRESERVE_ID))) return -1;
        }
        if (i+LL_SECTOR == LL_SPLIT) {
            if (region != LL_CRC_A || (ll_skip && placed != SG_PRESERVE_CRC_A)) return -1;
#ifndef LOCAL_RETURN_9386
            if (crc != ota_rd16(media+4)) return -1;
            crc = 0;
            media = second;
#endif
            region = placed = 0;
        }
#ifdef LOCAL_RETURN_9386
        /* The return may reuse 9386's exact first sector or fill unused
         * space. Only a recorded migration may resume a partial fill.
         * No content here, including old settings, is ever erased. */
        if (!i) {
            unsigned j = skip ? skip+LL_GAP : 0;
            if (state == LL_MIGRATING)
                while (j < LL_SECTOR && cur[j] == p[j]) ++j;
            if (!ll_blank(cur+j, LL_SECTOR-j) && !ota_memeq(cur, p, LL_SECTOR)) return -1;
        }
#else
        unsigned k = i/LL_SECTOR;
        ll_stock[k] = (same_app || state == LL_MIGRATING) ? ll_stock_blocks(k, cur, p) : 0;
#endif
        if (!ota_memeq(cur, p, LL_SECTOR)) ++changed;
        if (last) partial_legacy = ll_erasing_legacy(cur);
        for (unsigned j = skip; j < LL_SECTOR; j += LL_PAGE) {
            if (ll_blank(cur+j, LL_PAGE)) continue;
            ++occupied;
            if (ota_memeq(cur+j, p+j, LL_PAGE)) {
                matches += LL_PAGE;
                continue;
            }
            if (i+j+LL_PAGE == LL_BYTES && ll_legacy_page(cur+j)) legacy = 1;
            else if (ll_compatible(cur+j, p+j)) {
                ++torn;
                if (i+j == ll_skip) prefix = ll_first_prefix(cur+j, p+j);
                for (unsigned k = j; k < j+LL_PAGE; ++k)
                    if (cur[k] != 0xFFu && cur[k] == p[k]) ++matches;
                continue;
            } else {
                for (unsigned k = j; k < j+LL_PAGE && missing_bits < 2u; ++k) {
                    unsigned bits = p[k] & ~cur[k];
                    if (bits) missing_bits += (bits & (bits-1u)) ? 2u : 1u;
                }
            }
            ll_repair = ll_media_at(i);
        }
        ll_media_crc[i/LL_SECTOR] = ll_crc(0, p, LL_SECTOR);
        ldr_progress(0, 0);
    }
    if (crc != ota_rd16(media+4)) return -1;
    int migrating = ll_migration(state, cur);
    if (migrating < 0) return -1;
    if (migrating) return changed ? 1 : 0;
#ifdef LOCAL_RETURN_9386
    /* No fresh installs through the private return tool. */
    if (changed) return -1;
#endif
    /* All other sectors must match to resume an interrupted erase.
     * Even then, refuse arbitrary bytes in the remaining sector. */
    if (missing_bits && (changed != 1u || legacy ||
        (missing_bits > 1u && !partial_legacy))) return -1;
    if (changed != 1u && (torn > 1u || (torn && !legacy && matches < 32u &&
        !(prefix && occupied == 1u)))) return -1;
    return 0;
}
static int ll_verify_media(uint8_t *cur)
{
    for (unsigned i = 0; i < LL_BYTES; i += LL_SECTOR) {
        if (ldr_fread(ll_media_at(i), cur, LL_SECTOR) ||
            ll_crc(0, cur, LL_SECTOR) != ll_media_crc[i/LL_SECTOR]) return -1;
        ldr_progress(0, 0);
    }
    return ll_tail(cur+LL_SECTOR-16, ll_skip ? SG_PRESERVE_ID : LL_TARGET_ID) ? 0 : -1;
}
static int ll_copy_media(uint32_t offset, uint8_t *p, uint8_t *cur, int migrating)
{
    for (unsigned i = 0; i < LL_BYTES; i += LL_SECTOR) {
        uint32_t at = ll_media_at(i), want = ll_media_crc[i/LL_SECTOR];
        if (ldr_fread(at, cur, LL_SECTOR)) return -1;
        uint32_t prior = ll_crc(0, cur, LL_SECTOR);
        if (prior != ll_prior_crc[i/LL_SECTOR]) return -1;
        if (prior == want) { ldr_progress(0, 0); continue; }
        const uint8_t *part = ll_prepared(i);
        if (part) memcpy(p, part, LL_SECTOR);
        else if (ll_read_sector(offset+i, p)) return -1;
        if (ll_crc(0, p, LL_SECTOR) != want) return -1;
        if (at >= LL_SHARED && (migrating ? !ll_blank(cur, LL_SECTOR) : at == ll_repair)) {
            if (ldr_erase(at) || ldr_fread(at, cur, LL_SECTOR) ||
                !ll_blank(cur, LL_SECTOR)) return -1;
        }
        for (unsigned j = i ? 0 : ll_skip; j < LL_SECTOR; j += LL_PAGE) {
            if (ota_memeq(cur+j, p+j, LL_PAGE)) continue;
            unsigned gap = ll_skip && i+j == ll_skip ? LL_GAP : 0;
            if (!ll_compatible(cur+j, p+j) ||
                ldr_prog(at+j+gap, p+j+gap, LL_PAGE-gap)) return -1;
        }
        if (ldr_fread(at, cur, LL_SECTOR) || !ota_memeq(cur, p, LL_SECTOR)) return -1;
        ldr_progress(0, 0);
    }
    return ll_verify_media(cur);
}
static int ll_write_sector(uint32_t addr, uint8_t *p, uint8_t *cur)
{
    if (ll_read_sector(0x400u+addr, p) || ll_crc(0, p, LL_SECTOR) != ll_app_crc[addr/LL_SECTOR] ||
        ldr_fread(addr, cur, LL_SECTOR)) return -1;
    if (ota_memeq(cur, p, LL_SECTOR)) return 0;
    if (!ll_blank(cur, LL_SECTOR) && ldr_erase(addr)) return -1;
    /* The mount header is only 32 bytes. A cut during the remaining
     * 224 bytes of its page must not publish a bootable-looking app. */
    for (uint32_t j = LL_SECTOR; j; j -= LL_PAGE) {
        uint32_t skip = addr == LDR_APP_LO && j == LL_PAGE ? 32u : 0u;
        if (ldr_prog(addr+j-LL_PAGE+skip, p+j-LL_PAGE+skip, LL_PAGE-skip)) return -1;
    }
    if (addr == LDR_APP_LO && (ldr_fread(addr, cur, LL_SECTOR) || !ll_blank(cur, 32) ||
        !ota_memeq(cur+32, p+32, LL_SECTOR-32) || ldr_prog(addr, p, 32))) return -1;
    return ldr_fread(addr, cur, LL_SECTOR) || !ota_memeq(p, cur, LL_SECTOR) ? -1 : 0;
}
static int ll_check_app(uint32_t from, uint8_t *cur)
{
    int different = 0;
    for (uint32_t s = from; s < LDR_APP_HI; s += LL_SECTOR) {
        if (ldr_fread(s, cur, LL_SECTOR)) return -1;
        if (ll_crc(0, cur, LL_SECTOR) != ll_app_crc[s/LL_SECTOR]) different = 1;
        ldr_progress(0, 0);
    }
    return different;
}
/* A sector erase is not an atomic unmount. Interrupting it may damage
 * code at the end while leaving the old 32-byte header intact. Make
 * the header invalid first and check the actual, decoded readback.
 * Do not begin an erase if the write was ignored or the result mounts. */
static int ll_unmount(uint8_t *cur)
{
    uint32_t key;
    uint8_t invalid[32] = {0};
    if (ldr_fread(LDR_APP_LO, cur, LL_SECTOR)) return -1;
    if (ll_blank(cur, LL_SECTOR)) return 0;
    if (!ll_blank(cur, 32)) {
        if (ldr_chip_key(&key)) return -1;
        ldr_sfc(invalid, 32, 0, key);
        if (ota_crc16(invalid+2, 30, 0) == ota_rd16(invalid)) return -1;
        for (unsigned i = 0; i < 32; ++i) invalid[i] = 0;
        if (!ota_memeq(cur, invalid, 32) && ldr_prog(LDR_APP_LO, invalid, 32)) return -1;
        if (ldr_fread(LDR_APP_LO, cur, 32) || !ota_memeq(cur, invalid, 32)) return -1;
        ldr_sfc(cur, 32, 0, key);
        if (ota_crc16(cur+2, 30, 0) == ota_rd16(cur)) return -1;
    }
    return ldr_erase(LDR_APP_LO) || ldr_fread(LDR_APP_LO, cur, LL_SECTOR) ||
           !ll_blank(cur, LL_SECTOR) ? -1 : 0;
}
static int ldr_session(void)
{
    static uint8_t hdr[0x400], sec[LL_SECTOR], cur[LL_SECTOR];
    uint32_t fl, len, ota, n, crc;
    uint8_t state;
    if (!ldr_flash_known() || !ll_record(&state)) return LL_RETRY;
    if (ota_ufw(hdr, &fl, &len, &ota, &n, &crc)) return ll_finish(0);
    int migrating = ll_preflight(hdr, sec, cur, state);
    if (migrating < 0) return ll_finish(0);
    if (migrating) {
        if (state == 0xFFu) {
            uint8_t mark = LL_MIGRATING;
            if (ldr_prog(LL_INTENT, &mark, 1) || !ll_record(&state) || state != mark) return LL_RETRY;
        }
        if (ll_unmount(cur)) return LL_RETRY;
    }
    if (ll_copy_media(ota_rd32(hdr+0x40+2*0x50+8), sec, cur, migrating))
        return ll_finish(0);  /* never abandon a started transaction */
    int different = ll_check_app(LDR_APP_LO, cur);
    if (different < 0) return ll_finish(0);
    if (state == 0xFFu) {
        uint8_t mark = LL_STARTED;
        if (ldr_prog(LL_INTENT, &mark, 1) || !ll_record(&state) || state != LL_STARTED) return LL_RETRY;
    }
    if (different) {
        /* m-bootloader can mount an app with valid metadata but a damaged
         * body. Keep the mount sector blank until the rest is ready. */
        if (ll_unmount(cur)) return LL_RETRY;
        for (uint32_t s = LDR_APP_LO+LL_SECTOR; s < LDR_APP_HI; s += LL_SECTOR) {
            if (ll_write_sector(s, sec, cur)) return LL_RETRY;
            ldr_progress(s-LDR_APP_LO, LDR_APP_HI-LDR_APP_LO);
        }
        if (ll_check_app(LDR_APP_LO+LL_SECTOR, cur) || ll_verify_media(cur) ||
            ll_write_sector(LDR_APP_LO, sec, cur)) return LL_RETRY;
    }
    if (ll_check_app(LDR_APP_LO, cur) || ll_verify_media(cur)) return LL_RETRY;
    ldr_progress(LDR_APP_HI-LDR_APP_LO, LDR_APP_HI-LDR_APP_LO);
    for (unsigned i = 0; i < 4u; ++i)
        if (!ota_read(0xF0000000u, sec, 8)) return ll_finish(1);
    return LDR_ENOFIN;
}
