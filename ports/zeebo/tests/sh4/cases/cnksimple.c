/* njCnkSimpleVertex{V,V1,VD8,VN,VN1,VND8,VNNF} and njCnkSimpleTexture: sdk/ninja/njCnkSimple*.c (SH-4 asm, FTRV, FIPR and
 * pair moves) against the hand-written C in ports/zeebo/pending (njCnkSimple*.c over cnk_simple_kernel.h). Needs the patched
 * qemu. 32-byte entries {z, x, y, ooz, inten, spec, nx, ny}; a D8 word, a VND8 spec (not written) and the words the
 * texture kernel copies must come back bit for bit (tag w_), the rest is a float (f_). VNNF is run as a series: the first
 * chunk, a middle one and the last, all on one buffer, comparing it after each (the first and middle chunks leave
 * word 7, and the middle one word 3, alone; word 7 after the first, where the asm leaves the normal's w column, is not
 * compared). The texture kernel is run on strips with ties, reversed windings, the three ambient forms, user halfwords, power of two
 * and other uvscales.
 * sh4: build/dc/sdk/ninja/njCnkSimpleVertexV.o build/dc/sdk/ninja/njCnkSimpleVertexV1.o build/dc/sdk/ninja/njCnkSimpleVertexVD8.o build/dc/sdk/ninja/njCnkSimpleVertexVN.o build/dc/sdk/ninja/njCnkSimpleVertexVN1.o build/dc/sdk/ninja/njCnkSimpleVertexVND8.o build/dc/sdk/ninja/njCnkSimpleVertexVNNF.o build/dc/sdk/ninja/njCnkSimpleTexture.o
 * zeebo: ports/zeebo/src/njCnkSimpleVertexV.c ports/zeebo/src/njCnkSimpleVertexV1.c ports/zeebo/src/njCnkSimpleVertexVD8.c ports/zeebo/src/njCnkSimpleVertexVN.c ports/zeebo/src/njCnkSimpleVertexVN1.c ports/zeebo/src/njCnkSimpleVertexVND8.c ports/zeebo/src/njCnkSimpleVertexVNNF.c ports/zeebo/src/njCnkSimpleTexture.c ports/zeebo/src/cnk_simple_math.c ports/zeebo/tests/sh4/xmtrx_host.c ports/zeebo/src/libm_zeebo.c
 * (ulps 32: x and y are sums of terms near 300 that cancel to a small value, truncated on the SH-4, rounded here; the light's part
 * is a 3-term FIPR (the SH-4 sums it in its own order); spec is that part to the 17th power, which an error of an ulp in it
 * multiplies by 17, so a spec ulps allowance of 32 holds only where the part is within about 1-2 ulps)
 * tag: f_pt abs=3e-4
 * tag: f_scr abs=0.05
 * tag: f_nrm abs=1e-5
 * tag: f_spec ulps=1024 abs=1e-9
 * (f_pt: a point's weighted sum, terms up to ~60, f_nrm: a normal's or the light part, terms up to ~1.5: sums of such cancel to
 * values where an ulps count means nothing (f_scr: sx and sy, a 320 plus a term that may be thousands: 0.05 pixel), so they pass within 32 ulps or an absolute 3e-4 / 1e-5, about 32 ulps of the terms)
 * ulps: 32 */
#include "../oracle.h"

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

int njCnkSimpleVertexV(struct work *w);
int njCnkSimpleVertexV1(struct work *w);
int njCnkSimpleVertexVD8(struct work *w);
int njCnkSimpleVertexVN(struct work *w);
int njCnkSimpleVertexVN1(struct work *w);
int njCnkSimpleVertexVND8(struct work *w);
int njCnkSimpleVertexVNNF(struct work *w, int head);
unsigned *njCnkSimpleTexture(short *strips, void *buf, unsigned nbstrip, unsigned *sq, float ambient, float uvscale);

/* what the texture kernel reads and updates */
unsigned _nj_control_3d_flag_;
int _nj_draw_polygon_;
int _nj_calc_polygon_;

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


/* the SH-4's FPSCR (0x00040001) flushes denormals to zero, the host and ARM soft-float keep them: compared as zero */
static inline unsigned ftz(unsigned b)
{
    return (b & 0x7F800000u) ? b : b & 0x80000000u;
}

#define PAT 0x3E4CCCCDu   /* what an entry holds before a kernel writes it: 0.2f */

