/* Operand generator shared by the guest (ARM, softfloat) and the host (x86, SSE) so that both sides see exactly the same operands.
 * Integer code only; every expression holds at most one rnd() call (C leaves the evaluation order of operands unspecified, and the two
 * sides are built by different compilers).  A pair is drawn from a mix of categories: raw random bits, wide/narrow exponents,
 * zeros/inf/NaN, denormals, mantissas that are all ones / one bit / tie-prone (trailing zeros), derived pairs (same magnitude, nearby
 * exponents, nearly equal mantissas => cancellation), and pairs whose product/quotient exponent sits at the over/underflow edges. */
#ifndef SF_GEN_H
#define SF_GEN_H
#include <stdint.h>

typedef struct { uint32_t x, y, z, w; } rng_t;

static inline uint32_t rnd(rng_t *r)
{
    uint32_t t = r->x ^ (r->x << 11);
    r->x = r->y; r->y = r->z; r->z = r->w;
    r->w = r->w ^ (r->w >> 19) ^ t ^ (t >> 8);
    return r->w;
}
static inline void rng_seed(rng_t *r, uint32_t seed)
{
    r->x = 123456789u ^ (seed * 2654435761u); r->y = 362436069u + seed; r->z = 521288629u ^ (seed << 7); r->w = 88675123u + seed * 40503u;
    for (int i = 0; i < 32; i++) rnd(r);
}

static inline uint32_t gen_mant(rng_t *r)
{
    uint32_t k = rnd(r);
    uint32_t m = rnd(r) & 0x7FFFFFu;
    uint32_t t = (k >> 8) % 23;
    switch (k & 15) {
    case 0: return 0;
    case 1: return 0x7FFFFFu;
    case 2: return 0x400000u;
    case 3: return 0x7FFFFFu ^ (1u << t);                      /* all ones but one bit */
    case 4: return 1u << t;                                     /* one bit */
    case 5: case 6: case 7: return (m << t) & 0x7FFFFFu;        /* trailing zeros: exact products, ties */
    case 8: case 9: return m | ((1u << t) - 1);                 /* trailing ones */
    case 10: return (m & ~0xFFu) | ((k & 0x1000) ? 0x80u : 0x7Fu);
    default: return m;
    }
}

static const uint32_t sf_specials[] = {
    0x00000000, 0x80000000, 0x7F800000, 0xFF800000, 0x7FC00000, 0xFFC00000, 0x7F800001, 0xFF800001, 0x7FFFFFFF, 0x7FA00000,
    0x00000001, 0x80000001, 0x007FFFFF, 0x807FFFFF, 0x00800000, 0x80800000, 0x00800001, 0x7F7FFFFF, 0xFF7FFFFF, 0x7F7FFFFE,
    0x3F800000, 0xBF800000, 0x3F000000, 0x40000000, 0xC0000000, 0x3F800001, 0x3F7FFFFF, 0x40490FDB, 0x3FC00000, 0x00400000,
    0x4B800000, 0x4B7FFFFF, 0x4F000000, 0xCF000000, 0x4EFFFFFF, 0x4F000001, 0x33800000, 0x34000000, 0x7E800000, 0x01000000,
};
#define SF_NSPEC ((uint32_t)(sizeof(sf_specials) / sizeof(sf_specials[0])))

static inline uint32_t gen_sign(rng_t *r) { return (rnd(r) & 1) << 31; }
static inline uint32_t gen_special(rng_t *r) { return sf_specials[rnd(r) % SF_NSPEC]; }
static inline uint32_t gen_with_exp(rng_t *r, uint32_t e)   /* random sign and mantissa */
{
    uint32_t s = gen_sign(r);
    uint32_t m = gen_mant(r);
    return s | (e << 23) | m;
}
static inline uint32_t gen_in_band(rng_t *r, uint32_t lo, uint32_t hi)
{
    uint32_t e = lo + rnd(r) % (hi - lo + 1);
    return gen_with_exp(r, e);
}
static inline uint32_t gen_denorm(rng_t *r)
{
    uint32_t s = gen_sign(r);
    uint32_t m = gen_mant(r);
    return s | m;
}
static inline uint32_t gen_one(rng_t *r)
{
    uint32_t k = rnd(r) & 31;
    switch (k) {
    case 0: case 1: return rnd(r);
    case 2: case 3: return gen_in_band(r, 1, 254);
    case 4: return gen_special(r);
    case 5: case 6: return gen_denorm(r);
    case 7: return gen_in_band(r, 1, 6);
    case 8: return gen_in_band(r, 248, 254);
    case 9: return gen_in_band(r, 255, 255);
    default: return gen_in_band(r, 110, 145);
    }
}

