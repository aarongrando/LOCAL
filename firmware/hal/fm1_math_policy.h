/* SPDX-License-Identifier: GPL-3.0-only */
#ifndef FM1_MATH_POLICY_H
#define FM1_MATH_POLICY_H
/* DSP-only reassociation/contraction. HAL, app/control and
 * loader compilation retain strict FP. Infinity/NaN assumptions and reciprocal
 * approximation are deliberately not enabled by this policy. */
#ifndef FM1_DSP_RELAXED_FP
#define FM1_DSP_RELAXED_FP 1
#endif
#ifndef FM1_PLAITS_COLD_TU_OS
#define FM1_PLAITS_COLD_TU_OS 1
#endif
#endif
