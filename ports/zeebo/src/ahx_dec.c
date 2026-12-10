#include "ahx_dec.h"
#include <string.h>
#include "ahx_tables.h"
#if defined(__GNUC__) && __GNUC__ >= 8
#define AHX_UNROLL4 _Pragma("GCC unroll 4")
#define AHX_UNROLL8 _Pragma("GCC unroll 8")
#else
#define AHX_UNROLL4
#define AHX_UNROLL8
#endif

#define HDR0 0xFF
static const uint8_t nbal[30] = {4,4,4,4,3,3,3,3,3,3,3,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2};
/* quantizer classes per allocation index: levels, bits per code, grouped (3 samples in one code) */
typedef struct { int32_t L; uint8_t bits, grp; int32_t rcp30; uint32_t m20; } qcls;
static qcls q4[16], q3[8], q2[4];
static int q_ready;
static void qset(qcls *q, int32_t L, int bits, int grp)
{
    q->L = L; q->bits = (uint8_t)bits; q->grp = (uint8_t)grp;
    q->rcp30 = L ? (int32_t)(((1u << 30) + (uint32_t)L / 2) / (uint32_t)L) : 0;
    q->m20 = L ? ((1u << 20) + (uint32_t)L - 1) / (uint32_t)L : 0;
}
static void q_init(void)
{
    int i;
    qset(&q4[0], 0, 0, 0); qset(&q4[1], 3, 5, 1); qset(&q4[2], 5, 7, 1); qset(&q4[3], 7, 3, 0); qset(&q4[4], 9, 10, 1);
    for (i = 5; i < 16; i++) qset(&q4[i], (1 << (i - 1)) - 1, i - 1, 0);   /* 15..16383 : 4..14 bits */
    qset(&q3[0], 0, 0, 0); qset(&q3[1], 3, 5, 1); qset(&q3[2], 5, 7, 1); qset(&q3[3], 9, 10, 1);
    for (i = 4; i < 8; i++) qset(&q3[i], (1 << i) - 1, i, 0);                /* 15..127 : 4..7 bits */
    qset(&q2[0], 0, 0, 0); qset(&q2[1], 3, 5, 1); qset(&q2[2], 5, 7, 1); qset(&q2[3], 9, 10, 1);
    q_ready = 1;
}
static const qcls *qlook(int sb, int a) { return nbal[sb] == 4 ? &q4[a] : nbal[sb] == 3 ? &q3[a] : &q2[a]; }

/* ---- file window ---- */
static int fb_fill(ahx_stream *s, uint32_t off)
{   /* make the window start at clip offset off */
    int n = AHX_FILE_BUF, got;
    if (off >= s->size) { s->fb_off = off; s->fb_len = 0; memset(s->fb, 0, 4); return 0; }
    if ((uint32_t)n > s->size - off) n = (int)(s->size - off);
    got = s->rd(s->user, s->base + off, s->fb, n);
    if (got < 0) { s->err = 1; got = 0; }
    s->fb_off = off; s->fb_len = got; memset(s->fb + got, 0, 4);
    return got;
}
static const uint8_t *fb_at(ahx_stream *s, uint32_t off, int need)
{   /* pointer to clip byte off with `need` bytes behind it (or as many as exist) */
    if (off < s->fb_off || off + (uint32_t)need > s->fb_off + (uint32_t)s->fb_len) {
        if (!(s->fb_len < AHX_FILE_BUF && off >= s->fb_off && off <= s->fb_off + (uint32_t)s->fb_len)) /* short window = file end */
            fb_fill(s, off);
    }
    if (off < s->fb_off || off > s->fb_off + (uint32_t)s->fb_len) return 0;
    return s->fb + (off - s->fb_off);
}

static uint32_t getbits(const uint8_t *b, uint32_t p, int n)
{   /* n <= 16 */
    uint32_t i = p >> 3;
    uint32_t v = ((uint32_t)b[i] << 16) | ((uint32_t)b[i + 1] << 8) | b[i + 2];
    return (v >> (24 - (int)(p & 7) - n)) & ((1u << n) - 1);
}

