/* njCnkEasyVertex{V,V1,VD8,VN,VN1,VND8}: sdk/ninja/njCnkEasyVertex*.c (SH-4 asm, FTRV and FIPR) against the hand-written C in
 * ports/zeebo/pending (njCnkEasyVertex*.c over cnk_easy_kernel.h). Needs the patched qemu. 16-byte entries {x, y, ooz,
 * inten}; the D8 word must come back bit for bit (tag w_), the lit inten is a float.
 * sh4: build/dc/sdk/ninja/njCnkEasyVertexV.o build/dc/sdk/ninja/njCnkEasyVertexV1.o build/dc/sdk/ninja/njCnkEasyVertexVD8.o build/dc/sdk/ninja/njCnkEasyVertexVN.o build/dc/sdk/ninja/njCnkEasyVertexVN1.o build/dc/sdk/ninja/njCnkEasyVertexVND8.o
 * zeebo: ports/zeebo/src/njCnkEasyVertexV.c ports/zeebo/src/njCnkEasyVertexV1.c ports/zeebo/src/njCnkEasyVertexVD8.c ports/zeebo/src/njCnkEasyVertexVN.c ports/zeebo/src/njCnkEasyVertexVN1.c ports/zeebo/src/njCnkEasyVertexVND8.c ports/zeebo/tests/sh4/xmtrx_host.c ports/zeebo/src/libm_zeebo.c
 * (ulps 32 for x and y: a sum of terms near 300 that cancels to a small value, truncated on the SH-4, rounded here)
 * ulps: 32 */
#include "../oracle.h"

/* the kernels read the SDK's struct: 32-bit addresses on the SH-4, real pointers on the 64-bit host */
#ifdef __sh__
typedef unsigned ADDR;
#define TOADDR(p) ((unsigned)(unsigned long)(p))
#else
typedef void *ADDR;
#define TOADDR(p) ((void *)(p))
#endif

struct work {
    float light[3];
    float inten, ambient;
    int nbvertex;
    ADDR vertices;
    ADDR buf;
    ADDR sq;
    float dist_x, dist_y, cx, cy;
    unsigned reserved[3];
};

int njCnkEasyVertexV(struct work *w);
int njCnkEasyVertexV1(struct work *w);
int njCnkEasyVertexVD8(struct work *w);
int njCnkEasyVertexVN(struct work *w);
int njCnkEasyVertexVN1(struct work *w);
int njCnkEasyVertexVND8(struct work *w);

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

static float verts[24 * 8];
static float buf[24 * 8] __attribute__((aligned(32)));

void oracle_run(void)
{
    static const int stride[6] = {3, 4, 4, 6, 7, 7};
    int round;

    for (round = 0; round < 72; round++) {
        int kind = round / 12; /* V, V1, VD8, VN, VN1, VND8 */
        int st = stride[kind];
        int lit = kind == 3 || kind == 4;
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
        for (i = 0; i < n * st; i++) {
            verts[i] = rndf(12.0F);
        }
        for (i = 0; i < n; i++) {
            if (lit) {
                verts[i * st + 3] = rndf(1.0F);   /* the normal */
                verts[i * st + 4] = rndf(1.0F);
                verts[i * st + 5] = rndf(1.0F);
            }
            if (kind == 2) {
                ((unsigned *)verts)[i * st + 3] = 0x80000000u | rnd() << 8 | (unsigned)i;  /* ARGB: any bits */
            } else if (kind == 5) {
                ((unsigned *)verts)[i * st + 6] = 0xFF000000u | rnd() << 8 | (unsigned)i;
            }
        }
        for (i = 0; i < 24 * 8; i++) {
            buf[i] = 0.0F;
        }
        w.light[0] = rndf(1.0F);
        w.light[1] = rndf(1.0F);
        w.light[2] = rndf(1.0F);
        w.inten = -(0.5F + rndf(0.25F));
        w.ambient = 0.25F + rndf(0.125F);
        w.nbvertex = n;
        w.vertices = TOADDR(verts);
        w.buf = TOADDR(buf);
        w.sq = TOADDR(buf);
        w.dist_x = 500.0F;
        w.dist_y = (round & 2) ? 375.0F : 500.0F;
        w.cx = 320.0F;
        w.cy = 240.0F;
        switch (kind) {
        case 0: near = njCnkEasyVertexV(&w); break;
        case 1: near = njCnkEasyVertexV1(&w); break;
        case 2: near = njCnkEasyVertexVD8(&w); break;
        case 3: near = njCnkEasyVertexVN(&w); break;
        case 4: near = njCnkEasyVertexVN1(&w); break;
        default: near = njCnkEasyVertexVND8(&w); break;
        }
        emit("near", (unsigned)near);
        for (i = 0; i < n * 4; i++) {
            emit((kind == 2 || kind == 5) && (i & 3) == 3 ? "w_inten" : "f_buf", fbits(buf[i]));
        }
    }
}
