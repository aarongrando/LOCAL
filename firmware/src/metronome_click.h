/* The click track: a short decaying sine on every quarter note, the first of the bar higher and louder,
 * and the one-bar count-in before the sequence starts.
 *
 * Timing is kept in whole audio blocks by the block driver (dinghy.c), from what the engine reports after
 * each block: where its beat counter stands and how many frames into the beat it is. A beat that fell
 * inside the block just rendered sounds at its exact frame. Nothing here runs inside the engine.
 *
 * The count-in is four clicks one quarter apart. It is padded at its start by less than one block so that
 * it ends on a block edge: the sequence then starts exactly one bar after the first click.
 *
 * The sound is added after the master volume and after the USB audio tap: it follows the volume knob and
 * is not in the USB recording. Pure integer arithmetic; no state when the click is off. */
#ifndef BR_METRONOME_CLICK_H
#define BR_METRONOME_CLICK_H
#include <stdint.h>

#define BR_CLICK_NONE 0xffffu
#define BR_CLICK_FRAMES 1400u            /* about 32 ms at 44.1 kHz: the resonator is 63 dB down by then */
#define BR_CLICK_QUEUE 3u                /* this block, the next, the one after */

/* y[n] = (C1 * y[n-1] - C2 * y[n-2]) >> 14: a resonator of pole radius 0.99479.
 * Plain beat 1000 Hz at 9000 peak, first beat of the bar 1500 Hz at 14000 peak (of 32767). */
#define BR_CLICK_C2 16214
#define BR_CLICK_C1_BEAT 32267
#define BR_CLICK_C1_BAR 31856
#define BR_CLICK_Y1_BEAT 1278            /* 9000 * sin(2 pi 1000 / 44100) */
#define BR_CLICK_Y1_BAR 2969             /* 14000 * sin(2 pi 1500 / 44100) */

typedef struct { uint16_t at; uint8_t bar; } br_click_event_t;
typedef struct {
    int32_t y1, y2, c1;
    uint16_t left;                       /* frames of the sounding click still to render */
    br_click_event_t queue[BR_CLICK_QUEUE];
    uint8_t was_playing;
    uint8_t counting;                    /* the count-in is running */
    uint32_t count_elapsed;              /* frames of the count-in already handed to earlier blocks */
    uint32_t count_pad, count_quarter;
} br_click_t;

static inline void br_click_reset(br_click_t *c)
{
    uint32_t i;
    c->y1 = c->y2 = 0; c->c1 = BR_CLICK_C1_BEAT; c->left = 0u;
    for (i = 0u; i < BR_CLICK_QUEUE; ++i) { c->queue[i].at = BR_CLICK_NONE; c->queue[i].bar = 0u; }
    c->was_playing = c->counting = 0u;
    c->count_elapsed = c->count_pad = c->count_quarter = 0u;
}

/* A click `ahead` blocks from the one being finished (0 = this one), at frame `at` of it. */
static inline void br_click_put(br_click_t *c, uint32_t ahead, uint32_t at, uint32_t bar)
{
    if (ahead >= BR_CLICK_QUEUE) return;
    c->queue[ahead].at = (uint16_t)at; c->queue[ahead].bar = (uint8_t)(bar != 0u);
}

/* Playing: called once per finished block of n frames. `metro` is the engine's frame count into the
 * current beat after the block, `beat` its beat of the bar (0..3) after the block. `late` is 1 when the
 * output lags the engine by one block (the two-stage pipeline), else 0. */
static inline void br_click_playing(br_click_t *c, uint32_t playing, uint32_t metro, uint32_t beat,
                                    uint32_t n, uint32_t late)
{
    if (playing && !c->was_playing) br_click_put(c, late, 0u, 1u);          /* the bar starts with this block */
    else if (playing && metro < n) {
        /* The beat counter wrapped inside this block, n - metro frames in. metro 0: the beat is the
         * first frame of the next block. */
        if (metro) br_click_put(c, late, n - metro, beat == 0u);
        else br_click_put(c, late + 1u, 0u, beat == 0u);
    }
    c->was_playing = (uint8_t)(playing != 0u);
}

/* Count-in: begin. `block` is the block size the driver renders. */
static inline void br_click_count_begin(br_click_t *c, uint32_t quarter, uint32_t block)
{
    uint32_t bar = 4u * quarter;
    c->counting = 1u; c->count_elapsed = 0u; c->count_quarter = quarter;
    c->count_pad = block ? (block - bar % block) % block : 0u;
}

/* Count-in: called once per finished block while counting; looks at the next block of n frames.
 * Returns 1 when the count-in is over and the next block is the first of the sequence. */
static inline uint32_t br_click_count_block(br_click_t *c, uint32_t n, uint32_t late)
{
    uint32_t end = c->count_pad + 4u * c->count_quarter, k;
    if (c->count_elapsed >= end) { c->counting = 0u; return 1u; }
    for (k = 0u; k < 4u; ++k) {
        uint32_t at = c->count_pad + k * c->count_quarter;
        if (at >= c->count_elapsed && at - c->count_elapsed < n)
            br_click_put(c, 1u + late, at - c->count_elapsed, k == 0u);
    }
    c->count_elapsed += n;
    return 0u;
}

/* Add this block's click to the finished stereo output (interleaved, 16-bit range, already at the
 * master volume), scaled by gain_q12, and move the queue on. Returns 1 when it wrote anything. */
static inline uint32_t br_click_mix(br_click_t *c, int32_t *out, uint32_t n, int32_t gain_q12)
{
    uint32_t at = c->queue[0].at, bar = c->queue[0].bar, i, wrote = 0u;
    for (i = 0u; i + 1u < BR_CLICK_QUEUE; ++i) c->queue[i] = c->queue[i + 1u];
    c->queue[BR_CLICK_QUEUE - 1u].at = BR_CLICK_NONE;
    if (at == BR_CLICK_NONE && !c->left) return 0u;
    for (i = 0u; i < n; ++i) {
        if (i == at) {
            c->c1 = bar ? BR_CLICK_C1_BAR : BR_CLICK_C1_BEAT;
            c->y1 = bar ? BR_CLICK_Y1_BAR : BR_CLICK_Y1_BEAT;
            c->y2 = 0; c->left = BR_CLICK_FRAMES;
        }
        if (c->left) {
            int32_t y = c->y1, next = (c->c1 * c->y1 - BR_CLICK_C2 * c->y2 + 8192) >> 14;
            int32_t v = (int32_t)(((int64_t)y * gain_q12) >> 12), s;
            c->y2 = c->y1; c->y1 = next; --c->left;
            s = out[2u * i] + v; out[2u * i] = s > 32767 ? 32767 : s < -32767 ? -32767 : s;
            s = out[2u * i + 1u] + v; out[2u * i + 1u] = s > 32767 ? 32767 : s < -32767 ? -32767 : s;
            wrote = 1u;
        }
    }
    if (!c->left) c->y1 = c->y2 = 0;
    return wrote;
}
#endif
