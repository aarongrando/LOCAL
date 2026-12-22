/* SPDX-License-Identifier: GPL-3.0-only */
/* SMK-37 play settings in the saved session (session v21: KIT bytes play_a and play_b).
 * Pure functions, no runtime state; host-tested by tests/test_smk37_play_save.c.
 *
 *   play_a: bits 0-2 wheel_target, bit 3 pad_drums, bit 4 chord_on, bit 5 key_enabled,
 *           bit 6 scale (0 major, 1 minor), bit 7 tonic bit 3
 *   play_b: bits 0-4 voicing as a 25-value cycle (0..12 -> 0..12, -12..-1 -> 13..24; 25..31 invalid),
 *           bits 5-7 tonic bits 0-2
 *
 * All-zero bytes decode to the defaults: FILTER wheel, PUNCH pads, chord off, key off, C, major, voicing 0.
 * (A plain voicing + 12 offset would make a zero byte mean -12, so the voicing is stored modulo 25.) */
#ifndef BR_SMK37_PLAY_SAVE_H
#define BR_SMK37_PLAY_SAVE_H
#include <stdint.h>

typedef struct {
    uint8_t wheel_target;   /* 0..7 */
    uint8_t pad_drums;      /* 0 PUNCH (default), 1 DRUMS */
    uint8_t chord_on;       /* 0/1 */
    uint8_t key_enabled;    /* 0/1 */
    uint8_t tonic;          /* 0..11 */
    uint8_t scale;          /* 0 major, 1 minor */
    int8_t voicing;         /* -12..12 */
    /* v22: stored in their own KIT bytes (chord_style, chord_ext_add, chord_secrets), not in play_a / play_b */
    uint8_t style;          /* 0 SIMPLE, 1 ADVANCED, 2 FREE */
    uint8_t ext_add;        /* 0 PLAY CHORD, 1 ADD NOTE (br_smk_chord_ext_add) */
    uint8_t secrets;        /* 0 OFF, 1 SIMPLE, 2 ALL */
} br_play_settings_t;

static inline void br_play_defaults(br_play_settings_t *s)
{ s->wheel_target = 0u; s->pad_drums = 0u; s->chord_on = 0u; s->key_enabled = 0u; s->tonic = 0u; s->scale = 0u; s->voicing = 0; s->style = 0u; s->ext_add = 0u; s->secrets = 0u; }

/* Out-of-range members are clamped to their default in the output byte; *clamps (may be NULL) counts them. */
static inline void br_play_pack(const br_play_settings_t *s, uint8_t *play_a, uint8_t *play_b, uint32_t *clamps)
{
    uint32_t wheel = s->wheel_target, tonic = s->tonic, v;
    if (wheel > 7u) { wheel = 0u; if (clamps) ++*clamps; }
    if (tonic > 11u) { tonic = 0u; if (clamps) ++*clamps; }
    if (s->voicing < -12 || s->voicing > 12) { v = 0u; if (clamps) ++*clamps; } else v = (uint32_t)(s->voicing < 0 ? s->voicing + 25 : s->voicing);
    *play_a = (uint8_t)(wheel | (s->pad_drums ? 8u : 0u) | (s->chord_on ? 16u : 0u) | (s->key_enabled ? 32u : 0u) |
                        (s->scale ? 64u : 0u) | ((tonic >> 3u) << 7u));
    *play_b = (uint8_t)(v | ((tonic & 7u) << 5u));
}

/* Every field is clamped to its default when the byte holds something out of range; each counts one clamp. */
static inline void br_play_unpack(uint8_t play_a, uint8_t play_b, br_play_settings_t *s, uint32_t *clamps)
{
    uint32_t tonic = (uint32_t)((play_b >> 5u) & 7u) | (uint32_t)((play_a >> 7u) & 1u) << 3u, v = play_b & 31u;
    s->wheel_target = (uint8_t)(play_a & 7u);
    s->pad_drums = (uint8_t)((play_a >> 3u) & 1u);
    s->chord_on = (uint8_t)((play_a >> 4u) & 1u);
    s->key_enabled = (uint8_t)((play_a >> 5u) & 1u);
    s->scale = (uint8_t)((play_a >> 6u) & 1u);
    if (tonic > 11u) { tonic = 0u; if (clamps) ++*clamps; }
    s->tonic = (uint8_t)tonic;
    if (v > 24u) { v = 0u; if (clamps) ++*clamps; }
    s->voicing = (int8_t)(v > 12u ? (int32_t)v - 25 : (int32_t)v);
}

/* v22 chord bytes: out[0] style 0..2, out[1] ext_add 0..1, out[2] secrets 0..2. An invalid member is written /
 * read as its default (0) and counts one clamp. */
static inline void br_play_chord_pack(const br_play_settings_t *s, uint8_t out[3], uint32_t *clamps)
{
    out[0] = s->style; out[1] = s->ext_add; out[2] = s->secrets;
    if (out[0] > 2u) { out[0] = 0u; if (clamps) ++*clamps; }
    if (out[1] > 1u) { out[1] = 0u; if (clamps) ++*clamps; }
    if (out[2] > 2u) { out[2] = 0u; if (clamps) ++*clamps; }
}
static inline void br_play_chord_unpack(const uint8_t in[3], br_play_settings_t *s, uint32_t *clamps)
{
    s->style = in[0]; s->ext_add = in[1]; s->secrets = in[2];
    if (s->style > 2u) { s->style = 0u; if (clamps) ++*clamps; }
    if (s->ext_add > 1u) { s->ext_add = 0u; if (clamps) ++*clamps; }
    if (s->secrets > 2u) { s->secrets = 0u; if (clamps) ++*clamps; }
}
#endif
