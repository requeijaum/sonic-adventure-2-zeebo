/* Hand-written njCnkSimpleTexture (the intensity-lit textured strips, NJD_CS_UVN and NJD_CS_UVH); replaces the SH-4 assembly of
 * sdk/ninja/njCnkSimpleTexture.c, checked against it by tests/sh4/cases/cnksimple.c.
 *
 * A strip is a length (negative: reversed winding), then vertices of {index, u, v} (halfwords), the third on followed by
 * (nbstrip >> 14) & 3 user halfwords. Each triangle (a, b, c) of it is tested for facing: ((ya-yb)*(xc-xb) -
 * (yc-yb)*(xa-xb)) times a sign, which starts at +1 (-1 where _nj_control_3d_flag_ has bit 31, or the length is negative)
 * and flips with each triangle, is negative for a visible one. A run of visible triangles is sent as one strip of
 * vertices to the store queue (each triangle sends its vertex b; the run's first sends a too, its last c, with the
 * end-of-strip control word); a hidden one ends the run.
 * A sent vertex is 8 words: control, the entry's x, y and ooz bits, u and v (halfword times uvscale), max(ambient, inten +
 * ambient) and the entry's spec bits.
 *
 * What differs from the machine-translated body, besides keeping the state in locals instead of a rebuilt register file:
 *  - the facing test compares the two products (area < 0 iff p1 < p2, or p2 < p1 with the sign flipped) in integer, and
 *    reuses the previous triangle's c-b as the next one's a-b negated (the same float, a-b being -(b-a)): two subtractions
 *    per triangle, not five;
 *  - u and v are converted and scaled in integer when uvscale is a positive power of two (the game's 1/256 and 1/1024),
 *    where int -> float and the product are exact, and only for the vertices sent;
 *  - with ambient +0, inten + ambient and the clamp are one test of the sign bit. */
#include <nj_cnk.h>
#include <ninja.h>
#include <sg_xpt.h>
#include <stdint.h>

Uint32 *njCnkSimpleTexture(Sint16 *strips, NJS_CNK_SIMPLE_BUF *buf, Uint32 nbstrip, Uint32 *sq, Float ambient,
                           Float uvscale);

static inline uint32_t tx_bits(float f)
{
    union { float f; uint32_t u; } c;

    c.f = f;
    return c.u;
}

static inline float tx_float(uint32_t u)
{
    union { float f; uint32_t u; } c;

    c.u = u;
    return c.f;
}

/* a < b for non-NaN floats, false for a NaN; the key is sign-magnitude turned into two's complement (+0 = -0) */
static inline int tx_lt(float fa, float fb)
{
    const uint32_t a = tx_bits(fa), b = tx_bits(fb);
    const uint32_t ma = a & 0x7FFFFFFFu, mb = b & 0x7FFFFFFFu;
    const int32_t ka = (int32_t)(a & 0x80000000u ? -(int32_t)ma : (int32_t)ma);
    const int32_t kb = (int32_t)(b & 0x80000000u ? -(int32_t)mb : (int32_t)mb);

    return ma <= 0x7F800000u && mb <= 0x7F800000u && ka < kb;
}

/* float(v) * 2^k as bits, v a signed halfword, where 2^k keeps the product normal */
static inline uint32_t tx_i16_pow2(int32_t v, int32_t k)
{
    uint32_t m, lz;

    if (v == 0) {
        return 0;
    }
    m = (uint32_t)(v < 0 ? -v : v);
    lz = (uint32_t)__builtin_clz(m);
    return ((uint32_t)v & 0x80000000u) | ((uint32_t)(127 + 31 - (int32_t)lz + k) << 23) | (((m << lz) << 1) >> 9);
}

struct tx_ctx {
    uint32_t amb;       /* ambient's bits */
    float ambient;
    int ambient_zero;   /* bits == +0 */
    int pow2;           /* uvscale is 2^k, k in [-126, 100], positive */
    int32_t k;
    float uvscale;
};

