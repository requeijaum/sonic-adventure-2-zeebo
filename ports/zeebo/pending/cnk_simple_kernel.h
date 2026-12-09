/* Shared bodies of the hand-written Simple Chunk vertex kernels (njCnkSimpleVertex{V,V1,VD8,VN,VN1,VND8,VNNF}.c in this
 * directory). The Dreamcast kernels (sdk/ninja/njCnkSimpleVertex*.c, SH-4 assembly) project work->nbvertex vertices from
 * work->vertices into 32-byte entries {z, x, y, ooz, inten, spec, nx, ny} at work->sq (VNNF: at work->buf, by index).
 * Like cnk_easy_kernel.h this keeps the matrix, the light and the screen constants in locals and does only the terms
 * that matter: w is 1 (point) or 0 (normal), so a transformed coordinate is m0*a + m4*b + m8*c [+ m12]; the matrix's
 * fourth row is never needed.
 *
 *   1/z and dot^17 are cs_rcp and cs_pow17 (cnk_simple_math.c), in fixed point; every other operation is libgcc's, which
 *   is hard to beat (see there).
 *   x, y, z: the point turned by the matrix. sx = (x*dist_x)*ooz + cx, sy likewise, ooz = 1/z; the entry holds z, sx,
 *   sy, ooz, then inten, spec, nx, ny:
 *     CS_PLAIN:  inten 1.0, spec 0, (nx, ny) = (x, y), the point turned;
 *     CS_D8:     inten the vertex's word, bits unchanged, spec 0, (nx, ny) = (x, y);
 *     CS_LIT:    (nx, ny, nz) the normal turned (w = 0), inten = dot = (lx*nx + ly*ny) + lz*nz with l the light times
 *                work->inten (NOT clamped: a negative part is kept), spec = dot^17 (four squarings and one product, as
 *                the asm; a zero dot is shortcut to its own bits, which is what the asm's product gives);
 *     CS_LIT_D8: nx, ny as CS_LIT, inten the vertex's word, spec NOT written (keeps what the entry held).
 * count: how many entries have z <= 1 (written in the asm as a branch over "z > 1", so a NaN counts), except njCnkSimpleVertexVN,
 * which counts z < 1 (a NaN does not). Float order is integer order on the bits for positive floats; a negative one is
 * a negative sign-magnitude; any NaN is above 0x7F800000 in magnitude. */
#ifndef CNK_SIMPLE_KERNEL_H
#define CNK_SIMPLE_KERNEL_H
#include <nj_cnk.h>
#include <sg_xpt.h>
#include <stdint.h>
#include <sh4zam/shz_xmtrx.h>

#include "cnk_simple_math.h"

enum { CS_PLAIN, CS_D8, CS_LIT, CS_LIT_D8 };

/* z > 1.0f for non-NaN, false for NaN */
static inline int cs_z_far(float z)
{
    union { float f; int32_t i; } c;

    c.f = z;
    return c.i > 0x3F800000 && c.i <= 0x7F800000;
}

/* z < 1.0f for non-NaN, false for NaN: below 0x3F800000 as unsigned (positive ones), or a negative non-NaN */
static inline int cs_z_below1(float z)
{
    union { float f; uint32_t u; } c;

    c.f = z;
    return c.u < 0x3F800000u || (c.u >= 0x80000000u && c.u <= 0xFF800000u);
}

static inline uint32_t cs_bits(float f)
{
    union { float f; uint32_t u; } c;

    c.f = f;
    return c.u;
}

static inline float cs_float(uint32_t u)
{
    union { float f; uint32_t u; } c;

    c.u = u;
    return c.f;
}

/* d^17 as the asm computes it (four squarings and a product, float bits): cs_pow17 in cnk_simple_math.c does it in
 * fixed point, one rounding. A +-0 is shortcut, which is what the asm's product gives (d's own sign). */
static inline uint32_t cs_spec(float d)
{
    return cs_pow17(d);
}

static inline __attribute__((always_inline)) Sint32
cs_vertex(struct nj_cnk_simple_work *work, int stride, int mode, int word_at, int below1)
{
    shz_mat4x4_t mat;
    const float *m = (const float *)&mat;
    const float *in = (const float *)work->vertices;
    uint32_t *out = (uint32_t *)work->sq;
    const float dist_x = work->dist_x, dist_y = work->dist_y, cx = work->cx, cy = work->cy;
    float lx = 0.0F, ly = 0.0F, lz = 0.0F;
    Sint32 count = 0;
    Sint32 n;
    const int lit = mode == CS_LIT || mode == CS_LIT_D8;

    shz_xmtrx_store_4x4(&mat);
    if (mode == CS_LIT) {
        const float s = work->inten;

        lx = work->light.x * s;
        ly = work->light.y * s;
        lz = work->light.z * s;
    }
    {
        const float m0 = m[0], m4 = m[4], m8 = m[8], m1 = m[1], m5 = m[5], m9 = m[9];   /* the normal turns by these */
        float x0 = m[0], x1 = m[4], x2 = m[8], x3 = m[12];
        float y0 = m[1], y1 = m[5], y2 = m[9], y3 = m[13];
        const float z0 = m[2], z1 = m[6], z2 = m[10], z3 = m[14];
        /* a lit entry holds no turned point, only the screen position: scaling the matrix's x and y rows by dist_x and
         * dist_y turns the two multiplications per vertex into eight per call (worth it from about 4 vertices up) */
        const int fold = lit && work->nbvertex >= 8;

        if (fold) {
            x0 *= dist_x; x1 *= dist_x; x2 *= dist_x; x3 *= dist_x;
            y0 *= dist_y; y1 *= dist_y; y2 *= dist_y; y3 *= dist_y;
        }
        for (n = work->nbvertex; n > 0; n--) {
            const float px = in[0], py = in[1], pz = in[2];
            const float x = x0 * px + x1 * py + x2 * pz + x3;
            const float y = y0 * px + y1 * py + y2 * pz + y3;
            const float z = z0 * px + z1 * py + z2 * pz + z3;
            const float ooz = cs_float(cs_rcp(z));
            float nx = x, ny = y;

            if (lit) {
                const float qx = in[3], qy = in[4], qz = in[5];

                nx = m0 * qx + m4 * qy + m8 * qz;
                ny = m1 * qx + m5 * qy + m9 * qz;
                if (mode == CS_LIT) {
                    const float nz = z0 * qx + z1 * qy + z2 * qz;
                    const float dot = (lx * nx + ly * ny) + lz * nz;

                    out[4] = cs_bits(dot);
                    out[5] = cs_spec(dot);
                }
            }
            if (mode == CS_PLAIN) {
                out[4] = 0x3F800000u;
                out[5] = 0;
            } else if (mode == CS_D8) {
                out[4] = ((const uint32_t *)in)[word_at];
                out[5] = 0;
            } else if (mode == CS_LIT_D8) {
                out[4] = ((const uint32_t *)in)[word_at];
            }
            out[0] = cs_bits(z);
            out[1] = cs_bits(fold ? x * ooz + cx : (x * dist_x) * ooz + cx);
            out[2] = cs_bits(fold ? y * ooz + cy : (y * dist_y) * ooz + cy);
            out[3] = cs_bits(ooz);
            out[6] = cs_bits(nx);
            out[7] = cs_bits(ny);
            count += below1 ? cs_z_below1(z) : !cs_z_far(z);
            in += stride;
            out += 8;
        }
    }
    return count;
}

