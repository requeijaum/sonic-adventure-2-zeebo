/* Hand-written njDirectDrawD8 (the lit "D8" direct drawer of the land): replaces the machine translation of the SH-4 assembly in
 * sdk/ninja/njDirectDraw.src (tools/zeebo/asm2c.py skips an export that has a C file here; the generated body was removed from
 * gen/njDirectDraw_src.c).
 *
 * Same data flow as the assembly: per global record a 32-byte parameter (words 4..5 and 2..3 of the record swapped, the other
 * 4 words unwritten), then per vertex a 32-byte block {param word, x', y', 1/|z'|, uv word, -, base color, offset color},
 * x' = cx + (tx*sx)/|tz|, y' = cy + (ty*sy)/|tz|, (tx,ty,tz,_) = XMTRX * (x,y,z,w).
 * What the translation did and this does not (all dead work in soft-float, ~15 of ~40 libcalls per vertex): the 4th row of
 * the product (the assembly overwrites it), the w column multiply when w == 1.0 (m*1.0 is exact: same bits), and FSRRA's
 * z*z + three Newton steps (zasm_rsqrt) -- 1/|tz| is one correctly rounded division (sqrt(z*z) == |z| in IEEE binary32, so it
 * is the exact 1/sqrt(z*z); the Newton version was within ~2 ulp of it). With ZD8_EXACT the old rsqrt is used instead and the
 * output is bit-identical to the translation. */
#include <stdint.h>
#include <sh4zam/shz_xmtrx.h>
#include "zasm.h"

static inline uint32_t b_of(float f) { union { float f; uint32_t u; } c; c.f = f; return c.u; }
static inline float f_of(uint32_t u) { union { float f; uint32_t u; } c; c.u = u; return c.f; }

static uintptr_t d8_new(uintptr_t light, uintptr_t cursor, uintptr_t sq, uintptr_t count)
{
    float m[16];
    const float *L = (const float *)(light + 20);
    const float sx = L[0], sy = L[1], cx = L[2], cy = L[3];
    const uint32_t *p = *(const uint32_t **)cursor;
    uint32_t *q = (uint32_t *)sq;
    float m0, m1, m2, m4, m5, m6, m8, m9, m10, m12, m13, m14;

    zasm_xmtrx_load(m);
    m0 = m[0]; m1 = m[1]; m2 = m[2];
    m4 = m[4]; m5 = m[5]; m6 = m[6];
    m8 = m[8]; m9 = m[9]; m10 = m[10];
    m12 = m[12]; m13 = m[13]; m14 = m[14];

    do {
        uint32_t n;

        q[2] = p[2]; q[3] = p[3];
        q[0] = p[4]; q[1] = p[5];
        n = p[6];
        p += 8;
        q += 8;
        do {
            const float x = f_of(p[0]), y = f_of(p[1]), z = f_of(p[2]);
            float tx, ty, tz, iz;

            if (p[3] == 0x3f800000u) {
                tx = m0 * x + m4 * y + m8 * z + m12;
                ty = m1 * x + m5 * y + m9 * z + m13;
                tz = m2 * x + m6 * y + m10 * z + m14;
            } else {
                const float w = f_of(p[3]);

                tx = m0 * x + m4 * y + m8 * z + m12 * w;
                ty = m1 * x + m5 * y + m9 * z + m13 * w;
                tz = m2 * x + m6 * y + m10 * z + m14 * w;
            }
#ifdef ZD8_EXACT
            iz = zasm_rsqrt(tz * tz);
#else
            iz = 1.0f / f_of(b_of(tz) & 0x7FFFFFFFu);
#endif
            q[0] = p[6];
            { float a = cx + iz * (tx * sx), b = cy + iz * (ty * sy); q[1] = b_of(a); q[2] = b_of(b); }
            q[3] = b_of(iz);
            q[4] = p[7];
            q[6] = p[4];
            q[7] = p[5];
            p += 8;
            q += 8;
        } while (--n);
    } while (--count);
    *(const uint32_t **)cursor = p;
    return (uintptr_t)q;
}

