/* Support for the C that tools/zeebo/asm2c.py writes from the SH-4 assembly bodies. XMTRX lives in SH4ZAM (its
 * software back end on the Zeebo and the host); a body works on a copy of it and writes the copy back. */
#ifndef ZASM_H
#define ZASM_H
#include <stdint.h>
#include <sh4zam/shz_xmtrx.h>

/* the libm of ports/zeebo/src/libm_zeebo.c (the host's, in the oracle) */
float sqrtf(float);
float sinf(float);
float cosf(float);
float modff(float, float *);
float fabsf(float);

extern unsigned zasm_dbg_loads, zasm_dbg_zero, zasm_dbg_ident;

static inline void zasm_xmtrx_load(float *dst16)
{
    unsigned i, nz = 0;

    shz_xmtrx_store_4x4((shz_mat4x4_t *)dst16);
    zasm_dbg_loads++;
    for (i = 0; i < 16; i++) {
        nz += dst16[i] != 0.0f;
    }
    if (nz == 0) {
        zasm_dbg_zero++;
    } else if (nz == 4 && dst16[0] == 1.0f && dst16[5] == 1.0f && dst16[10] == 1.0f && dst16[15] == 1.0f) {
        zasm_dbg_ident++;
    }
}

static inline void zasm_xmtrx_store(const float *src16)
{
    shz_xmtrx_load_4x4((const shz_mat4x4_t *)src16);
}

static inline float zasm_sqrt(float x)
{
    return sqrtf(x);
}

/* FSRRA: 1/sqrt(x) by the integer bit hack plus three Newton steps (rel. error < 2^-22 for normal x, no divide); denormals
 * are scaled by 2^48 first; x==0 gives +-inf, x<0, nan give nan, inf gives 0 (as SH-4 does, via 1/sqrtf) */
static inline float zasm_rsqrt(float x)
{
    union { float f; uint32_t u; } c;
    float h, y, k = 1.0f;

    c.f = x;
    if ((int32_t)c.u <= 0 || (c.u & 0x7F800000u) == 0x7F800000u) {
        return 1.0f / sqrtf(x);
    }
    if (c.u < 0x00800000u) {
        c.f = x * 281474976710656.0f;
        k = 16777216.0f;
    }
    h = 0.5f * c.f;
    c.u = 0x5F375A86u - (c.u >> 1);
    y = c.f;
    y = y * (1.5f - h * y * y);
    y = y * (1.5f - h * y * y);
    y = y * (1.5f - h * y * y);
    return y * k;
}

/* FTRC: toward zero, saturating */
static inline uint32_t zasm_ftrc(float x)
{
    if (x >= 2147483648.0f) {
        return 0x7FFFFFFFu;
    }
    if (x <= -2147483648.0f) {
        return 0x80000000u;
    }
    return (uint32_t)(int32_t)x;
}

/* FSCA: the angle is the low 16 bits of FPUL, in 1/65536 of a turn */
static inline void zasm_fsca(uint32_t fpul, float *s, float *c)
{
    float a = (float)(fpul & 0xFFFFu) * (6.28318530717958647692f / 65536.0f);

    *s = sinf(a);
    *c = cosf(a);
}

/* JSR: the callees the Ninja bodies name. r4 to r7 hold integer arguments, f[4..] the floats, and the result goes to
 * r[0] or f[0] */
typedef union {
    uint32_t u;
    float f;
} zasm_fpul_t;

static inline void zasm_call(uintptr_t target, uintptr_t *r, float *f, zasm_fpul_t *fpul)
{
    (void)fpul;
    if (target == (uintptr_t)&modff) {
        f[0] = modff(f[4], (float *)r[4]);
    } else {
        /* any other callee is a function of the tree (njCnkSimpleTextureNearClip from the Clip body): called with the SH-4's
         * argument registers as its C prototype takes them, four integers and then floats (on the stack in the soft-float ABI,
         * where a callee that takes fewer ignores them). The pointer result is in r[0] */
        r[0] = ((uintptr_t (*)(uintptr_t, uintptr_t, uintptr_t, uintptr_t, float, float))target)(r[4], r[5], r[6], r[7], f[4], f[5]);
    }
}
#endif