/* find the next frame sync at or after s->pos; returns 1 found, 0 end */
static int find_frame(ahx_stream *s)
{
    uint32_t p = s->pos;
    int guard = 0;
    for (;;) {
        const uint8_t *b = fb_at(s, p, 8);
        if (!b || p + 4 > s->size) return 0;
        if (b[0] == HDR0 && (b[1] & 0xF0) == 0xF0) { s->pos = p; return 1; }
        if (b[0] == 0x80 && b[1] == 0x01 && b[2] == 0x00 && b[3] == 0x0C) return 0;   /* "AHXE" end mark */
        p++;
        if (++guard > 4096) return 0;
    }
}

static int frame_header(ahx_stream *s)
{
    const uint8_t *b;
    int sb, i;
    uint32_t p = 0;
    if (!q_ready) q_init();
    if (!find_frame(s)) return 0;
    b = fb_at(s, s->pos, 4 + 520);
    if (!b) return 0;
    b += 4;
    for (sb = 0; sb < 30; sb++) { s->alloc[sb] = (uint8_t)getbits(b, p, nbal[sb]); p += nbal[sb]; }
    {
        uint8_t si[30];
        for (sb = 0; sb < 30; sb++) { if (s->alloc[sb]) { si[sb] = (uint8_t)getbits(b, p, 2); p += 2; } else si[sb] = 0; }
        for (sb = 0; sb < 30; sb++) {
            uint8_t *f = s->sf[sb], x, y;
            if (!s->alloc[sb]) { f[0] = f[1] = f[2] = 63; continue; }
            switch (si[sb]) {
            case 0: f[0] = (uint8_t)getbits(b, p, 6); f[1] = (uint8_t)getbits(b, p + 6, 6); f[2] = (uint8_t)getbits(b, p + 12, 6); p += 18; break;
            case 1: x = (uint8_t)getbits(b, p, 6); y = (uint8_t)getbits(b, p + 6, 6); p += 12; f[0] = f[1] = x; f[2] = y; break;
            case 2: x = (uint8_t)getbits(b, p, 6); p += 6; f[0] = f[1] = f[2] = x; break;
            default: x = (uint8_t)getbits(b, p, 6); y = (uint8_t)getbits(b, p + 6, 6); p += 12; f[0] = x; f[1] = f[2] = y; break;
            }
        }
    }
    (void)i;
    s->bitpos = p; s->gr = 0; s->have_frame = 1;
    return 1;
}


/* ---- fast 32-point DCT-II (Lee / Hou recursion): X[m] = sum_k x[k] cos((2k+1) m pi / 64), Q20 in/out.
 * leeN[k] = 1/(2 cos((2k+1)pi/2N)) in Q26. 31 constant multiplies per call instead of 1024. */
static const int32_t lee32[16] = {33594899,33921582,34591083,35637665,37118174,39120104,41775545,45285621,49964983,56327801,65267950,78479785,99600601,138095346,228680730,683839869};
static const int32_t lee16[8] = {33716788,35064288,38046970,43407475,52892161,71180875,115591468,342332289};
static const int32_t lee8[4] = {34211802,40355572,60396382,171994344};
static const int32_t lee4[2] = {36319055,87681956};
static const int32_t lee2[1] = {47453133};
#ifdef AHX_DBG
int64_t ahx_dbg_max;
#endif
static inline int32_t lmul(int32_t v, int32_t c) { return (int32_t)(((int64_t)v * c) >> 26); }
static void lee_dct(const int32_t *x, int32_t *X, int N)
{
    int32_t a[16], b[16], A[16], B[16];
    int h = N >> 1, k;
    const int32_t *c = N == 32 ? lee32 : N == 16 ? lee16 : N == 8 ? lee8 : N == 4 ? lee4 : lee2;
    if (N == 2) { X[0] = x[0] + x[1]; X[1] = lmul(x[0] - x[1], lee2[0]); return; }
    if (N == 4) {
        int32_t a0 = x[0] + x[3], a1 = x[1] + x[2], b0 = lmul(x[0] - x[3], lee4[0]), b1 = lmul(x[1] - x[2], lee4[1]);
        int32_t B0 = b0 + b1, B1 = lmul(b0 - b1, lee2[0]);   /* dct2(b) */
        X[0] = a0 + a1; X[1] = B0 + B1; X[2] = lmul(a0 - a1, lee2[0]); X[3] = B1;
        return;
    }
    if (N == 1) { X[0] = x[0]; return; }
    for (k = 0; k < h; k++) {
        a[k] = x[k] + x[N - 1 - k]; b[k] = lmul(x[k] - x[N - 1 - k], c[k]);
#ifdef AHX_DBG
        { int64_t t1 = (int64_t)x[k] + x[N - 1 - k], t2 = ((int64_t)(x[k] - x[N - 1 - k]) * c[k]) >> 26;
          if (t1 > ahx_dbg_max) ahx_dbg_max = t1; if (-t1 > ahx_dbg_max) ahx_dbg_max = -t1;
          if (t2 > ahx_dbg_max) ahx_dbg_max = t2; if (-t2 > ahx_dbg_max) ahx_dbg_max = -t2; }
#endif
    }
    lee_dct(a, A, h); lee_dct(b, B, h);
    for (k = 0; k < h - 1; k++) { X[2 * k] = A[k]; X[2 * k + 1] = B[k] + B[k + 1]; }
    X[N - 2] = A[h - 1]; X[N - 1] = B[h - 1];
}