#if defined(ZD8_CHECK) || defined(ZD8_BASE)
extern void zeebo_note(const char *, unsigned);
static uintptr_t njDirectDrawD8_ref(uintptr_t light, uintptr_t cursor, uintptr_t sq, uintptr_t count)
{
    uintptr_t _zr[16] = {0};
    float _zf0[16] = {0}, _zf1[16];
    zasm_fpul_t _zfpul = {0};
    uint32_t _zmacl = 0;
    int _zT = 0;
    uint32_t _zpr = 0;
    uint32_t _zstk[96];
    (void)_zmacl; (void)_zstk;
    static void *const _ztbl[] = {&&_zexit};
    zasm_xmtrx_load(_zf1);
    _zr[4] = (uintptr_t)light;
    _zr[5] = (uintptr_t)cursor;
    _zr[6] = (uintptr_t)sq;
    _zr[7] = (uintptr_t)count;
    _zr[15] = (uintptr_t)(_zstk + 96);
    goto L__ref_D8;
L__ref_D8:;
    _zr[2] = *(uint32_t *)_zr[5];
    _zr[4] += (uintptr_t)(intptr_t)20;
    _zf0[8] = *(float *)_zr[4];
    _zr[4] += 4;
    _zf0[9] = *(float *)_zr[4];
    _zr[4] += 4;
    _zf0[10] = *(float *)_zr[4];
    _zr[4] += 4;
    _zf0[11] = *(float *)_zr[4];
    _zr[4] += 4;
L_ref_rec:;
    _zr[2] += (uintptr_t)(intptr_t)8;
    _zr[6] += (uintptr_t)(intptr_t)16;
    _zf0[0] = ((float *)_zr[2])[0]; _zf0[1] = ((float *)_zr[2])[1];
    _zr[2] += 8;
    _zf0[2] = ((float *)_zr[2])[0]; _zf0[3] = ((float *)_zr[2])[1];
    _zr[2] += 8;
    _zr[6] -= 8;
    ((float *)_zr[6])[0] = _zf0[0]; ((float *)_zr[6])[1] = _zf0[1];
    _zr[6] -= 8;
    ((float *)_zr[6])[0] = _zf0[2]; ((float *)_zr[6])[1] = _zf0[3];
    _zr[3] = _zr[6];
    _zr[1] = *(uint32_t *)_zr[2];
    _zr[2] += 4;
    _zr[2] += (uintptr_t)(intptr_t)4;
    _zr[6] += (uintptr_t)(intptr_t)32;
L_ref_vtx:;
    _zf0[4] = ((float *)_zr[2])[0]; _zf0[5] = ((float *)_zr[2])[1];
    _zr[2] += 8;
    _zf0[6] = ((float *)_zr[2])[0]; _zf0[7] = ((float *)_zr[2])[1];
    _zr[2] += 8;
    _zf0[0] = ((float *)_zr[2])[0]; _zf0[1] = ((float *)_zr[2])[1];
    _zr[2] += 8;
    _zf0[2] = ((float *)_zr[2])[0]; _zf0[3] = ((float *)_zr[2])[1];
    _zr[2] += 8;
    { float v0 = _zf0[4], v1 = _zf0[5], v2 = _zf0[6], v3 = _zf0[7];
    _zf0[4] = _zf1[0] * v0 + _zf1[4] * v1 + _zf1[8] * v2 + _zf1[12] * v3;
    _zf0[5] = _zf1[1] * v0 + _zf1[5] * v1 + _zf1[9] * v2 + _zf1[13] * v3;
    _zf0[6] = _zf1[2] * v0 + _zf1[6] * v1 + _zf1[10] * v2 + _zf1[14] * v3;
    _zf0[7] = _zf1[3] * v0 + _zf1[7] * v1 + _zf1[11] * v2 + _zf1[15] * v3;
    }
    _zr[6] += (uintptr_t)(intptr_t)32;
    _zr[6] -= 8;
    ((float *)_zr[6])[0] = _zf0[0]; ((float *)_zr[6])[1] = _zf0[1];
    _zf0[6] = _zf0[6] * _zf0[6];
    _zf0[6] = zasm_rsqrt(_zf0[6]);
    _zf0[7] = _zf0[11];
    _zr[6] += (uintptr_t)(intptr_t)-4;
    _zr[6] -= 4;
    *(float *)_zr[6] = _zf0[3];
    _zf0[5] = _zf0[5] * _zf0[9];
    _zf0[3] = _zf0[10];
    _zf0[4] = _zf0[4] * _zf0[8];
    _zr[1] -= 1; _zT = (uint32_t)_zr[1] == 0;
    _zr[3] = _zr[6];
    _zf0[0] = _zf0[6];
    _zf0[7] = _zf0[7] + _zf0[0] * _zf0[5];
    _zr[6] -= 4;
    *(float *)_zr[6] = _zf0[6];
    _zf0[3] = _zf0[3] + _zf0[0] * _zf0[4];
    _zr[6] -= 4;
    *(float *)_zr[6] = _zf0[7];
    _zr[6] -= 8;
    ((float *)_zr[6])[0] = _zf0[2]; ((float *)_zr[6])[1] = _zf0[3];
    { int _zc1 = !_zT;
    _zr[6] += (uintptr_t)(intptr_t)32;
    if (_zc1) goto L_ref_vtx; }
    _zr[7] -= 1; _zT = (uint32_t)_zr[7] == 0;
    { int _zc2 = !_zT;
    if (_zc2) goto L_ref_rec; }
    *(uint32_t *)_zr[5] = _zr[2];
    _zr[0] = _zr[6];
    goto *_ztbl[_zpr];
_zexit:;
    zasm_xmtrx_store(_zf1);
    return (uintptr_t)_zr[0];
}