static float verts[24 * 8];
static float buf[24 * 8] __attribute__((aligned(32)));

static void set_matrix_z(int round, float z)
{
    float m[16];
    int i;

    for (i = 0; i < 16; i++) {
        m[i] = (i % 5 == 0) ? 1.0F + rndf(0.25F) : rndf(0.25F);
    }
    m[12] = rndf(5.0F);
    m[13] = rndf(5.0F);
    m[14] = z;
    oracle_set_xmtrx(m);
}

static void set_matrix(int round)
{
    /* some rounds put vertices behind the eye, or near z = 0, where z <= 1 is decided either way */
    set_matrix_z(round, (round & 1) ? 40.0F + rndf(20.0F) : rndf(4.0F));
}

static void set_work(struct work *w, int round, int n, void *v)
{
    w->light[0] = rndf(1.0F);
    w->light[1] = rndf(1.0F);
    w->light[2] = rndf(1.0F);
    w->inten = -(0.5F + rndf(0.25F));
    w->ambient = 0.25F + rndf(0.125F);
    w->nbvertex = n;
    w->vertices = TOADDR(v);
    w->buf = TOADDR(buf);
    w->sq = TOADDR(buf);
    w->dist_x = 500.0F;
    w->dist_y = (round & 2) ? 375.0F : 500.0F;
    w->cx = 320.0F;
    w->cy = 240.0F;
}

static void vertex_rounds(void)
{
    static const int stride[6] = {3, 4, 4, 6, 7, 7};
    int round;

    for (round = 0; round < 144; round++) {
        int kind = round / 24; /* V, V1, VD8, VN, VN1, VND8 */
        int st = stride[kind];
        int lit = kind == 3 || kind == 4 || kind == 5;
        struct work w;
        int i;
        int n = 3 + round % 12;
        int near;

        set_matrix(round);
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
            ((unsigned *)buf)[i] = PAT;
        }
        set_work(&w, round, n, verts);
        if (round % 24 == 5) {
            /* the identity matrix and a vertex with z exactly 1: the z < 1 and z <= 1 counts differ there */
            float m[16] = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1};

            oracle_set_xmtrx(m);
            verts[2] = 1.0F;
        }
        switch (kind) {
        case 0: near = njCnkSimpleVertexV(&w); break;
        case 1: near = njCnkSimpleVertexV1(&w); break;
        case 2: near = njCnkSimpleVertexVD8(&w); break;
        case 3: near = njCnkSimpleVertexVN(&w); break;
        case 4: near = njCnkSimpleVertexVN1(&w); break;
        default: near = njCnkSimpleVertexVND8(&w); break;
        }
        emit("near", (unsigned)near);
        for (i = 0; i < n * 8; i++) {
            int f = i & 7;
            const char *tag = "f_buf";

            if (f == 4 && (kind == 2 || kind == 5)) {
                tag = "w_inten";
            } else if (f == 5 && kind == 5) {
                tag = "w_spec";
            } else if (f == 1 || f == 2) {
                tag = "f_scr";
            }
            emit(tag, ftz(fbits(buf[i])));
        }
    }
}

/* VNNF: first chunk (flags 0), then 0 to 2 middle ones (1), then the last (2), on one buffer, over 3 to 8 entries; a
 * weight run of equal values and a varied one */
