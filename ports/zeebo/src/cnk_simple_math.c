/* Fixed-point helpers for the Simple kernels' soft-float hot spots (cnk_simple_kernel.h). The ARM1136 has no FPU, and libgcc's
 * float operations are already tight (measured under qemu, tools: pending/armop.sh: fmul 39 instructions, fadd 55, fdiv 126), so
 * only what libgcc does by repetition is redone in integer:
 *  - cs_rcp: 1/z by a linear first guess and three Newton steps in 32-bit fixed point (about 70 instructions), within 1 ulp
 *    (the SH-4's FDIV is exactly rounded, towards zero as the Dreamcast sets it);
 *  - cs_pow17: d^17, five multiplications in a chain, in fixed point with one rounding.
 * A zero or denormal operand gives what the float operation would give for zero (flushed, as the SH-4's FPSCR flushes);
 * inf, NaN and a result outside the normal range go through the float operation. (Tried and dropped: integer 3- and 4-term
 * dot products with one rounding, 290 and 349 instructions against the chain's 227 and 232.) */
#include <stdint.h>

#include "cnk_simple_math.h"

static inline uint32_t f2u(float f)
{
    union { float f; uint32_t u; } c;

    c.f = f;
    return c.u;
}

static inline float u2f(uint32_t u)
{
    union { float f; uint32_t u; } c;

    c.u = u;
    return c.f;
}


/* 1/z as float bits */
uint32_t cs_rcp(float z)
{
    const uint32_t u = f2u(z);
    const uint32_t x = (u >> 23) & 255;
    uint32_t m, r, t;
    int32_t e;
    int k;

    if (x == 0 || x >= 254) {   /* 0 and denormals: +-inf; inf, NaN; a reciprocal that is denormal */
        return f2u(1.0F / z);
    }
    m = ((u & 0x7FFFFFu) | 0x800000u) << 8;   /* the mantissa M in [1, 2), times 2^31 */
    /* 1/M in (0.5, 1], times 2^31: 24/17 - 16/17 * (M/2), then r = r * (2 - M * r) */
    r = 3031741620u - (uint32_t)(((uint64_t)(m >> 1) * 0xF0F0F0F0u) >> 32);
    for (k = 0; k < 3; k++) {
        t = (uint32_t)(((uint64_t)m * r) >> 31);      /* M * r, times 2^31 (near 2^31) */
        r = (uint32_t)(((uint64_t)r * (0u - t)) >> 31);   /* r * (2 - M r): 2 is 2^32 */
    }
    /* r is 1/M in (0.5, 1]: M == 1 gives 2^31, else a value in (2^30, 2^31) */
    if (r >= 0x80000000u) {
        r = 0x7FFFFFFFu;
    }
    e = 253 - (int32_t)x;   /* 1/z = (1/M) * 2^-(x - 127) = 2 * (r/2^31) * 2^(126 - x + ...) */
    /* (1/M) in (0.5, 1]: as 1.f * 2^-1 with the mantissa from r (r in [2^30, 2^31)): bits 30..7 of r after rounding */
    r = (r + 0x40u) >> 7;                  /* 24 bits, 2^23 <= r <= 2^24 */
    if (r >> 24) {
        r >>= 1;
        e++;
    }
    if (e <= 0 || e >= 255) {
        return f2u(1.0F / z);
    }
    return (u & 0x80000000u) | ((uint32_t)e << 23) | (r & 0x7FFFFFu);
}

/* d^17 as float bits: the mantissa squared four times, then multiplied by d, each in 32-bit fixed point (an error of a few
 * 2^-31, truncated), rounded to nearest at the end; an exponent below the normal range gives +-0 (denormals flush) */
uint32_t cs_pow17(float d)
{
    const uint32_t u = f2u(d);
    const uint32_t x = (u >> 23) & 255;
    uint32_t m0, m;
    int32_t e0, e;
    uint64_t pr;
    int k;

    if (x == 0) {
        return u & 0x80000000u;
    }
    if (x == 255) {
        float p = d * d;

        p = p * p;
        p = p * p;
        p = p * p;
        return f2u(p * d);
    }
    m0 = ((u & 0x7FFFFFu) | 0x800000u) << 8;
    e0 = (int32_t)x - 127;
    m = m0;
    e = e0;
    for (k = 0; k < 4; k++) {
        pr = (uint64_t)m * m;
        if (pr >> 63) {
            m = (uint32_t)(pr >> 32);
            e = 2 * e + 1;
        } else {
            m = (uint32_t)(pr >> 31);
            e = 2 * e;
        }
    }
    pr = (uint64_t)m * m0;
    if (pr >> 63) {
        m = (uint32_t)(pr >> 32);
        e = e + e0 + 1;
    } else {
        m = (uint32_t)(pr >> 31);
        e = e + e0;
    }
    {
        uint32_t r = (m >> 8) + ((m >> 7) & 1);   /* nearest */

        if (r >> 24) {
            r >>= 1;
            e++;
        }
        e += 127;
        if (e <= 0) {
            return u & 0x80000000u;
        }
        if (e >= 255) {
            return (u & 0x80000000u) | 0x7F800000u;
        }
        return (u & 0x80000000u) | ((uint32_t)e << 23) | (r & 0x7FFFFFu);
    }
}
