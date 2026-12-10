/* Hand-written njDirectDrawD8Clip (the lit "D8" direct drawer, strips that may cross the near plane): replaces the machine
 * translation of the SH-4 assembly in sdk/ninja/njDirectDrawClip.src (asm2c.py skips an export with a C file here; the generated
 * body is removed from gen/njDirectDrawClip_src.c). Same output as njDirectDrawD8.c plus the near-plane bookkeeping of the
 * assembly: a vertex is "behind" when tz < 1 (its 1/|tz| is then +inf, as FSRRA(0)); the strip's span from the first to the
 * last vertex whose side differs from its predecessor's goes to njDirectD8NearClip when some, but not all, vertices are behind.
 * Arithmetic as in njDirectDrawD8.c (dead 4th row, w == 1 column and Newton rsqrt dropped; 1/|tz| by one division). */
#include <stdint.h>
#include <sh4zam/shz_xmtrx.h>
#include "zasm.h"

extern char zsym_njDirectD8NearClip[] __asm__("njDirectD8NearClip");
extern uintptr_t njDirectD8NearClip(uintptr_t, uintptr_t, uintptr_t, uintptr_t);


static inline uint32_t b_of(float f) { union { float f; uint32_t u; } c; c.f = f; return c.u; }
static inline float f_of(uint32_t u) { union { float f; uint32_t u; } c; c.u = u; return c.f; }

static unsigned d8c_near;
static uintptr_t d8c_new(uintptr_t light, uintptr_t cursor, uintptr_t sq, uintptr_t count)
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
        const uint32_t *rec = p;
        uint32_t n, total, behind = 0, side = 0, k;
        const uint32_t *first = 0, *last = 0; /* the vertex starts of the first and last side change */

        q[2] = p[2]; q[3] = p[3];
        q[0] = p[4]; q[1] = p[5];
        n = total = p[6];
        p += 8;
        q += 8;
        for (k = 0; k < n; k++) {
            const float x = f_of(p[0]), y = f_of(p[1]), z = f_of(p[2]);
            float tx, ty, tz, iz;
            uint32_t b;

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
            b = 1.0f > tz;
            if (k && b != side) {
                if (!first) {
                    first = p;
                }
                last = p;
            }
            side = b;
            if (b) {
                behind++;
                iz = f_of(0x7F800000u);
            } else {
#ifdef ZD8_EXACT
                iz = zasm_rsqrt(tz * tz);
#else
                iz = 1.0f / f_of(b_of(tz) & 0x7FFFFFFFu);
#endif
            }
            q[0] = p[6];
            { float a = cx + iz * (tx * sx), c = cy + iz * (ty * sy); q[1] = b_of(a); q[2] = b_of(c); }
            q[3] = b_of(iz);
            q[4] = p[7];
            q[6] = p[4];
            q[7] = p[5];
            p += 8;
            q += 8;
        }
        if (behind != 0 && behind != total) {
            /* span in bytes from the first changing vertex's start to the last one's end; (first, last) as the assembly's r10, r11 */
            d8c_near++;
            q = (uint32_t *)njDirectD8NearClip((uintptr_t)rec, (uintptr_t)((last + 8) - first) * 4, (uintptr_t)q, (uintptr_t)first);
        }
    } while (--count);
    *(const uint32_t **)cursor = p;
    return (uintptr_t)q;
}

#ifdef ZD8C_CHECK
static uintptr_t njDirectDrawD8Clip_ref(uintptr_t light, uintptr_t cursor, uintptr_t sq, uintptr_t count)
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
    goto L__ref_D8C;
