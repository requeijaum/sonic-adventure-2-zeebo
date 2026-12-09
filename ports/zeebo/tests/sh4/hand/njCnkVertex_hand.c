/* Zeebo replacements for the vertex kernels of the Chunk drawers (sdk/ninja/njCnk*Vertex*.c), whose bodies are SH-4
 * assembly. Read from the assembly: each comment says what the instructions do. The kernels turn a chunk's vertices into
 * entries of the drawer's buffer, 32 bytes each, in the layout nj_cnk.h gives (NJS_CNK_SIMPLE_BUF and its kin). */
#include <nj_cnk.h>
#include <sg_xpt.h>
#include <sh4zam/shz_xmtrx.h>

/* the three kernels of the simple drawer for chunks without normals differ only in the vertex: V has three floats, V1
 * three floats and a word that is skipped, SHV four floats loaded as two 64-bit pairs (FMOV DR4, DR6). each vertex goes through XMTRX
 * as (x, y, z, w) (SHV: a 64-bit load into DRn puts the first word of memory into FRn+1, the way a little-endian double is laid out, so SHV's vector is (in[1], in[0], in[3], in[2]); qemu's SH-4 does it so and the oracle follows it); z is the entry's z, ooz is 1 / z, and x and y are screen coordinates, dist * coordinate * ooz +
 * centre, each product in the asm's order. the entry's inten is 1.0 and its spec 0.0, and nx and ny hold the point's
 * transformed x and y. the asm writes through work->sq (an uncached alias of work->buf, which it invalidates a line at
 * a time with OCBI: nothing to do here). each returns how many vertices have z <= 1 (the test is "1 < z" and it counts
 * on the branch not taken, so a NaN counts too) */
static Sint32 simple_vertex(struct nj_cnk_simple_work *work, int stride_words, int swapped)
{
    const Float *in = (const Float *)work->vertices;
    Float *out = (Float *)work->sq;
    Sint32 near_count = 0;
    Sint32 n;

    for (n = work->nbvertex; n > 0; n--) {
        shz_vec4_t v = swapped ? shz_xmtrx_transform_vec4(shz_vec4_init(in[1], in[0], in[3], in[2]))
                               : shz_xmtrx_transform_vec4(shz_vec4_init(in[0], in[1], in[2], 1.0F));
        Float ooz = 1.0F / v.z;
        Float sx = v.x * work->dist_x;
        Float sy = v.y * work->dist_y;

        in += stride_words;
        out[0] = v.z;
        out[1] = sx * ooz + work->cx;
        out[2] = sy * ooz + work->cy;
        out[3] = ooz;
        out[4] = 1.0F;
        out[5] = 0.0F;
        out[6] = v.x;
        out[7] = v.y;
        out += 8;
        if (!(1.0F < v.z)) {
            near_count++;
        }
    }
    return near_count;
}

/* NJD_CV chunks */
Sint32 njCnkSimpleVertexV(struct nj_cnk_simple_work *work)
{
    return simple_vertex(work, 3, 0);
}

/* NJD_CV_UF and NJD_CV_NF chunks */
Sint32 njCnkSimpleVertexV1(struct nj_cnk_simple_work *work)
{
    return simple_vertex(work, 4, 0);
}

/* NJD_CV_SH chunks */
Sint32 njCnkSimpleVertexSHV(struct nj_cnk_simple_work *work)
{
    return simple_vertex(work, 4, 1);
}
