/* Exact signed division by 127 for the complete int32_t domain.
 * The caller has already formed its numerator using the project's -fwrapv
 * semantics. This helper reproduces C's truncation toward zero. */
#pragma once
#include <stdint.h>


static inline __attribute__((always_inline)) int32_t br_fx_div127(int32_t value)
{
    uint32_t raw = (uint32_t)value;
    uint32_t mag = value < 0 ? 0u - raw : raw;
    uint32_t q = (uint32_t)(((uint64_t)mag * 33818641u) >> 32);
    if (q * 127u > mag) --q;
    return value < 0 ? -(int32_t)q : (int32_t)q;
}