L__ref_D8C:;
    _zr[15] -= 4;
    *(float *)_zr[15] = _zf0[15];
    _zr[15] -= 4;
    *(float *)_zr[15] = _zf0[14];
    _zr[15] -= 4;
    *(float *)_zr[15] = _zf0[13];
    _zr[15] -= 4;
    *(float *)_zr[15] = _zf0[12];
    _zr[15] -= 4;
    *(uint32_t *)_zr[15] = _zr[14];
    _zr[15] -= 4;
    *(uint32_t *)_zr[15] = _zr[13];
    _zr[15] -= 4;
    *(uint32_t *)_zr[15] = _zr[12];
    _zr[15] -= 4;
    *(uint32_t *)_zr[15] = _zr[11];
    _zr[15] -= 4;
    *(uint32_t *)_zr[15] = _zr[10];
    _zr[15] -= 4;
    *(uint32_t *)_zr[15] = _zr[9];
    _zr[15] -= 4;
    *(uint32_t *)_zr[15] = _zr[8];
    _zr[15] -= 4; *(uint32_t *)_zr[15] = _zpr;
    _zr[9] = *(uint32_t *)_zr[5];
    _zr[4] += (uintptr_t)(intptr_t)20;
    _zf0[12] = *(float *)_zr[4];
    _zr[4] += 4;
    _zf0[13] = *(float *)_zr[4];
    _zr[4] += 4;
    _zf0[14] = *(float *)_zr[4];
    _zr[4] += 4;
    _zf0[15] = *(float *)_zr[4];
    _zr[4] += 4;
L_q_d8_record___njDirectDrawD8Clip:;
    _zr[8] = _zr[9];
    _zr[9] += (uintptr_t)(intptr_t)8;
    _zr[6] += (uintptr_t)(intptr_t)16;
    _zf0[0] = ((float *)_zr[9])[0]; _zf0[1] = ((float *)_zr[9])[1];
    _zr[9] += 8;
    _zf0[2] = ((float *)_zr[9])[0]; _zf0[3] = ((float *)_zr[9])[1];
    _zr[9] += 8;
    _zr[6] -= 8;
    ((float *)_zr[6])[0] = _zf0[0]; ((float *)_zr[6])[1] = _zf0[1];
    _zr[6] -= 8;
    ((float *)_zr[6])[0] = _zf0[2]; ((float *)_zr[6])[1] = _zf0[3];
    _zr[3] = _zr[6];
    _zr[1] = *(uint32_t *)_zr[9];
    _zr[9] += 4;
    _zr[9] += (uintptr_t)(intptr_t)4;
    _zr[6] += (uintptr_t)(intptr_t)32;
    _zr[0] = (uint32_t)(int32_t)0;
    _zr[2] = _zr[1];
    _zr[10] = (uint32_t)(int32_t)0;
    _zr[14] = (uint32_t)(int32_t)0;
    _zf0[4] = ((float *)_zr[9])[0]; _zf0[5] = ((float *)_zr[9])[1];
    _zr[9] += 8;
    _zf0[6] = ((float *)_zr[9])[0]; _zf0[7] = ((float *)_zr[9])[1];
    _zr[9] += 8;
    _zf0[0] = ((float *)_zr[9])[0]; _zf0[1] = ((float *)_zr[9])[1];
    _zr[9] += 8;
    _zf0[2] = ((float *)_zr[9])[0]; _zf0[3] = ((float *)_zr[9])[1];
    _zr[9] += 8;
    { float v0 = _zf0[4], v1 = _zf0[5], v2 = _zf0[6], v3 = _zf0[7];
    _zf0[4] = _zf1[0] * v0 + _zf1[4] * v1 + _zf1[8] * v2 + _zf1[12] * v3;
    _zf0[5] = _zf1[1] * v0 + _zf1[5] * v1 + _zf1[9] * v2 + _zf1[13] * v3;
    _zf0[6] = _zf1[2] * v0 + _zf1[6] * v1 + _zf1[10] * v2 + _zf1[14] * v3;
    _zf0[7] = _zf1[3] * v0 + _zf1[7] * v1 + _zf1[11] * v2 + _zf1[15] * v3;
    }
    _zf0[7] = 1.0f;
    _zT = _zf0[7] > _zf0[6];
    _zr[12] = _zT;
    goto L_q_d8_first___njDirectDrawD8Clip;
