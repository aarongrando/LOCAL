/* SPDX-License-Identifier: GPL-3.0-only */
/* Included from instrument_fx.c while the shared room is in scope. */
/* Travel keeps only the old reverb. The instruments, tape and sends
 * still start clean. Hold its tuning through the count so a change from
 * ROOM to HALL cannot bend the outgoing chord. */
enum { SG_RING_BITS = 15, SG_RING_FRAMES = 1u << SG_RING_BITS,
       SG_RING_JOIN_BITS = 7, SG_RING_JOIN = 1u << SG_RING_JOIN_BITS };
static struct {
    unsigned left, join;
    int32_t l, r;
} sg_ring;
static struct {
    uint32_t phase;
    float low[2], high_gain[2], low_gain[2];
    uint8_t send;
} sg_trem;

static void sg_ring_clear(void)
{
    memset(&sg_trem, 0, sizeof sg_trem);
    rv2_init(&br_gr_rv, br_gr_pool16, br_gr_pool32);
    br_gr_rv.sync_pre = br_gr_sync_pre;
    memset(br_gr_sync_pre, 0, sizeof br_gr_sync_pre);
    br_gr_sync_key = 0xffffffffu;
    br_gr_key_valid = 0u;
}
static void sg_ring_init(unsigned travel)
{
    /* A return lives upstream of SELECT. A new, open filter must not
     * uncover a chord that the player has all but filtered out. Use
     * the last audible filter position, before the master restarts. */
    unsigned f = br_master_state.filter;
    unsigned depth = f < 64u ? 64u - f : f - 64u;
    unsigned width = depth < 4u ? 32u : depth < 36u ? 36u - depth : 0u;
    sg_ring.join = 0;
    if (travel && width && br_gr_key_valid && br_gr_rv.configured && !br_gr_rv.idle) {
        unsigned cap = width * width * (SG_RING_FRAMES / 1024u) + 1u;
        if (!sg_ring.left || sg_ring.left > cap) {
            sg_ring.left = cap;
            sg_ring.l = sg_ring.r = 0;
        }
    } else {
        sg_ring.left = 0;
        sg_ring_clear();
    }
}

/* The shared reverb takes the previous block's sends. Reset it before the
 * first new send, including a key on the very next scan. */
static void sg_ring_plan(uint32_t present)
{
    if (!sg_ring.left || (!present && sg_ring.left > 1u && !br_gr_rv.idle)) return;
    sg_ring.left = 0;
    sg_ring.join = present && (sg_ring.l || sg_ring.r) ? SG_RING_JOIN : 0;
    sg_ring_clear();
}
/* left is one plus the frames remaining. A second turn during the fade
 * can only shorten it. The return stays within +/-65535. */
static void sg_ring_mix(int32_t *l, int32_t *r, uint32_t n)
{
    if (sg_ring.left && n) {
        for (unsigned i = 0; i < n; ++i) {
            int32_t gain = (int32_t)sg_ring.left - 1;
            l[i] = l[i] * gain >> SG_RING_BITS;
            r[i] = r[i] * gain >> SG_RING_BITS;
            if (gain) --sg_ring.left;
        }
        sg_ring.l = l[n - 1]; sg_ring.r = r[n - 1];
    } else if (sg_ring.join) {
        /* First wet block of a fast pickup. Bridge just the return,
         * leaving the dry attack and the first send in full. */
        for (unsigned i = 0; i < n && sg_ring.join; ++i, --sg_ring.join) {
            int32_t gain = (int32_t)(sg_ring.join * sg_ring.join);
            l[i] += (sg_ring.l - l[i]) * gain >> (2 * SG_RING_JOIN_BITS);
            r[i] += (sg_ring.r - r[i]) * gain >> (2 * SG_RING_JOIN_BITS);
        }
    }
}
