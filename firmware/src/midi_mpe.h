/* MPE, receive only. One synth track is the zone (br_mpe_part, 0 = off): every MIDI channel then plays
 * that track and no other. Channel 1 is the zone's master channel, channels 2 to 16 carry one note each.
 *
 *   pitch bend   channel 1: the whole track, +-2 semitones. Channels 2-16: that channel's notes, +-48.
 *   pressure     channels 2-16 (channel pressure): raises COLOR from the knob's value, per note.
 *   slide        channels 2-16 (CC 74): moves TIMBRE around the knob's value, 64 = no change, per note.
 *
 * Per-note expression needs the track to be the polyphonic one: each polyphonic voice remembers the
 * channel that started it (the note tag) and reads that channel's values once per block. On a
 * monophonic track only the channel 1 bend applies. Pitch-bend sensitivity (RPN 0) and the MPE
 * configuration message (RPN 6) are not read: the ranges above are fixed.
 *
 * With MPE off, pitch bend on a track's own channel bends that track by +-2 semitones.
 *
 * The foreground writes these (single stores), the audio side reads them. Not saved. */
#ifndef BR_MIDI_MPE_H
#define BR_MIDI_MPE_H
#include <stdint.h>

#define BR_MPE_CHANNELS 17u              /* index = MIDI channel 1..16; 0 = no channel, always neutral */
#define BR_MPE_SLIDE_CENTER 64u

/* The channel of a MIDI note tag (256 + channel * 128 + note, instrument_ui.c), or 0 for a key or a
 * sequencer tag. */
static inline uint32_t br_mpe_tag_channel(uint32_t tag)
{
    return tag >= 384u && tag < 2432u ? (tag - 256u) >> 7 : 0u;
}
/* 14-bit pitch bend (0..16383, 8192 = centre) to pitch in 1/128 semitone. */
static inline int32_t br_mpe_master_bend_q7(uint32_t value14) { return ((int32_t)value14 - 8192) / 32; }
static inline int32_t br_mpe_member_bend_q7(uint32_t value14) { return ((int32_t)value14 - 8192) * 3 / 4; }
static inline uint32_t br_mpe_timbre(uint32_t base, uint32_t slide)
{
    int32_t v = (int32_t)base + ((int32_t)slide - (int32_t)BR_MPE_SLIDE_CENTER) * 2;
    return v < 0 ? 0u : v > 127 ? 127u : (uint32_t)v;
}
static inline uint32_t br_mpe_color(uint32_t base, uint32_t pressure)
{
    uint32_t v = base + pressure;
    return v > 127u ? 127u : v;
}
#endif