L_q_d8_vertex___njDirectDrawD8Clip:;
    _zf0[4] = ((float *)_zr[9])[0]; _zf0[5] = ((float *)_zr[9])[1];
    _zr[9] += 8;
    _zf0[6] = ((float *)_zr[9])[0]; _zf0[7] = ((float *)_zr[9])[1];
    _zr[9] += 8;
    _zf0[0] = ((float *)_zr[9])[0]; _zf0[1] = ((float *)_zr[9])[1];
    _zr[9] += 8;
    _zf0[2] = ((float *)_zr[9])[0]; _zf0[3] = ((float *)_zr[9])[1];
    _zr[9] += 8;
    { float v0 = _zf0[4], v1 = _zf0[5], v2 = _zf0[6], v3 = _zf0[7];
    _zf0[4] = _zf1[0] * v0 + _zf1[4] * v1 + _zf1[8] * v2 + _zf1[12] * v3;
    _zf0[5] = _zf1[1] * v0 + _zf1[5] * v1 + _zf1[9] * v2 + _zf1[13] * v3;
    _zf0[6] = _zf1[2] * v0 + _zf1[6] * v1 + _zf1[10] * v2 + _zf1[14] * v3;
    _zf0[7] = _zf1[3] * v0 + _zf1[7] * v1 + _zf1[11] * v2 + _zf1[15] * v3;
    }
L_q_d8_first___njDirectDrawD8Clip:;
    _zf0[7] = 1.0f;
    _zr[6] += (uintptr_t)(intptr_t)32;
    _zr[6] -= 8;
    ((float *)_zr[6])[0] = _zf0[0]; ((float *)_zr[6])[1] = _zf0[1];
    _zT = _zf0[7] > _zf0[6];
    _zf0[6] = _zf0[6] * _zf0[6];
    _zr[13] = _zT;
    if (!_zT) goto L_q_d8_near_tested___njDirectDrawD8Clip;
    _zf0[6] = 0.0f;
    _zr[0] += (uintptr_t)(intptr_t)1;
L_q_d8_near_tested___njDirectDrawD8Clip:;
    _zf0[6] = zasm_rsqrt(_zf0[6]);
    _zf0[7] = _zf0[15];
    _zT = (uint32_t)_zr[13] == (uint32_t)_zr[12];
    _zr[6] += (uintptr_t)(intptr_t)-4;
    { int _zc1 = _zT;
    _zr[6] -= 4;
    *(float *)_zr[6] = _zf0[3];
    if (_zc1) goto L_q_d8_side_kept___njDirectDrawD8Clip; }
    _zT = (int32_t)_zr[14] > 0;
    _zr[14] = (uint32_t)(int32_t)1;
    _zr[11] = _zr[9];
    if (_zT) goto L_q_d8_side_kept___njDirectDrawD8Clip;
    _zr[10] = _zr[9];
L_q_d8_side_kept___njDirectDrawD8Clip:;
    _zf0[5] = _zf0[5] * _zf0[13];
    _zf0[3] = _zf0[14];
    _zf0[4] = _zf0[4] * _zf0[12];
    _zr[1] -= 1; _zT = (uint32_t)_zr[1] == 0;
    _zr[3] = _zr[6];
    _zf0[0] = _zf0[6];
    _zr[12] = _zr[13];
    _zf0[7] = _zf0[7] + _zf0[0] * _zf0[5];
    _zr[6] -= 4;
    *(float *)_zr[6] = _zf0[6];
    _zf0[3] = _zf0[3] + _zf0[0] * _zf0[4];
    _zr[6] -= 4;
    *(float *)_zr[6] = _zf0[7];
    _zr[6] -= 8;
    ((float *)_zr[6])[0] = _zf0[2]; ((float *)_zr[6])[1] = _zf0[3];
    { int _zc2 = !_zT;
    _zr[6] += (uintptr_t)(intptr_t)32;
    if (_zc2) goto L_q_d8_vertex___njDirectDrawD8Clip; }
    _zT = (uint32_t)_zr[0] == (uint32_t)(int32_t)0;
    { int _zc3 = _zT;
    if (_zc3) goto L_q_d8_next___njDirectDrawD8Clip; }
    _zT = (uint32_t)_zr[2] == (uint32_t)_zr[0];
    if (_zT) goto L_q_d8_next___njDirectDrawD8Clip;
    _zr[15] -= 4;
    *(uint32_t *)_zr[15] = _zr[5];
    _zr[15] -= 4;
    *(uint32_t *)_zr[15] = _zr[7];
    _zr[10] += (uintptr_t)(intptr_t)-32;
    _zr[5] = _zr[11];
    _zr[0] = (uintptr_t)&zsym_njDirectD8NearClip + 0;
    _zr[5] -= _zr[10];
    _zr[4] = _zr[8];
    {
    _zr[7] = _zr[10];
    _zr[0] = (uintptr_t)njDirectD8NearClip((uintptr_t)_zr[4], (uintptr_t)_zr[5], (uintptr_t)_zr[6], (uintptr_t)_zr[7]);
    }
    _zr[6] = _zr[0];
    _zr[7] = *(uint32_t *)_zr[15];
    _zr[15] += 4;
    _zr[5] = *(uint32_t *)_zr[15];
    _zr[15] += 4;