/* NJD_CV_VN_NF: a vertex is its point (3 words), its normal (3) and a word: the entry's index in the low halfword
 * (signed), a weight in the high one (0..65535, times 0x3B808080 as float, the largest float below 1/255). By
 * CNK_FLAGS(head) the series' first chunk (0) stores weight*value, the middle ones (1) add it, the last (anything else)
 * adds it, then makes the entry as cs_vertex's CS_LIT does, from the sums, and counts as the asm does (z <= 1).
 * The sums sit in words 0-2 (point) and 4-6 (normal); the first chunk also stores the weight in word 3, which nothing
 * reads (the last chunk rewrites it) and leaves word 7 alone, where the asm leaves the normal's w column.
 * A weight is converted and scaled once per run of equal ones. */
static inline __attribute__((always_inline)) Sint32
cs_vertex_nf(struct nj_cnk_simple_work *work, Sint32 head)
{
    shz_mat4x4_t mat;
    const float *m = (const float *)&mat;
    const float *in = (const float *)work->vertices;
    uint8_t *buf = (uint8_t *)work->buf;
    const float dist_x = work->dist_x, dist_y = work->dist_y, cx = work->cx, cy = work->cy;
    const float s = work->inten;
    const float lx = work->light.x * s, ly = work->light.y * s, lz = work->light.z * s;
    const int flags = CNK_FLAGS(head);
    uint32_t last_weight = 0xFFFFFFFFu;
    float w = 0.0F;
    Sint32 count = 0;
    Sint32 n;

    shz_xmtrx_store_4x4(&mat);
    {
        const float x0 = m[0], x1 = m[4], x2 = m[8], x3 = m[12];
        const float y0 = m[1], y1 = m[5], y2 = m[9], y3 = m[13];
        const float z0 = m[2], z1 = m[6], z2 = m[10], z3 = m[14];
        const float scale = cs_float(0x3B808080u);

        for (n = work->nbvertex; n > 0; n--) {
            const float px = in[0], py = in[1], pz = in[2];
            const float qx = in[3], qy = in[4], qz = in[5];
            const uint32_t word = ((const uint32_t *)in)[6];
            float *e = (float *)(buf + ((int32_t)(int16_t)word) * 32);
            const uint32_t wi = word >> 16;
            float x = x0 * px + x1 * py + x2 * pz + x3;
            float y = y0 * px + y1 * py + y2 * pz + y3;
            float z = z0 * px + z1 * py + z2 * pz + z3;
            float nx = x0 * qx + x1 * qy + x2 * qz;
            float ny = y0 * qx + y1 * qy + y2 * qz;
            float nz = z0 * qx + z1 * qy + z2 * qz;

            in += 7;
            if (wi != last_weight) {
                last_weight = wi;
                w = (float)wi * scale;
            }
            if (flags == 0) {
                e[0] = x * w;
                e[1] = y * w;
                e[2] = z * w;
                e[3] = w;
                e[4] = nx * w;
                e[5] = ny * w;
                e[6] = nz * w;
                continue;
            }
            x = e[0] + w * x;
            y = e[1] + w * y;
            z = e[2] + w * z;
            nx = e[4] + w * nx;
            ny = e[5] + w * ny;
            nz = e[6] + w * nz;
            if (flags == 1) {
                e[0] = x;
                e[1] = y;
                e[2] = z;
                e[4] = nx;
                e[5] = ny;
                e[6] = nz;
                continue;
            }
            {
                const float ooz = cs_float(cs_rcp(z));
                const float dot = (lx * nx + ly * ny) + lz * nz;

                e[0] = z;
                e[1] = (x * dist_x) * ooz + cx;
                e[2] = (y * dist_y) * ooz + cy;
                e[3] = ooz;
                e[4] = dot;
                ((uint32_t *)e)[5] = cs_spec(dot);
                e[6] = nx;
                e[7] = ny;
                count += !cs_z_far(z);
            }
        }
    }
    return count;
}
#endif