/* a pair for a binary op */
static inline void gen_pair(rng_t *r, uint32_t *pa, uint32_t *pb)
{
    uint32_t k = rnd(r) & 63, a, b, m, d, c;
    if (k < 3) { a = rnd(r); b = rnd(r); }
    else if (k < 10) { a = gen_in_band(r, 1, 254); b = gen_in_band(r, 1, 254); }
    else if (k < 26) { a = gen_in_band(r, 120, 134); b = gen_in_band(r, 120, 134); }
    else if (k < 30) { a = gen_special(r); b = gen_one(r); }
    else if (k < 34) { a = gen_one(r); b = gen_special(r); }
    else if (k < 38) { a = gen_denorm(r); b = gen_one(r); }
    else if (k < 42) { a = gen_one(r); b = gen_denorm(r); }
    else if (k < 44) { a = gen_denorm(r); b = gen_denorm(r); }
    else if (k < 56) {   /* derived: same scale, nearly equal or a few exponents apart, random signs */
        m = rnd(r) % 8;
        d = rnd(r) % 41;
        a = gen_in_band(r, 40, 215);
        c = rnd(r);
        switch (m) {
        case 0: b = (a ^ 0x80000000u) + (c % 7) - 3; break;                       /* x - x +- few ulps */
        case 1: b = a + (c % 5) - 2; break;
        case 2: b = (a & 0x80000000u) | ((((a >> 23) & 255) + 20 - d) << 23) | gen_mant(r); break;
        case 3: b = ((a & 0x80000000u) ^ (c & 0x80000000u)) | ((((a >> 23) & 255) + d - 20) << 23) | gen_mant(r); break;
        case 4: b = ((a ^ c) & 0x80000000u) | (a & 0x7F800000u) | gen_mant(r); break;      /* same exponent */
        case 5: b = ((a ^ c) & 0x80000000u) | ((a & 0x7F800000u) - ((c % 3) << 23)) | gen_mant(r); break;
        case 6: b = ((a ^ c) & 0x80000000u) | ((a & 0x7F800000u) - (1u << 23)) | (a & 0x7FFFFFu) ^ (c >> 8 & 3); break;
        default: b = (a ^ 0x80000000u) ^ (c & 0xFFu); break;
        }
    } else if (k < 61) {   /* product / quotient exponent at the over/underflow edge */
        int ea = 1 + (int)(rnd(r) % 254);
        c = rnd(r);
        int edge = (int)(c % 60) - 30 + ((c & 0x100) ? 0 : 254);
        int eb = (c & 0x200) ? edge - ea + 127 : ea - edge + 127;
        if (eb < 0) eb = 0;
        if (eb > 255) eb = 255;
        a = gen_with_exp(r, (uint32_t)ea);
        b = gen_with_exp(r, (uint32_t)eb);
    } else { a = gen_in_band(r, 100, 154); b = gen_in_band(r, 100, 154); }
    c = rnd(r);
    if (c & 1) { *pa = b; *pb = a; } else { *pa = a; *pb = b; }
}

/* an int32 for int -> float: random bit lengths, rounding ties, extremes */
static inline uint32_t gen_int(rng_t *r)
{
    uint32_t k = rnd(r);
    uint32_t v = rnd(r);
    uint32_t s = (k >> 8) % 32;
    switch (k & 15) {
    case 0: return 0;
    case 1: return 0x80000000u;
    case 2: return 0x7FFFFFFFu;
    case 3: return 0xFFFFFFFFu;
    case 4: case 5: return v >> s;
    case 6: case 7: { uint32_t t = (k >> 16) % 5; return (((v >> (s % 24)) | 0x80000000u >> (s % 24)) & 0xFFFFFF00u) | (t == 0 ? 0x80u : t == 1 ? 0x7Fu : t == 2 ? 0x81u : t == 3 ? 0u : 0xFFu); }
    case 8: return -(v >> s);
    case 9: return (v & 0xFFFFFF00u) | 0x80u;
    default: return v;
    }
}
static inline void gen_int64(rng_t *r, uint32_t *lo, uint32_t *hi)
{
    uint32_t k = rnd(r);
    uint32_t a = rnd(r);
    uint32_t b = rnd(r);
    uint32_t s = (k >> 8) % 32;
    switch (k & 7) {
    case 0: *lo = a; *hi = 0; break;
    case 1: *lo = a; *hi = b >> s; break;
    case 2: *lo = 0; *hi = b; break;
    case 3: *lo = a >> s; *hi = 0; break;
    case 4: *lo = 0x80000000u; *hi = (b >> s) & 0xFFFFFF00u; break;            /* ties at 32 bits of magnitude */
    case 5: *lo = ~a; *hi = ~(b >> s); break;
    case 6: *lo = 0xFFFFFFFFu; *hi = 0xFFFFFFFFu >> s; break;
    default: *lo = a; *hi = b; break;
    }
}
#endif