static void nf_rounds(void)
{
    int round;

    for (round = 0; round < 48; round++) {
        struct work w;
        int n = 3 + round % 6;
        int chunks = 2 + round % 3;   /* 2: first, last; 3, 4: with one or two middle ones */
        int c, i;

        /* z far from 0 either side (a z sum near 0 would make 1/z and the screen position a sum of errors) */
        set_matrix_z(round, (round & 1) ? 40.0F + rndf(20.0F) : -40.0F - rndf(20.0F));
        for (i = 0; i < 24 * 8; i++) {
            ((unsigned *)buf)[i] = PAT;
        }
        set_work(&w, round, n, verts);
        for (c = 0; c < chunks; c++) {
            int flags = c == 0 ? 0 : (c == chunks - 1 ? 2 : 1);
            int near;

            for (i = 0; i < n; i++) {
                unsigned weight = (round & 4) ? 255u : 1u + rnd() % 255u;
                int idx = (i + c) % n;

                verts[i * 7 + 0] = rndf(12.0F);
                verts[i * 7 + 1] = rndf(12.0F);
                verts[i * 7 + 2] = rndf(12.0F);
                verts[i * 7 + 3] = rndf(1.0F);
                verts[i * 7 + 4] = rndf(1.0F);
                verts[i * 7 + 5] = rndf(1.0F);
                ((unsigned *)verts)[i * 7 + 6] = weight << 16 | (unsigned)idx;
            }
            near = njCnkSimpleVertexVNNF(&w, flags << 8 | 0x34);
            emit("near", (unsigned)near);
            for (i = 0; i < n * 8; i++) {
                int f = i & 7;

                if (flags == 0 && f == 7) {
                    continue;
                }
                if (flags == 1 && (f == 7 || f == 3)) {
                    continue;
                }
                {
                    const char *tag = "f_buf";   /* the last chunk's 1, 2, 3 are sx, sy, ooz */

                    if (f == 4 || f == 6 || f == 7 || (f == 5 && flags != 2)) {
                        tag = "f_nrm";
                    } else if (f == 5) {
                        tag = "f_spec";
                    } else if (f == 0 || (flags != 2 && f <= 2)) {
                        tag = "f_pt";
                    } else if (f == 1 || f == 2) {
                        tag = "f_scr";
                    }
                    emit(tag, ftz(fbits(buf[i])));
                }
            }
        }
    }
}

static short strips[512];
static unsigned sqbuf[512] __attribute__((aligned(32)));

static void texture_rounds(void)
{
    static const float scales[6] = {1.0F / 256.0F, 1.0F / 1024.0F, 3.0F / 256.0F, -0.5F, 1.0F / 256.0F, 0.0F};
    static const float ambients[6] = {0.0F, 0.25F, 1.0F, -0.125F, 0.0F, 0.5F};
    int round;

    for (round = 0; round < 96; round++) {
        int tie = round & 1;      /* integer coordinates, so collinear triangles tie */
        int nstrip = 1 + round % 3;
        unsigned ufo = (unsigned)(round / 3) % 4;
        int i, s;
        short *p = strips;
        unsigned *end;
        int draw0, calc0;

        for (i = 0; i < 16; i++) {
            float *e = buf + i * 8;

            e[0] = rndf(20.0F);
            e[1] = tie ? (float)(int)rndf(4.0F) : rndf(8.0F);
            e[2] = tie ? (float)(int)rndf(4.0F) : rndf(8.0F);
            e[3] = rndf(1.0F);
            e[4] = rndf(1.0F);
            ((unsigned *)e)[5] = rnd() << 8 | (unsigned)i;
            e[6] = rndf(1.0F);
            e[7] = rndf(1.0F);
        }
        for (s = 0; s < nstrip; s++) {
            int len = 3 + (int)(rnd() % 6u);
            int j;

            *p++ = (short)((rnd() & 4) ? -len : len);
            for (j = 0; j < len; j++) {
                *p++ = (short)(rnd() % 16u);
                *p++ = (short)((int)(rnd() % 4096u) - 2048);
                *p++ = (short)((int)(rnd() % 4096u) - 2048);
                if (j >= 2) {
                    unsigned k;

                    for (k = 0; k < ufo; k++) {
                        *p++ = (short)rnd();
                    }
                }
            }
        }
        for (i = 0; i < 512; i++) {
            sqbuf[i] = 0xDEAD0000u | (unsigned)i;
        }
        _nj_control_3d_flag_ = (round & 8) ? 0x80000000u | (unsigned)round : (unsigned)round & 0x7FFFFFFFu;
        draw0 = _nj_draw_polygon_;
        calc0 = _nj_calc_polygon_;
        end = njCnkSimpleTexture(strips, buf, (unsigned)nstrip | ufo << 14, sqbuf, ambients[(round / 4) % 6],
                                 scales[(round / 2) % 6]);
        emit("nwords", (unsigned)(end - sqbuf));
        emit("ndraw", (unsigned)(_nj_draw_polygon_ - draw0));
        emit("ncalc", (unsigned)(_nj_calc_polygon_ - calc0));
        for (i = 0; i < (int)(end - sqbuf) + 8 && i < 512; i++) {
            const char *tag = "w_sq";

            if ((i & 7) == 4 || (i & 7) == 5 || (i & 7) == 6) {
                tag = "f_sq";
            }
            emit(tag, tag[0] == 'f' ? ftz(sqbuf[i]) : sqbuf[i]);
        }
    }
}

void oracle_run(void)
{
    vertex_rounds();
    nf_rounds();
    texture_rounds();
}
