/* SPDX-License-Identifier: GPL-3.0-only */
#ifndef SMK37_CHORD_H
#define SMK37_CHORD_H
#include <stdint.h>
/* Chord instrument logic (Orchid / ChoralRoot style): left-hand type and extension pads, a root key
 * plays the whole chord. Pure logic, no firmware globals. */
enum { SMK_CH_DIM, SMK_CH_MIN, SMK_CH_MAJ, SMK_CH_SUS, SMK_CH_E6, SMK_CH_E7, SMK_CH_EM7,
       SMK_CH_E9, SMK_CH_LOCK, SMK_CH_FUNCS };
enum { SMK_CHORD_NONE, SMK_CHORD_DIM, SMK_CHORD_MIN, SMK_CHORD_MAJ, SMK_CHORD_SUS,
       SMK_CHORD_POWER, SMK_CHORD_AUG, SMK_CHORD_MADD4 };   /* the last three are the secret chords (type pad pairs) */
enum { SMK_EXT_6 = 1, SMK_EXT_7 = 2, SMK_EXT_M7 = 4, SMK_EXT_9 = 8 };

typedef struct {
    uint32_t seq, type_seq[4];          /* press order of the type pads */
    uint8_t held_type, held_ext;        /* pads physically down (type bit i = SMK_CH_DIM + i) */
    uint8_t lock, latch_type, latch_ext;
    uint8_t gesture, off_pending;       /* LOCK on: a pad gesture is running / type goes off on release */
    uint8_t secrets;                    /* set by the app (smk_chord_panic leaves it): type pad pairs make secret chords */
} smk_chord_t;

typedef struct { uint8_t enabled, tonic, scale; } smk_chord_key_t;   /* scale 0 major, 1 natural minor */

static inline void smk_chord_panic(smk_chord_t *s)
{
    uint32_t i;
    s->seq = 0u; for (i = 0u; i < 4u; ++i) s->type_seq[i] = 0u;
    s->held_type = s->held_ext = s->lock = s->latch_type = s->latch_ext = 0u;
    s->gesture = s->off_pending = 0u;
}

/* The secret chord the held type pads make (DIM+SUS power, MAJ+SUS aug, MIN+SUS minor add4), checked in that
 * order; SMK_CHORD_NONE when secrets are off or no such pair is down. */
static inline uint32_t smk_chord_secret(const smk_chord_t *s)
{
    if (!s->secrets || !(s->held_type & (1u << (SMK_CH_SUS - SMK_CH_DIM)))) return SMK_CHORD_NONE;
    if (s->held_type & (1u << (SMK_CH_DIM - SMK_CH_DIM))) return SMK_CHORD_POWER;
    if (s->held_type & (1u << (SMK_CH_MAJ - SMK_CH_DIM))) return SMK_CHORD_AUG;
    if (s->held_type & (1u << (SMK_CH_MIN - SMK_CH_DIM))) return SMK_CHORD_MADD4;
    return SMK_CHORD_NONE;
}

/* What a root plays now. */
static inline void smk_chord_effective(const smk_chord_t *s, uint32_t *type, uint32_t *ext)
{
    if (s->lock) { *type = s->latch_type; *ext = s->latch_ext; return; }
    uint32_t secret = smk_chord_secret(s);
    if (secret != SMK_CHORD_NONE) { *type = secret; *ext = s->held_ext; return; }
    uint32_t best = SMK_CHORD_NONE, best_seq = 0u;
    for (uint32_t i = 0u; i < 4u; ++i)
        if ((s->held_type >> i & 1u) && (best == SMK_CHORD_NONE || s->type_seq[i] > best_seq)) {
            best = i + 1u; best_seq = s->type_seq[i];
        }
    *type = best; *ext = s->held_ext;
}

/* A pad went down or up. Returns bit 0 = effective chord may have changed, bit 1 = LOCK switched. */
static inline uint32_t smk_chord_func(smk_chord_t *s, uint32_t func, uint32_t down)
{
    if (func >= SMK_CH_LOCK) {
        if (func != SMK_CH_LOCK || !down) return 0u;
        if (!s->lock) {
            uint32_t t, e; smk_chord_effective(s, &t, &e);
            s->latch_type = (uint8_t)t; s->latch_ext = (uint8_t)e;
            s->lock = 1u; s->gesture = s->off_pending = 0u;
        } else {
            s->lock = 0u; s->latch_type = s->latch_ext = 0u; s->gesture = s->off_pending = 0u;
        }
        return 3u;
    }
    uint32_t is_type = func < SMK_CH_E6, bit = is_type ? 1u << func : 1u << (func - SMK_CH_E6);
    uint8_t *held = is_type ? &s->held_type : &s->held_ext;
    if (!down) {
        if (!(*held & bit)) return 0u;
        *held = (uint8_t)(*held & ~bit);
        if (s->lock && s->gesture && !s->held_type && !s->held_ext) {
            s->gesture = 0u;
            if (s->off_pending) { s->latch_type = SMK_CHORD_NONE; s->off_pending = 0u; }
        }
        return 1u;
    }
    if (*held & bit) return 0u;                 /* key repeat */
    *held = (uint8_t)(*held | bit);
    if (is_type) s->type_seq[func] = ++s->seq;
    if (!s->lock) return 1u;
    if (!s->gesture) {                          /* first pad of a gesture */
        s->gesture = 1u;
        if (is_type) {
            uint32_t t = func + 1u;
            if (t == s->latch_type) s->off_pending = 1u;
            else { if (s->latch_type != SMK_CHORD_NONE) s->latch_ext = 0u; s->latch_type = (uint8_t)t; }
        } else s->latch_ext ^= (uint8_t)bit;
    } else {                                    /* further pads add */
        if (is_type) s->latch_type = (uint8_t)(func + 1u); else s->latch_ext |= (uint8_t)bit;
        s->off_pending = 0u;
    }
    if (is_type && smk_chord_secret(s) != SMK_CHORD_NONE) { s->latch_type = (uint8_t)smk_chord_secret(s); s->off_pending = 0u; }
    return 1u;
}

