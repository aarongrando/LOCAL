/* SPDX-License-Identifier: GPL-3.0-only */
#ifndef BR_INSTRUMENT_DRUMS_H
#define BR_INSTRUMENT_DRUMS_H

#include <stdint.h>
#include "br_shared_inline.h"
#include "instrument.h"

/* The drum track's four lanes. Its one engine is the Plaits kit (../plaits_kit/plaits_kit_c_api.h); the
 * Braids kit and the sample kits that once shared this interface are gone. */

/* Standard GM aliases map to the four logical roles. The selected A/B voice
 * is controlled by br_sound_t::drum_voice_mask, never by the MIDI alias. */
BR_SHARED_INLINE uint32_t br_drum_lane(uint32_t note)
{
    uint32_t i, best = 0u, distance = 0xFFFFFFFFu;
    static const uint8_t canonical[BR_DRUM_LANES] = {36u, 38u, 46u, 49u};
    if (note == 35u || note == 36u) return 0u;
    if (note == 38u || note == 40u || note == 39u) return 1u;
    if (note == 42u || note == 44u || note == 46u) return 2u;
    if (note == 41u || note == 43u || note == 45u || note == 47u ||
        note == 48u || note == 50u || note == 37u ||
        (note >= 49u && note <= 59u)) return 3u;
    for (i = 0u; i < BR_DRUM_LANES; ++i) {
        uint32_t d = note > canonical[i] ? note - canonical[i] : canonical[i] - note;
        if (d < distance) { distance = d; best = i; }
    }
    return best;
}

BR_SHARED_INLINE uint32_t br_drum_lane_note(uint32_t lane)
{
    static const uint8_t canonical[BR_DRUM_LANES] = {36u, 38u, 46u, 49u};
    return canonical[lane < BR_DRUM_LANES ? lane : 0u];
}

#endif