L_q_d8_next___njDirectDrawD8Clip:;
    _zr[7] -= 1; _zT = (uint32_t)_zr[7] == 0;
    if (!_zT) goto L_q_d8_record___njDirectDrawD8Clip;
    *(uint32_t *)_zr[5] = _zr[9];
    _zpr = *(uint32_t *)_zr[15]; _zr[15] += 4;
    _zr[8] = *(uint32_t *)_zr[15];
    _zr[15] += 4;
    _zr[9] = *(uint32_t *)_zr[15];
    _zr[15] += 4;
    _zr[10] = *(uint32_t *)_zr[15];
    _zr[15] += 4;
    _zr[11] = *(uint32_t *)_zr[15];
    _zr[15] += 4;
    _zr[12] = *(uint32_t *)_zr[15];
    _zr[15] += 4;
    _zr[13] = *(uint32_t *)_zr[15];
    _zr[15] += 4;
    _zr[14] = *(uint32_t *)_zr[15];
    _zr[15] += 4;
    _zf0[12] = *(float *)_zr[15];
    _zr[15] += 4;
    _zf0[13] = *(float *)_zr[15];
    _zr[15] += 4;
    _zf0[14] = *(float *)_zr[15];
    _zr[15] += 4;
    _zf0[15] = *(float *)_zr[15];
    _zr[15] += 4;
    _zr[0] = _zr[6];
    goto *_ztbl[_zpr];
_zexit:;
    zasm_xmtrx_store(_zf1);
    return (uintptr_t)_zr[0];
}

extern void zeebo_note(const char *, unsigned);

uintptr_t njDirectDrawD8Clip(uintptr_t light, uintptr_t cursor, uintptr_t sq, uintptr_t count)
{
    static uint32_t A[1 << 16], B[1 << 16];
    static unsigned calls, bad, words, nclip;
    uintptr_t c0 = *(uintptr_t *)cursor, c1 = c0, c2 = c0, e1, e2;
    unsigned i, n;

    for (i = 0; i < (1u << 16); i++) { A[i] = B[i] = 0xA5A5A5A5u; }
    e1 = njDirectDrawD8Clip_ref(light, (uintptr_t)&c1, (uintptr_t)A, count);
    e2 = d8c_new(light, (uintptr_t)&c2, (uintptr_t)B, count);
    calls++;
    if (e1 - (uintptr_t)A != e2 - (uintptr_t)B || c1 != c2) {
        bad++;
    } else {
        n = (unsigned)(e1 - (uintptr_t)A) / 4;
        for (i = 0; i < n; i++) {
            if (A[i] != B[i]) { words++; }
        }
        nclip = d8c_near;
    }
    if ((calls & 255) == 0) {
        zeebo_note("D8C check calls", calls);
        zeebo_note("  size/cursor mismatches", bad);
        zeebo_note("  differing words", words);
        zeebo_note("  calls with clip output", nclip);
    }
    *(uintptr_t *)cursor = c1;
    n = (unsigned)(e1 - (uintptr_t)A) / 4;
    for (i = 0; i < n; i++) { ((uint32_t *)sq)[i] = A[i]; }
    return sq + 4 * n;
}
#else
uintptr_t njDirectDrawD8Clip(uintptr_t light, uintptr_t cursor, uintptr_t sq, uintptr_t count)
{
    return d8c_new(light, cursor, sq, count);
}
#endif
