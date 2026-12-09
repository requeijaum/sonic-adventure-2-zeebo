/* Shared body of the hand-written Easy Chunk vertex kernels (njCnkEasyVertex{V,V1,VD8,VN,VN1,VND8}.c in this
 * directory). The Dreamcast kernels (sdk/ninja/njCnkEasyVertex*.c, SH-4 assembly) project work->nbvertex vertices
 * from work->vertices into 16-byte entries {x, y, ooz, inten} at work->sq, and return how many have z <= 1 (the test
 * is "z > 1" taken as a branch over the increment, so a NaN counts too). The machine-translated bodies in gen/
 * rebuild the SH-4's register file on every call (zero-filled arrays, XMTRX copied in and out) and do every
 * FIPR/FTRV as a four-term soft-float sum; this one keeps the matrix, the turned light and the screen constants in
 * locals, and does only the terms that matter: w is 1, so a transformed coordinate is m0*x + m4*y + m8*z + m12
 * (the same left-to-right sum the translation makes), and the fourth row is never needed.
 *
 *   MODE_PLAIN: entry's inten is 1.0.    MODE_D8: inten is the vertex's ARGB word, bits unchanged.
 *   MODE_LIT: inten = max(ambient, dot) where dot = ((L'x*nx + L'y*ny) + L'z*nz) + ambient, L' = light turned by the
 *             matrix's transpose (L'x = lx*m0 + ly*m1 + lz*m2, L'y with m4..m6, L'z with m8..m10), times work->inten.
 * stride is the vertex size in words; the point is first, the normal (lit) next, the word (D8) last. */
#ifndef CNK_EASY_KERNEL_H
#define CNK_EASY_KERNEL_H
#include <nj_cnk.h>
#include <sg_xpt.h>
#include <stdint.h>
#include <sh4zam/shz_xmtrx.h>

enum { CNK_PLAIN, CNK_D8, CNK_LIT };

/* z > 1.0f for non-NaN, false for NaN (the asm's "z > 1" is false then): float order is integer order on the bits
 * for positive floats; a negative one is a negative int, and any NaN is above 0x7F800000 */
static inline int cnk_z_far(float z)
{
    union { float f; int32_t i; } c;

    c.f = z;
    return c.i > 0x3F800000 && c.i <= 0x7F800000;
}

static inline __attribute__((always_inline)) Sint32
cnk_easy_vertex(struct nj_cnk_easy_work *work, int stride, int mode, int word_at)
{
    shz_mat4x4_t mat;
    const float *m = (const float *)&mat;
    const float *in = (const float *)work->vertices;
    uint32_t *out = (uint32_t *)work->sq;
    const float dist_x = work->dist_x, dist_y = work->dist_y, cx = work->cx, cy = work->cy;
    float lx = 0.0F, ly = 0.0F, lz = 0.0F, ambient = work->ambient;
    Sint32 near_count = 0;
    Sint32 n;

    shz_xmtrx_store_4x4(&mat);
    if (mode == CNK_LIT) {
        float s = work->inten;

        lx = (work->light.x * m[0] + work->light.y * m[1] + work->light.z * m[2]) * s;
        ly = (work->light.x * m[4] + work->light.y * m[5] + work->light.z * m[6]) * s;
        lz = (work->light.x * m[8] + work->light.y * m[9] + work->light.z * m[10]) * s;
    }
    {
        const float x0 = m[0], x1 = m[4], x2 = m[8], x3 = m[12];
        const float y0 = m[1], y1 = m[5], y2 = m[9], y3 = m[13];
        const float z0 = m[2], z1 = m[6], z2 = m[10], z3 = m[14];

        for (n = work->nbvertex; n > 0; n--) {
            float px = in[0], py = in[1], pz = in[2];
            float x = x0 * px + x1 * py + x2 * pz + x3;
            float y = y0 * px + y1 * py + y2 * pz + y3;
            float z = z0 * px + z1 * py + z2 * pz + z3;
            float ooz = 1.0F / z;
            float inten_f = 1.0F;
            uint32_t inten_u;
            union { float f; uint32_t u; } o, sx, sy;

            if (mode == CNK_LIT) {
                float dot = lx * in[3] + ly * in[4] + lz * in[5] + ambient;

                inten_f = dot > ambient ? dot : ambient;
            }
            o.f = inten_f;
            inten_u = mode == CNK_D8 ? ((const uint32_t *)in)[word_at] : o.u;
            sx.f = (x * dist_x) * ooz + cx;
            sy.f = (y * dist_y) * ooz + cy;
            in += stride;
            near_count += !cnk_z_far(z);
            {
                union { float f; uint32_t u; } oz;

                oz.f = ooz;
                out[0] = sx.u;
                out[1] = sy.u;
                out[2] = oz.u;
                out[3] = inten_u;
            }
            out += 4;
        }
    }
    return near_count;
}
#endif
