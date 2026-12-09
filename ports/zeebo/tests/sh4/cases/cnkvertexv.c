/* njCnkSimpleVertexV, V1 and SHV: sdk/ninja/njCnkSimpleVertex{V,V1,SHV}.c (SH-4 asm, FTRV) against ports/zeebo/src/njCnkVertex_zeebo.c.
 * Needs the patched qemu.
 * sh4: build/dc/sdk/ninja/njCnkSimpleVertexV.o build/dc/sdk/ninja/njCnkSimpleVertexV1.o build/dc/sdk/ninja/njCnkSimpleVertexSHV.o
 * zeebo: ports/zeebo/src/gen/njCnkSimpleVertexV.c ports/zeebo/src/gen/njCnkSimpleVertexV1.c ports/zeebo/src/gen/njCnkSimpleVertexSHV.c ports/zeebo/tests/sh4/xmtrx_host.c ports/zeebo/src/libm_zeebo.c
 * ulps: 16 */
#include "../oracle.h"

struct work {
    float light[3];
    float inten, ambient;
    int nbvertex;
    unsigned vertices;   /* 32-bit addresses, as on the SH-4 and the ARM: the host build is non-PIE so statics sit low */
    unsigned buf;
    unsigned sq;
    float dist_x, dist_y, cx, cy;
    unsigned reserved[3];
};

int njCnkSimpleVertexV(struct work *w);
int njCnkSimpleVertexV1(struct work *w);
int njCnkSimpleVertexSHV(struct work *w);

#ifdef __sh__
/* XMTRX := m: swap the banks, load the back one (now FR0 to FR15), swap again */
void oracle_set_xmtrx(const float *m)
{
    __asm__ volatile("frchg\n\t"
                     "fmov.s @%0+,fr0\n\tfmov.s @%0+,fr1\n\tfmov.s @%0+,fr2\n\tfmov.s @%0+,fr3\n\t"
                     "fmov.s @%0+,fr4\n\tfmov.s @%0+,fr5\n\tfmov.s @%0+,fr6\n\tfmov.s @%0+,fr7\n\t"
                     "fmov.s @%0+,fr8\n\tfmov.s @%0+,fr9\n\tfmov.s @%0+,fr10\n\tfmov.s @%0+,fr11\n\t"
                     "fmov.s @%0+,fr12\n\tfmov.s @%0+,fr13\n\tfmov.s @%0+,fr14\n\tfmov.s @%0+,fr15\n\t"
                     "frchg"
                     : "+r"(m)
                     :
                     : "memory", "fr0", "fr1", "fr2", "fr3", "fr4", "fr5", "fr6", "fr7", "fr8", "fr9", "fr10", "fr11",
                       "fr12", "fr13", "fr14", "fr15");
}
#else
void oracle_set_xmtrx(const float *m);
#endif

static float verts[24 * 4];
static float buf[24 * 8] __attribute__((aligned(32)));

void oracle_run(void)
{
    int round;

    for (round = 0; round < 36; round++) {
        int kind = round / 12; /* 0: V, 1: V1, 2: SHV */
        int stride = kind == 0 ? 3 : 4;
        float m[16];
        struct work w;
        int i;
        int n = 3 + round % 12;
        int near;

        for (i = 0; i < 16; i++) {
            m[i] = (i % 5 == 0) ? 1.0F + rndf(0.25F) : rndf(0.25F);
        }
        m[12] = rndf(5.0F);
        m[13] = rndf(5.0F);
        m[14] = (round & 1) ? 40.0F + rndf(20.0F) : rndf(4.0F);   /* some rounds put vertices behind the eye */
        oracle_set_xmtrx(m);
        for (i = 0; i < n * stride; i++) {
            verts[i] = rndf(12.0F);
        }
        if (kind == 2) {
            for (i = 0; i < n; i++) {
                verts[i * 4 + 3] = 1.0F + rndf(0.5F); /* the w */
            }
        }
        for (i = 0; i < 24 * 8; i++) {
            buf[i] = 0.0F;
        }
        w.nbvertex = n;
        w.vertices = (unsigned)(unsigned long)verts;
        w.buf = (unsigned)(unsigned long)buf;
        w.sq = (unsigned)(unsigned long)buf;
        w.dist_x = 500.0F;
        w.dist_y = (round & 2) ? 375.0F : 500.0F;
        w.cx = 320.0F;
        w.cy = 240.0F;
        near = kind == 0 ? njCnkSimpleVertexV(&w) : kind == 1 ? njCnkSimpleVertexV1(&w) : njCnkSimpleVertexSHV(&w);
        emit("near", (unsigned)near);
        for (i = 0; i < n * 8; i++) {
            emit("f_buf", fbits(buf[i]));
        }
    }
}