/* sends entry e to q, with its uv, and control word ctrl; returns q after it */
static __attribute__((noinline)) uint32_t *tx_send(uint32_t *q, const uint32_t *e, int32_t u, int32_t v, uint32_t ctrl,
                                const struct tx_ctx *c)
{
    uint32_t color = e[4];

    if (c->ambient_zero) {
        /* inten + 0 is inten (-0 gives +0), and a negative part clamps to ambient, +0; a NaN stays */
        if ((color & 0x80000000u) && (color & 0x7FFFFFFFu) <= 0x7F800000u) {
            color = 0;
        }
    } else {
        const float s = tx_float(color) + c->ambient;
        const uint32_t sb = tx_bits(s);

        /* ambient > s: false for a NaN on either side */
        color = sb;
        if (tx_lt(s, c->ambient)) {
            color = c->amb;
        }
    }
    q[0] = ctrl;
    q[1] = e[1];
    q[2] = e[2];
    q[3] = e[3];
    if (c->pow2) {
        q[4] = tx_i16_pow2(u, c->k);
        q[5] = tx_i16_pow2(v, c->k);
    } else {
        q[4] = tx_bits((float)u * c->uvscale);
        q[5] = tx_bits((float)v * c->uvscale);
    }
    q[6] = color;
    q[7] = e[5];
    return q + 8;
}

Uint32 *njCnkSimpleTexture(Sint16 *strips, NJS_CNK_SIMPLE_BUF *buf, Uint32 nbstrip, Uint32 *sq, Float ambient,
                           Float uvscale)
{
    const uint32_t flag = _nj_control_3d_flag_;
    const uint32_t ufo = (nbstrip >> 14) & 3;
    const Sint16 *s = strips;
    uint32_t *q = sq;
    Sint32 nstrip = (Sint32)(nbstrip & 0x3FFF);
    Sint32 drawn = 0, calc = 0;
    struct tx_ctx c;
    const uint32_t sb = tx_bits(uvscale);
    const uint32_t *base = (const uint32_t *)buf;

    c.amb = tx_bits(ambient);
    c.ambient = ambient;
    c.ambient_zero = c.amb == 0;
    c.uvscale = uvscale;
    c.pow2 = (sb & 0x807FFFFFu) == 0 && (sb >> 23) >= 1 && (sb >> 23) <= 227;
    c.k = (int32_t)(sb >> 23) - 127;

    for (; nstrip > 0; nstrip--) {
        Sint32 len = s[0];
        const uint32_t *ea = base + s[1] * 8, *eb = base + s[4] * 8;
        int32_t ua = s[2], va = s[3], ub = s[5], vb = s[6];
        int neg = (int)(flag >> 31);
        Sint32 tri, run = 0;
        float d2x = 0.0F, d2y = 0.0F;
        int first = 1;

        s += 7;
        if (len < 0) {
            len = -len;
            neg ^= 1;
        }
        calc += len;
        for (tri = len - 2; tri > 0; tri--) {
            const uint32_t *ec = base + s[0] * 8;
            const int32_t uc = s[1], vc = s[2];
            const float *pb = (const float *)eb, *pc = (const float *)ec;
            float d1x, d1y;
            int visible;

            s += 3 + ufo;
            if (first) {
                const float *pa = (const float *)ea;

                d1x = pa[1] - pb[1];
                d1y = pa[2] - pb[2];
                first = 0;
            } else {
                d1x = -d2x;
                d1y = -d2y;
            }
            d2x = pc[1] - pb[1];
            d2y = pc[2] - pb[2];
            {
                const float p1 = d1y * d2x, p2 = d1x * d2y;

                visible = neg ? tx_lt(p2, p1) : tx_lt(p1, p2);
            }
            neg ^= 1;
            if (visible) {
                if (run == 0) {
                    q = tx_send(q, ea, ua, va, 0xE0000000u, &c);
                    run = 1;
                }
                q = tx_send(q, eb, ub, vb, 0xE0000000u, &c);
                run++;
            } else if (run) {
                q = tx_send(q, eb, ub, vb, 0xF0000000u, &c);
                drawn += run + 1;
                run = 0;
            }
            ea = eb;
            ua = ub;
            va = vb;
            eb = ec;
            ub = uc;
            vb = vc;
        }
        if (run) {
            q = tx_send(q, eb, ub, vb, 0xF0000000u, &c);
            drawn += run + 1;
        }
    }
    _nj_draw_polygon_ += drawn;
    _nj_calc_polygon_ += calc;
    return q;
}