#ifdef ZD8_BASE /* the translation of the assembly, for timing comparisons */
uintptr_t njDirectDrawD8(uintptr_t light, uintptr_t cursor, uintptr_t sq, uintptr_t count)
{
    return njDirectDrawD8_ref(light, cursor, sq, count);
}
#else
uintptr_t njDirectDrawD8(uintptr_t light, uintptr_t cursor, uintptr_t sq, uintptr_t count)
{
    static uint32_t A[1 << 15], B[1 << 15];
    static unsigned calls, bad, words, maxd, maxr;
    uintptr_t cur1 = *(uintptr_t *)cursor, e1, e2, c0 = cur1;
    uintptr_t c1 = c0, c2;
    unsigned i;

    for (i = 0; i < (1u << 15); i++) { A[i] = B[i] = 0xA5A5A5A5u; }
    e1 = njDirectDrawD8_ref(light, (uintptr_t)&c1, (uintptr_t)A, count);
    c2 = c0;
    e2 = d8_new(light, (uintptr_t)&c2, (uintptr_t)B, count);
    calls++;
    if (e1 - (uintptr_t)A != e2 - (uintptr_t)B || c1 != c2) {
        bad++;
    } else {
        unsigned n = (unsigned)(e1 - (uintptr_t)A) / 4;
        for (i = 0; i < n; i++) {
            if (A[i] != B[i]) {
                unsigned d = A[i] > B[i] ? A[i] - B[i] : B[i] - A[i];
                float fa = f_of(A[i]), fb = f_of(B[i]), dd = fa > fb ? fa - fb : fb - fa, ma = fa < 0 ? -fa : fa;
                unsigned rel;
                words++;
                if (d > maxd && (i & 7) == 1) { maxd = d; }
                rel = (unsigned)(dd / (1.0f + ma) * 1e9f);
                if (rel > maxr) { maxr = rel; }
            }
        }
    }
    if ((calls & 1023) == 0) {
        zeebo_note("D8 check calls", calls);
        zeebo_note("  size/cursor mismatches", bad);
        zeebo_note("  differing words", words);
        zeebo_note("  max word delta (x only)", maxd);
        zeebo_note("  max rel diff x1e9 (vs 1+|a|)", maxr);
    }
    *(uintptr_t *)cursor = c1;
    {
        uint32_t *dst = (uint32_t *)sq;
        unsigned n = (unsigned)(e1 - (uintptr_t)A) / 4;
        for (i = 0; i < n; i++) { dst[i] = A[i]; }
        return sq + 4 * n;
    }
}
#endif /* ZD8_BASE */
#else
uintptr_t njDirectDrawD8(uintptr_t light, uintptr_t cursor, uintptr_t sq, uintptr_t count)
{
    return d8_new(light, cursor, sq, count);
}
#endif