static inline int16_t clip16(int64_t v) { return v > 32767 ? 32767 : v < -32768 ? -32768 : (int16_t)v; }

static void granule(ahx_stream *s)
{
    int32_t S[3][32];
    const uint8_t *b = fb_at(s, s->pos, 4 + 520) + 4;
    uint32_t p = s->bitpos;
    int sb, k, j, i, t, part = s->gr >> 2, kmax = 0;
    for (sb = 0; sb < 32; sb++) S[0][sb] = S[1][sb] = S[2][sb] = 0;
    for (sb = 0; sb < 30; sb++) {
        const qcls *q; uint32_t code; int32_t c[3]; uint32_t sfq;
        if (!s->alloc[sb]) continue;
        kmax = sb + 1;
        q = qlook(sb, s->alloc[sb]);
        sfq = ahx_sf[s->sf[sb][part]];
        if (q->grp) {
            uint32_t L = (uint32_t)q->L, q1, q2;
            code = getbits(b, p, q->bits); p += q->bits;
            q1 = (code * q->m20) >> 20; c[0] = (int32_t)(code - q1 * L);
            q2 = (q1 * q->m20) >> 20;    c[1] = (int32_t)(q1 - q2 * L);
            c[2] = (int32_t)q2;
        } else {
            for (k = 0; k < 3; k++) { c[k] = (int32_t)getbits(b, p, q->bits); p += q->bits; }
        }
        for (k = 0; k < 3; k++) {
            int64_t x = (int64_t)((2 * c[k] + 1 - q->L)) * q->rcp30;          /* Q30 fraction */
            S[k][sb] = (int32_t)((x * (int64_t)sfq) >> 25);                    /* Q20 */
        }
    }
    s->bitpos = p;
    kmax = (kmax + 3) & ~3;   /* S[] beyond the last allocated band is zero; rows have 32 columns */
    for (t = 0; t < 3; t++) {
        const int32_t *V = s->V;
        int32_t *W = s->V;
        int64_t acc; int h;
        s->vhead = (s->vhead - 64) & 1023;
        h = s->vhead;
        /* matrixing, V[i] = sum_k cos((16+i)(2k+1)pi/64) S[k] (Q14*Q20 -> Q20). Only 32 rows are distinct:
         * V[17..32] = -V[15..0], V[16] = 0, V[49..63] = V[47..33]. V is stored twice (+1024) so the window needs no masking. */
        {
            int32_t v[64], X[32];
            /* rows i=0..15 of the matrix are DCT outputs 16..31, rows 33..48 are -DCT outputs 15..0 (n -> 64-n, cos((2k+1)pi - x) = -cos x);
             * V[16] = 0, V[17..32] = -V[15..0], V[49..63] = V[47..33] */
            lee_dct(S[t], X, 32);
            for (i = 0; i < 16; i++) { v[i] = X[16 + i]; v[32 - i] = -v[i]; }
            v[16] = 0;
            for (i = 33; i < 49; i++) { v[i] = -X[64 - (16 + i)]; if (i < 48) v[96 - i] = v[i]; }
            for (i = 0; i < 64; i++) { W[h + i] = v[i]; W[h + i + 1024] = v[i]; }
        }
        for (j = 0; j < 32; j++) {
            const int32_t *p = V + h + j;
            const int32_t *d = ahx_win + j;
            acc = 0;
            AHX_UNROLL8
            for (i = 0; i < 8; i++) {
                acc += (int64_t)p[0] * d[0];
                acc += (int64_t)p[96] * d[32];
                p += 128; d += 64;
            }
            s->gout[t * 32 + j] = clip16(acc >> 21);                            /* Q20*Q16 = Q36 -> Q15 */
        }
    }
    s->gn = AHX_GRANULE_SAMPLES; s->gi = 0;
    if (++s->gr == 12) {   /* frame done: the next frame's sync follows after the padding bits */
        s->pos += 4 + ((s->bitpos + 7) >> 3);
        s->have_frame = 0;
    }
}