/* Key Mode: scale chords for a root pressed with no type held or latched. */
static inline void smk_chord_resolve(const smk_chord_t *s, const smk_chord_key_t *key, uint32_t root_note,
                                     uint32_t *chord_root, uint32_t *type, uint32_t *ext)
{
    static const uint8_t scales[2][7] = {{0, 2, 4, 5, 7, 9, 11}, {0, 2, 3, 5, 7, 8, 10}};
    uint32_t t, e; smk_chord_effective(s, &t, &e);
    *chord_root = root_note;
    if (t != SMK_CHORD_NONE) { *type = t; *ext = e; return; }
    if (!key->enabled) { *type = SMK_CHORD_NONE; *ext = 0u; return; }
    const uint8_t *sc = scales[key->scale ? 1 : 0];
    uint32_t pc = (root_note % 12u + 12u - key->tonic % 12u) % 12u, deg = 7u;
    for (uint32_t i = 0u; i < 7u; ++i) if (sc[i] == pc) deg = i;
    *ext = e;
    if (deg == 7u) {                            /* off the scale: sus on the scale note below */
        *chord_root = root_note ? root_note - 1u : 11u;
        *type = SMK_CHORD_SUS; return;
    }
    uint32_t third = (sc[(deg + 2u) % 7u] + 12u - sc[deg]) % 12u, fifth = (sc[(deg + 4u) % 7u] + 12u - sc[deg]) % 12u;
    *type = third == 3u ? (fifth == 6u ? SMK_CHORD_DIM : SMK_CHORD_MIN) : SMK_CHORD_MAJ;
}

static inline uint32_t smk_chord_notes(uint32_t root_note, uint32_t type, uint32_t ext, int32_t voicing,
                                       uint32_t max_notes, uint8_t out[8])
{
    static const uint8_t tri[8][3] = {{0, 0, 0}, {0, 3, 6}, {0, 3, 7}, {0, 4, 7}, {0, 5, 7}, {0, 7, 12}, {0, 4, 8}, {0, 3, 5}};
    int32_t n[8], c = 0, i, j;
    if (root_note > 127u) root_note = 127u;
    if (max_notes < 1u) max_notes = 1u;
    if (max_notes > 8u) max_notes = 8u;
    n[c++] = (int32_t)root_note;
    if (type >= SMK_CHORD_DIM && type <= SMK_CHORD_MADD4) {
        n[c++] = (int32_t)root_note + tri[type][1]; n[c++] = (int32_t)root_note + tri[type][2];
        if (ext & SMK_EXT_6) n[c++] = (int32_t)root_note + 9;
        if (ext & SMK_EXT_7) n[c++] = (int32_t)root_note + 10;
        if (ext & SMK_EXT_M7) n[c++] = (int32_t)root_note + 11;
        if (ext & SMK_EXT_9) n[c++] = (int32_t)root_note + 14;
    }
    for (i = 1; i < c; ++i) for (j = i; j > 0 && n[j - 1] > n[j]; --j) { int32_t t = n[j]; n[j] = n[j - 1]; n[j - 1] = t; }
    if ((uint32_t)c > max_notes && c > 3) {      /* over the limit: the fifth goes first (POWER: its octave), never below 3 notes */
        int32_t drop = (int32_t)root_note + (type == SMK_CHORD_POWER ? 12 : 7);
        for (i = 1; i < c; ++i) if (n[i] == drop) {
            for (j = i; j < c - 1; ++j) n[j] = n[j + 1];
            --c; break;
        }
    }
    if ((uint32_t)c > max_notes) c = (int32_t)max_notes;
    if (voicing > 12) voicing = 12;
    if (voicing < -12) voicing = -12;
    for (int32_t v = 0; v < (voicing < 0 ? -voicing : voicing); ++v) {
        if (voicing > 0) { n[0] += 12; for (j = 0; j < c - 1 && n[j] > n[j + 1]; ++j) { int32_t t = n[j]; n[j] = n[j + 1]; n[j + 1] = t; } }
        else { n[c - 1] -= 12; for (j = c - 1; j > 0 && n[j - 1] > n[j]; --j) { int32_t t = n[j]; n[j] = n[j - 1]; n[j - 1] = t; } }
    }
    for (i = 0; i < c; ++i) { while (n[i] > 127) n[i] -= 12; while (n[i] < 0) n[i] += 12; }
    for (i = 1; i < c; ++i) for (j = i; j > 0 && n[j - 1] > n[j]; --j) { int32_t t = n[j]; n[j] = n[j - 1]; n[j - 1] = t; }
    uint32_t count = 0u;
    for (i = 0; i < c; ++i) if (!count || out[count - 1] != (uint8_t)n[i]) out[count++] = (uint8_t)n[i];
    return count;
}

