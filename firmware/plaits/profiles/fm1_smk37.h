/* SPDX-License-Identifier: MIT */
/* Device profile of the FM-1 and the SMK-37 Pro (JamesOS 1.0): the engine
 * switches both units are built with. Each default in the sources is 0, the
 * unmodified path; these are the paths measured on the units. A firmware
 * includes this file before any package header (JamesOS: firmware/product.h,
 * for its instrument build). Every entry can still be set from the command
 * line, which is how host tests build either side.
 *
 * Everything else the units are built with (44.1 kHz source rate, rate and
 * time calibration, amplitude cache, wave scratch placement) is the default
 * in the sources and needs no switch. */
#ifndef PLAITS_PROFILE_FM1_SMK37_H_
#define PLAITS_PROFILE_FM1_SMK37_H_

/* An instrument with a fixed set of patches can leave the other engine
 * constructors and their resources unreferenced. Model IDs and the state
 * layout stay the same. The normal FM-1 and SMK-37 keep every engine. */
#if defined(BR_SIGNE) && defined(FM1_DEVICE)
#define PLAITS_SIGNE_VOICES 1
#define PLAITS_SIGNE_WAVES 1
#endif

#ifndef FM1_PLAITS_SIX_OP_SHARE_POSTPROCESS
#define FM1_PLAITS_SIX_OP_SHARE_POSTPROCESS 1   /* six-operator FM: one post-process pass shared by the operators */
#endif
#ifndef FM1_PLAITS_VOICE_LEVEL_CACHE
#define FM1_PLAITS_VOICE_LEVEL_CACHE 1   /* voice: level law recomputed only when its inputs change */
#endif
#ifndef FM1_PLAITS_VOICE_DECAY_CACHE
#define FM1_PLAITS_VOICE_DECAY_CACHE 1   /* voice: decay law recomputed only when its inputs change */
#endif
#ifndef FM1_PLAITS_SQUARE_SUM_TABLE
#define FM1_PLAITS_SQUARE_SUM_TABLE 1   /* hi-hat: square-sum from a table */
#endif
#ifndef FM1_SIX_OP_FEEDBACK_ZERO_DISPATCH
#define FM1_SIX_OP_FEEDBACK_ZERO_DISPATCH 1   /* six-operator FM: separate render when feedback is zero */
#endif
#ifndef FM1_SIX_OP_SCALING_REUSE
#define FM1_SIX_OP_SCALING_REUSE 1   /* six-operator FM: level scaling kept between blocks */
#endif
#ifndef FM1_SIX_OP_SINE_SLOPE_TABLE
#define FM1_SIX_OP_SINE_SLOPE_TABLE 1   /* six-operator FM: sine with a slope table */
#endif

#endif