int ahx_rewind(ahx_stream *s)
{
    uint8_t h[0x40]; uint32_t cp;
    s->fb_len = 0; s->fb_off = 0; s->emitted = 0; s->done = 0; s->err = 0; s->have_frame = 0; s->gn = s->gi = 0;
    s->vhead = 0; memset(s->V, 0, sizeof s->V);
    if (s->rd(s->user, s->base, h, 0x40) < 0x20) return -1;
    if (h[0] != 0x80 || h[1] != 0 || h[4] != 0x10 || h[7] != 1) return -2;      /* AHX mono */
    cp = (((uint32_t)h[2] << 8) | h[3]) + 4;
    s->rate = (int)(((uint32_t)h[8] << 24) | (h[9] << 16) | (h[10] << 8) | h[11]);
    s->total = ((uint32_t)h[12] << 24) | (h[13] << 16) | (h[14] << 8) | h[15];
    s->pos = cp;
    return 0;
}

int ahx_open(ahx_stream *s, ahx_read_fn rd, void *user, uint32_t base, uint32_t size)
{
    memset(s, 0, sizeof *s);
    s->rd = rd; s->user = user; s->base = base; s->size = size;
    return ahx_rewind(s);
}

int ahx_read(ahx_stream *s, int16_t *out, int n)
{
    int w = 0;
    while (w < n && !s->done) {
        int c;
        if (s->emitted >= s->total) { s->done = 1; break; }
        if (s->gi >= s->gn) {
            if (!s->have_frame && !frame_header(s)) { s->done = 1; break; }
            granule(s);
        }
        c = s->gn - s->gi;
        if (c > n - w) c = n - w;
        if ((uint32_t)c > s->total - s->emitted) c = (int)(s->total - s->emitted);
        memcpy(out + w, s->gout + s->gi, (size_t)c * 2);
        s->gi += c; w += c; s->emitted += (uint32_t)c;
    }
    return w;
}

int afs_read_toc(ahx_read_fn rd, void *user, afs_entry *tab, int max)
{
    uint8_t h[8], row[8 * 64]; int n, i, k;
    if (rd(user, 0, h, 8) < 8 || memcmp(h, "AFS\0", 4)) return -1;
    n = (int)(h[4] | (h[5] << 8) | (h[6] << 16) | ((uint32_t)h[7] << 24));
    if (n > max) return -2;
    for (i = 0; i < n; i += 64) {
        int m = n - i < 64 ? n - i : 64;
        if (rd(user, 8 + (uint32_t)i * 8, row, m * 8) < m * 8) return -1;
        for (k = 0; k < m; k++) {
            const uint8_t *r = row + k * 8;
            tab[i + k].off = r[0] | (r[1] << 8) | (r[2] << 16) | ((uint32_t)r[3] << 24);
            tab[i + k].size = r[4] | (r[5] << 8) | (r[6] << 16) | ((uint32_t)r[7] << 24);
        }
    }
    return n;
}