static inline void smk_chord_name(uint32_t chord_root, uint32_t type, uint32_t ext, char name[8], char ext_text[16])
{
    static const char *const pcs[12] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};
    static const char *const suffix[8] = {"", "dim", "m", "M", "sus", "5", "+", "m"};
    static const char *const ext_names[4] = {"6", "7", "M7", "9"};
    uint32_t k = 0u, i, count = 0u;
    const char *p = pcs[chord_root % 12u];
    for (; *p; ++p) name[k++] = *p;
    p = suffix[type <= SMK_CHORD_MADD4 ? type : 0u];
    if (type == SMK_CHORD_MAJ && ext) p = "";
    for (; *p; ++p) name[k++] = *p;
    name[k] = 0;
    ext_text[0] = 0;
    ext &= 15u;
    if (type == SMK_CHORD_NONE) return;
    k = 0u;
    if (type == SMK_CHORD_MADD4) { for (p = "add4"; *p; ++p) ext_text[k++] = *p; ext_text[k] = 0; }
    if (!ext) return;
    for (i = 0u; i < 4u; ++i) count += ext >> i & 1u;     /* JAZZ / WTF count the real extensions only */
    if (count >= 3u) {
        const char *w = count == 4u ? "WTF" : "JAZZ";
        if (k) ext_text[k++] = ' ';
        for (; (ext_text[k] = *w) != 0; ++k, ++w) {}
        return;
    }
    for (i = 0u; i < 4u; ++i) if (ext >> i & 1u) {
        if (k) ext_text[k++] = ' ';
        p = (i == 1u && type == SMK_CHORD_SUS) ? "m7" : ext_names[i];
        for (; *p; ++p) ext_text[k++] = *p;
    }
    ext_text[k] = 0;
}
/* Play styles (Orchid / ChoralRoot): SIMPLE fixes a chord when its key goes down; ADVANCED and FREE let a pad
 * edge change the chords of the keys already held. */
enum { SMK_STYLE_SIMPLE, SMK_STYLE_ADVANCED, SMK_STYLE_FREE, SMK_STYLES };

/* What a held key's chord becomes after pad `func` went down (down = 1) or up (0); `s` is the state AFTER
 * smk_chord_func took the edge. The key plays `note`; its chord now is cur_root / cur_type / cur_ext (type
 * NONE = a single note). Returns 1 with the new chord in *root / *type / *ext (type NONE = back to a single
 * note) when it differs from the current one, else 0.
 *   LOCK off: only a press acts. A type pad gives the key the effective type (secrets included) on the key's note,
 *   keeping its extensions (a single note takes the held extension pads); an extension pad toggles that
 *   extension on a chord and does nothing to a single note.
 *   LOCK on: any type / extension pad edge gives the key the latched chord (Key Mode included, as at key down). */
static inline uint32_t smk_chord_adv_edit(const smk_chord_t *s, const smk_chord_key_t *key, uint32_t func, uint32_t down,
                                          uint32_t note, uint32_t cur_root, uint32_t cur_type, uint32_t cur_ext,
                                          uint32_t *root, uint32_t *type, uint32_t *ext)
{
    if (func >= SMK_CH_LOCK) return 0u;
    if (s->lock) smk_chord_resolve(s, key, note, root, type, ext);
    else {
        if (!down) return 0u;
        if (func < SMK_CH_E6) {
            uint32_t t, e; smk_chord_effective(s, &t, &e);
            if (t == SMK_CHORD_NONE) return 0u;
            *root = note; *type = t; *ext = cur_type == SMK_CHORD_NONE ? e : cur_ext;
        } else {
            if (cur_type == SMK_CHORD_NONE) return 0u;
            *root = cur_root; *type = cur_type; *ext = (cur_ext ^ (1u << (func - SMK_CH_E6))) & 15u;
        }
    }
    return *root != cur_root || *type != cur_type || *ext != cur_ext;
}

/* The difference of two sorted note lists: what `b` adds to `a` and what it removes. */
static inline void smk_notes_diff(const uint8_t *a, uint32_t na, const uint8_t *b, uint32_t nb,
                                  uint8_t *add, uint32_t *nadd, uint8_t *rem, uint32_t *nrem)
{
    uint32_t i = 0u, j = 0u;
    *nadd = *nrem = 0u;
    while (i < na || j < nb) {
        if (j >= nb || (i < na && a[i] < b[j])) rem[(*nrem)++] = a[i++];
        else if (i >= na || b[j] < a[i]) add[(*nadd)++] = b[j++];
        else { ++i; ++j; }
    }
}
#endif
