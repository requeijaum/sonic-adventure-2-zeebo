/* The TA's parameter stream as the game wrote it (the store queue ring, sq_zeebo.c), read at kmRender into batches of triangles
 * for the applet to draw: screen-space positions, a color and UVs per vertex, and each batch's polygon state (texture, TSP, ISP).
 * zeeboa_ta_decode turns the texture a batch names into RGBA from the video memory (zeebo_vram, shinobi_zeebo.c).
 *
 * Parameter layout (the PowerVR TA's): word 0 is the control word: bits 31-29 the type (0 end of list, 1 user clip, 2 object
 * list set, 4 polygon or modifier header, 5 sprite header, 7 vertex), bit 28 the end of a strip, bits 5-4 the color type (0
 * packed, 1 floats, 2 and 3 intensity), bit 3 texture, bit 2 offset color, bit 0 16-bit UVs. Parameters are 32 bytes, or 64 for
 * a header with an offset or volume color and for float colors with texture or sprites. A polygon header's words 1 to 3 are the
 * ISP/TSP instruction, the TSP instruction and the texture control word. */
#include "zquality.h"
#include <stddef.h>

extern unsigned zeebo_sq_ring[];
extern void zeebo_note(const char *what, unsigned value);
extern unsigned char zeebo_vram[];
extern unsigned zeebo_palette[1024];
extern int zeebo_palette_mode;

extern unsigned zeebo_vq_variant;
int zeebo_ta_decode(unsigned tex, unsigned tsp, unsigned char *out, int *w_out, int *h_out, unsigned *sum);

#define TA_RING_MASK 0xFFFFF
#define TA_MAX_VERTS 90000
#define TA_MAX_BATCHES 4096

struct ta_batch {
    unsigned isp, tsp, tex;
    unsigned ctl;
    unsigned list;
    unsigned first, count;
    float zmax; /* the nearest vertex (1/w, larger is nearer): translucent batches draw far to near, as the TA's auto-sort does */
};

static float ta_pos[TA_MAX_VERTS][5]; /* x, y, z (1/w), u, v */
static unsigned char ta_rgba[TA_MAX_VERTS][4];
static unsigned ta_count;
static struct ta_batch ta_batches[TA_MAX_BATCHES];
static unsigned ta_nbatches;
unsigned zeebo_ta_frames;
unsigned zasm_dbg_loads, zasm_dbg_zero, zasm_dbg_ident;
unsigned zeebo_ta_unknown;

static float f(unsigned w)
{
    union {
        unsigned u;
        float f;
    } c;

    c.u = w;
    return c.f;
}

static unsigned char byte01(float v)
{
    if (v <= 0.0F) {
        return 0;
    }
    if (v >= 1.0F) {
        return 255;
    }
    return (unsigned char)(v * 255.0F);
}

/* the same conversion from the float's bits, in integer ops (the ARM11 has no FPU: every float compare/multiply is a library call).
 * byte01(v) = v <= 0 ? 0 : v >= 1 ? 255 : (unsigned char)(v * 255.0F), where v * 255.0F is rounded to float (nearest even) first.
 * Verified against the float version for every float bit pattern in tools/zeebo/tests (ta_byte01_test.c) */
static unsigned char byte01_bits(unsigned b)
{
    unsigned e = b >> 23, m, p, nb, low, r;
    unsigned long long pr;
    unsigned s;

    if (b >= 0x3F800000u && b < 0x80000000u) {
        return 255; /* v >= 1 (and +inf, +NaN) */
    }
    if ((b & 0x80000000u) || e == 0) {
        return 0; /* v <= 0, or denormal (v * 255 < 1) */
    }
    m = (b & 0x7FFFFFu) | 0x800000u;
    p = m * 255u; /* v * 255 = p * 2^(e - 127 - 23), p < 2^32 */
    s = 150u - e; /* the shift to the integer part, >= 24 */
    if (p >= 0x1000000u) {
        nb = 32u - (unsigned)__builtin_clz(p) - 24u;
        low = p & ((1u << nb) - 1u);
        pr = p - low;
        r = 1u << nb;
        if (low > (r >> 1) || (low == (r >> 1) && ((p >> nb) & 1u))) {
            pr += r;
        }
    } else {
        pr = p;
    }
    if (s > 32u) {
        return 0;
    }
    pr >>= s;
    return pr > 255u ? 255 : (unsigned char)pr;
}

static unsigned bits_of(float v)
{
    union {
        unsigned u;
        float f;
    } c;

    c.f = v;
    return c.u;
}

/* float compare a > b from the bits, as a total order (-0 < +0: irrelevant for the callers) */
static int gt_bits(unsigned a, unsigned b)
{
    unsigned ka = (a & 0x80000000u) ? ~a : (a | 0x80000000u);
    unsigned kb = (b & 0x80000000u) ? ~b : (b | 0x80000000u);

    return ka > kb;
}

struct sv {
    float x, y, z, u, v;
    unsigned char c[4];
};

static void packed(unsigned argb, unsigned char *c)
{
    c[0] = (unsigned char)(argb >> 16);
    c[1] = (unsigned char)(argb >> 8);
    c[2] = (unsigned char)argb;
    c[3] = (unsigned char)(argb >> 24);
}

extern unsigned zq_abl2;
static void put(const struct sv *s)
{
    if (zq_abl2 & 2u) {
        return;
    }
    if (ta_count < TA_MAX_VERTS) {
        ta_pos[ta_count][0] = s->x;
        ta_pos[ta_count][1] = s->y;
        {
            /* z clamped to [0, 0.999] (ortho(-1, 1) makes the depth -z: larger 1/w is nearer), by bits: no float compare */
            unsigned zb = bits_of(s->z);
            float zc = s->z;

            if ((zb & 0x7FFFFFFFu) > 0x7F800000u) {
                /* NaN: the float compares were false, the value passed through */
            } else if ((zb & 0x80000000u) && zb != 0x80000000u) {
                zc = 0.0F;
            } else if (!(zb & 0x80000000u) && zb > 0x3F7FBE77u) { /* bits of 0.999F */
                zc = 0.999F;
            }
            ta_pos[ta_count][2] = zc;
        }
        ta_pos[ta_count][3] = s->u;
        ta_pos[ta_count][4] = s->v;
        ta_rgba[ta_count][0] = s->c[0];
        ta_rgba[ta_count][1] = s->c[1];
        ta_rgba[ta_count][2] = s->c[2];
        ta_rgba[ta_count][3] = s->c[3];
        ta_count++;
        ta_batches[ta_nbatches - 1].count++;
        if (gt_bits(bits_of(s->z), bits_of(ta_batches[ta_nbatches - 1].zmax))) {
            ta_batches[ta_nbatches - 1].zmax = s->z;
        }
    }
}

static unsigned cur_ctl;

static void begin_batch(unsigned isp, unsigned tsp, unsigned tex, unsigned list)
{
    if (ta_nbatches < TA_MAX_BATCHES) {
        struct ta_batch *b = &ta_batches[ta_nbatches++];

        b->isp = isp;
        b->tsp = tsp;
        b->tex = tex;
        b->ctl = cur_ctl;
        b->list = list;
        b->first = ta_count;
        b->count = 0;
        b->zmax = -1.0e30F;
    }
}

static void flush_strip(const struct sv *s, unsigned n)
{
    unsigned i;

    for (i = 2; i < n; i++) {
        put((i & 1) ? &s[i - 1] : &s[i - 2]);
        put((i & 1) ? &s[i - 2] : &s[i - 1]);
        put(&s[i]);
    }
}

static void uv_of(const unsigned *w, int uv16, float *u, float *v)
{
    if (uv16) {
        *u = f(w[4] & 0xFFFF0000u);
        *v = f(w[4] << 16);
    } else {
        *u = f(w[4]);
        *v = f(w[5]);
    }
}

static void list(const unsigned *w, unsigned n, unsigned list_no)
{
    unsigned pos = 0;
    unsigned hdr = 0;           /* the last polygon header's control word */
    int sprite = 0;
    unsigned char face[4] = {255, 255, 255, 255};
    float facef[3] = {255.0F / 255.0F, 255.0F / 255.0F, 255.0F / 255.0F}; /* face[i] / 255.0F, per header, not per vertex */
    struct sv strip[256];
    unsigned ns = 0;

    ta_nbatches += 0;
    begin_batch(0, 0, 0, list_no);
    while (pos < n) {
        unsigned ctl = w[pos];
        unsigned type = ctl >> 29;

        switch (type) {
        case 0:
        case 1:
        case 2:
            pos += 8;
            break;
        case 4:
        case 5: {
            unsigned ct = (ctl >> 4) & 3;
            int big = (type == 4) && ((ctl & 4) && ct >= 2);

            hdr = ctl;
            cur_ctl = ctl;
            sprite = (type == 5);
            ns = 0;
            begin_batch(w[pos + 1], w[pos + 2], (ctl & 8) ? w[pos + 3] : 0, list_no);
            if (type == 5) {
                unsigned char c[4];

                packed(w[pos + 4], c);
                face[0] = c[0];
                face[1] = c[1];
                face[2] = c[2];
                face[3] = c[3];
            } else if (ct >= 2) {
                /* the face color is words 4 to 7 of a 32-byte header, 8 to 11 of the 64-byte one (the offset color is 12 to 15) */
                unsigned fo = big ? 8 : 4;

                face[3] = byte01_bits(w[pos + fo]);
                face[0] = byte01_bits(w[pos + fo + 1]);
                face[1] = byte01_bits(w[pos + fo + 2]);
                face[2] = byte01_bits(w[pos + fo + 3]);
            } else {
                face[0] = face[1] = face[2] = face[3] = 255;
            }
            facef[0] = face[0] / 255.0F;
            facef[1] = face[1] / 255.0F;
            facef[2] = face[2] / 255.0F;
            pos += big ? 16 : 8;
            break;
        }
        case 7: {
            unsigned ct = (hdr >> 4) & 3;
            int tex = (hdr >> 3) & 1;
            unsigned size = 8;
            struct sv a, b, c, d;
            struct sv s;

            if (sprite) {
                a.c[0] = b.c[0] = c.c[0] = d.c[0] = face[0];
                a.c[1] = b.c[1] = c.c[1] = d.c[1] = face[1];
                a.c[2] = b.c[2] = c.c[2] = d.c[2] = face[2];
                a.c[3] = b.c[3] = c.c[3] = d.c[3] = face[3];
                a.x = f(w[pos + 1]);
                a.y = f(w[pos + 2]);
                a.z = b.z = c.z = d.z = f(w[pos + 3]);
                b.x = f(w[pos + 4]);
                b.y = f(w[pos + 5]);
                c.x = f(w[pos + 7]);
                c.y = f(w[pos + 8]);
                d.x = f(w[pos + 10]);
                d.y = f(w[pos + 11]);
                /* the UVs, packed 16 bit: A's and B's words 13 and 14, C's 15 (the sprite's fourth is derived) */
                a.u = f(w[pos + 13] & 0xFFFF0000u);
                a.v = f(w[pos + 13] << 16);
                b.u = f(w[pos + 14] & 0xFFFF0000u);
                b.v = f(w[pos + 14] << 16);
                c.u = f(w[pos + 15] & 0xFFFF0000u);
                c.v = f(w[pos + 15] << 16);
                d.u = a.u + c.u - b.u;
                d.v = a.v + c.v - b.v;
                put(&a);
                put(&b);
                put(&c);
                put(&a);
                put(&c);
                put(&d);
                pos += 16;
                break;
            }
            if (ct == 1 && tex) {
                size = 16;
            }
            s.u = s.v = 0.0F;
            if (tex) {
                uv_of(&w[pos], (int)(hdr & 1), &s.u, &s.v);
            }
            if (ct == 0) {
                packed(w[pos + 6], s.c);
            } else if (ct == 1) {
                unsigned o = tex ? 8 : 4;

                s.c[3] = byte01_bits(w[pos + o]);
                s.c[0] = byte01_bits(w[pos + o + 1]);
                s.c[1] = byte01_bits(w[pos + o + 2]);
                s.c[2] = byte01_bits(w[pos + o + 3]);
            } else {
                float in = f(w[pos + 6]);

                s.c[0] = byte01_bits(bits_of(in * facef[0]));
                s.c[1] = byte01_bits(bits_of(in * facef[1]));
                s.c[2] = byte01_bits(bits_of(in * facef[2]));
                s.c[3] = face[3];
            }
            if (ns < 256) {
                s.x = f(w[pos + 1]);
                s.y = f(w[pos + 2]);
                s.z = f(w[pos + 3]);
                strip[ns++] = s;
            }
            if (ctl & 0x10000000) {
                flush_strip(strip, ns);
                ns = 0;
            }
            pos += size;
            break;
        }
        default: {
            static unsigned reported, skipn;

            if (zeebo_ta_frames > 600 && reported < 2 && skipn++ > 20) {
                static const char *const nm[40] = {"u00","u01","u02","u03","u04","u05","u06","u07","u08","u09","u10","u11","u12","u13","u14","u15","u16","u17","u18","u19","u20","u21","u22","u23","u24","u25","u26","u27","u28","u29","u30","u31","u32","u33","u34","u35","u36","u37","u38","u39"};
                unsigned q, base = pos >= 16 ? pos - 16 : 0;

                reported++;
                zeebo_note("SA2G TA unknown ctl at word", pos);
                zeebo_note("  list", list_no);
                zeebo_note("  last header", hdr);
                for (q = 0; q < 40 && base + q < n; q++) {
                    zeebo_note(nm[q], w[base + q]);
                }
            }
        }
            zeebo_ta_unknown++;
            pos += 8;
            break;
        }
    }
}

/* kmRender: base[i] and cursor[i] are the fake addresses of list i's first and next word. Opaque (0), punch-through (4),
 * then translucent (2) draw in that order; modifier volumes (1, 3) are skipped */
void zeebo_ta_submit(unsigned *const *base, unsigned *const *cursor, int lists)
{
    if (zq_abl2 & 1u) {
        return;
    }
    static const int order[3] = {0, 4, 2};
    int k;

    (void)lists;
    ta_count = 0;
    ta_nbatches = 0;
    for (k = 0; k < 3; k++) {
        unsigned b = (unsigned)base[order[k]];
        unsigned n = (unsigned)(cursor[order[k]] - base[order[k]]);

        if (n > 0 && n < 0x100000 && (zeebo_ta_frames % 50) == 0) {
            const unsigned *r = &zeebo_sq_ring[((b & 0x3FFFFFF) >> 2) & TA_RING_MASK];
            unsigned i, a0 = 0, a4 = 0, h = 0;

            for (i = 0; i + 8 <= n; i += 8) {
                if ((r[i] >> 29) == 7) {
                    a0++;
                } else if ((r[i + 4] >> 29) == 7) {
                    a4++;
                } else if ((r[i] >> 29) == 4 || (r[i] >> 29) == 5) {
                    h++;
                }
            }
            if (a4 > 100 && a0 > 100) {
                static int shown;

                if (shown++ < 1) {
                    unsigned row, first = 0xFFFFFFFFu, i2, code[2] = {0, 0};

                    for (row = 0; row + 8 <= n; row += 8) {
                        unsigned t0 = r[row] >> 29;

                        if (t0 != 7 && t0 != 4 && t0 != 5 && (r[row + 4] >> 29) == 7) {
                            first = row / 8;
                            break;
                        }
                    }
                    zeebo_note("SA2G first bad row", first);
#ifdef ZEEBO_SQ_OWNER
                    {
                        extern const char *zeebo_sq_owner_file[];
                        extern int zeebo_sq_owner_line[];
                        unsigned orow = (((b & 0x3FFFFFF) >> 2) & 0xFFFFF) / 8 + first, back;

                        for (back = 0; back < 0x8000 && orow >= back; back++) {
                            if (zeebo_sq_owner_file[orow - back]) {
                                zeebo_note(zeebo_sq_owner_file[orow - back], (unsigned)zeebo_sq_owner_line[orow - back]);
                                zeebo_note("  rows before the bad row", back);
                                break;
                            }
                        }
                    }
#endif
                    if (first != 0xFFFFFFFFu) {
                        for (i2 = 0; i2 < 32; i2++) {
                            unsigned rr = (first >= 16 ? first - 16 : 0) + i2, c = 0;

                            if ((rr + 1) * 8 <= n) {
                                if ((r[rr * 8] >> 29) == 7) {
                                    c = 1;
                                } else if ((r[rr * 8 + 4] >> 29) == 7) {
                                    c = 2;
                                } else if ((r[rr * 8] >> 29) == 4 || (r[rr * 8] >> 29) == 5) {
                                    c = 3;
                                }
                            }
                            code[i2 / 16] |= c << ((i2 % 16) * 2);
                        }
                        zeebo_note("SA2G rows -16..-1 (2 bits each: 1 good vtx, 2 bad, 3 header)", code[0]);
                        zeebo_note("SA2G rows 0..15", code[1]);
                        {
                            static const char *const nm[32] = {"b00", "b01", "b02", "b03", "b04", "b05", "b06", "b07", "b08", "b09", "b10",
                                                               "b11", "b12", "b13", "b14", "b15", "b16", "b17", "b18", "b19", "b20", "b21",
                                                               "b22", "b23", "b24", "b25", "b26", "b27", "b28", "b29", "b30", "b31"};
                            unsigned q2;

                            for (q2 = 0; q2 < 32 && (first - 1) * 8 + q2 < n; q2++) {
                                zeebo_note(nm[q2], r[(first - 1) * 8 + q2]);
                            }
                        }
                    }
                }
            }
            zeebo_note("SA2G rows list", (unsigned)order[k]);
            zeebo_note("  ctl at 0", a0);
            zeebo_note("  ctl at 4", a4);
            zeebo_note("  headers at 0", h);
        }
        if (n > 0 && n < 0x100000) {
            list(&zeebo_sq_ring[((b & 0x3FFFFFF) >> 2) & TA_RING_MASK], n, (unsigned)order[k]);
        }
    }
    zp_acc[ZP_VERTS] += ta_count;
    zp_acc[ZP_BATCHES] += ta_nbatches;
    zeebo_ta_frames++;
    if (zeebo_ta_frames == 2801) {
        unsigned qi;

        zeebo_note("SA2G batch sequence, count", ta_nbatches);
        for (qi = 0; qi < ta_nbatches && qi < 60; qi++) {
            zeebo_note("Q list", ta_batches[qi].list);
            zeebo_note("  tex", ta_batches[qi].tex);
            zeebo_note("  tsp", ta_batches[qi].tsp);
            zeebo_note("  n", ta_batches[qi].count);
            zeebo_note("  rgba0", (unsigned)ta_rgba[ta_batches[qi].first][0] << 24 | (unsigned)ta_rgba[ta_batches[qi].first][1] << 16 | (unsigned)ta_rgba[ta_batches[qi].first][2] << 8 | ta_rgba[ta_batches[qi].first][3]);
        }
    }
    if (zeebo_ta_frames == 3150) {
        static char hx[200];
        unsigned at, ad = 0x2800, wi, nn;
        static const unsigned offs[4] = {0, 256, 2048, 2048 + 128};

        for (at = 0; at < 4; at++) {
            nn = 0;
            for (wi = 0; wi < 16; wi++) {
                unsigned v = ((unsigned *)&zeebo_vram[ad + offs[at]])[wi], sh;

                for (sh = 0; sh < 8; sh++) {
                    hx[nn++] = "0123456789abcdef"[(v >> (28 - 4 * sh)) & 15];
                }
                hx[nn++] = ' ';
            }
            hx[nn] = 0;
            zeebo_note(hx, offs[at]);
        }
    }
    if (zeebo_ta_frames == 3150) {
        static unsigned char pix[64 * 64 * 4];
        static char row[2][80];
        int dw = 0, dh = 0, yy, xx;
        unsigned dsum;

        unsigned var;

        for (var = 0; var < 4; var++) {
        zeebo_vq_variant = var;
        if (zeebo_ta_decode(0x50000500u, 0x949184d2u, pix, &dw, &dh, &dsum) && dw <= 64 && dh <= 64) {
            zeebo_note("GLYPH variant", var);
            for (yy = 0; yy < dh; yy++) {
                for (xx = 0; xx < dw; xx++) {
                    const unsigned char *q = &pix[(yy * dw + xx) * 4];

                    row[0][xx] = q[3] > 127 ? '#' : '.';
                    row[1][xx] = (q[0] + q[1] + q[2]) > 380 ? '#' : '.';
                }
                row[0][dw] = row[1][dw] = 0;
                zeebo_note(row[0], (unsigned)yy);
                zeebo_note(row[1], (unsigned)yy + 100);
            }
        }
        }
        zeebo_vq_variant = 0;
    }
    if (zeebo_ta_frames == 3150) {
        unsigned hb, hv, shown = 0;

        for (hb = 0; hb < ta_nbatches && shown < 6; hb++) {
            unsigned fv = ta_batches[hb].first;

            if (ta_batches[hb].count == 6 && ta_pos[fv][0] < 260.0f && ta_pos[fv][1] < 120.0f) {
                shown++;
                zeebo_note("HUD batch tex", ta_batches[hb].tex);
                zeebo_note("  tsp full", ta_batches[hb].tsp);
                zeebo_note("  wlog", (ta_batches[hb].tsp >> 3) & 7);
                zeebo_note("  hlog", ta_batches[hb].tsp & 7);
                {
                    unsigned ad = (ta_batches[hb].tex & 0x1FFFFF) << 3, di;

                    zeebo_note("  vram addr", ad);
                    for (di = 0; di < 8; di++) {
                        zeebo_note("  vram word", ((unsigned *)&zeebo_vram[ad])[di]);
                    }
                    for (di = 0; di < 4; di++) {
                        zeebo_note("  vram word @2048", ((unsigned *)&zeebo_vram[ad + 2048])[di]);
                    }
                }
                for (hv = 0; hv < 6; hv++) {
                    zeebo_note("   x*16", (unsigned)(int)(ta_pos[fv + hv][0] * 16.0f));
                    zeebo_note("   y*16", (unsigned)(int)(ta_pos[fv + hv][1] * 16.0f));
                    zeebo_note("   u*1024", (unsigned)(int)(ta_pos[fv + hv][3] * 1024.0f));
                    zeebo_note("   v*1024", (unsigned)(int)(ta_pos[fv + hv][4] * 1024.0f));
                }
            }
        }
    }
    if (zeebo_ta_frames == 3150) {
        unsigned bi, bj;

        for (bi = 0; bi < ta_nbatches; bi++) {
            for (bj = 0; bj < bi && ta_batches[bj].tex != ta_batches[bi].tex; bj++) {
            }
            if (bj == bi && ta_batches[bi].tex && ta_batches[bi].count <= 12) {
                {
                    unsigned tx = ta_batches[bi].tex, ts = ta_batches[bi].tsp;
                    unsigned info = ((tx >> 27) & 7) | (((tx >> 30) & 1) << 4) | (((tx >> 31) & 1) << 5) | (((tx >> 26) & 1) << 6) |
                                    (((ts >> 3) & 7) << 8) | ((ts & 7) << 12) | (ta_batches[bi].list << 16);

                    zeebo_note("SA2G used tex", tx);
                    zeebo_note("  info fmt|vq<<4|mip<<5|linear<<6 |wlog<<8|hlog<<12|list<<16", info);
                    zeebo_note("  verts", ta_batches[bi].count);
                }
                if (ta_batches[bi].tex == 0x4079100u) {
                    unsigned fv = ta_batches[bi].first, vv;

                    for (vv = 0; vv < 6; vv++) {
                        zeebo_note("   x*16", (unsigned)(int)(ta_pos[fv + vv][0] * 16.0f));
                        zeebo_note("   y*16", (unsigned)(int)(ta_pos[fv + vv][1] * 16.0f));
                        zeebo_note("   u*256", (unsigned)(int)(ta_pos[fv + vv][3] * 256.0f));
                        zeebo_note("   v*256", (unsigned)(int)(ta_pos[fv + vv][4] * 256.0f));
                        zeebo_note("   rgba", (unsigned)ta_rgba[fv + vv][0] << 24 | (unsigned)ta_rgba[fv + vv][1] << 16 | (unsigned)ta_rgba[fv + vv][2] << 8 | ta_rgba[fv + vv][3]);
                    }
                }
            }
            if (!ta_batches[bi].tex && bi % 7 == 0 && bi < 140) {
                zeebo_note("SA2G flat batch ctl", ta_batches[bi].ctl);
                zeebo_note("  isp", ta_batches[bi].isp);
                zeebo_note("  tsp", ta_batches[bi].tsp);
                zeebo_note("  verts", ta_batches[bi].count);
            }
        }
    }
    if ((zeebo_ta_frames % 400) == 0) {
        zeebo_note("SA2G xmtrx loads", zasm_dbg_loads);
        zeebo_note("  all zero", zasm_dbg_zero);
        zeebo_note("  identity", zasm_dbg_ident);
    }
    if ((zeebo_ta_frames % 40) == 0) {
        zeebo_note("SA2G ta frame", zeebo_ta_frames);
        zeebo_note("SA2G ta verts", ta_count);
        zeebo_note("SA2G ta batches", ta_nbatches);
        zeebo_note("SA2G ta unknown", zeebo_ta_unknown);
    }
}

unsigned zeebo_ta_vertices(const float **pos, const unsigned char **rgba)
{
    *pos = &ta_pos[0][0];
    *rgba = &ta_rgba[0][0];
    return ta_count;
}

unsigned zeebo_ta_batch_count(void)
{
    return ta_nbatches;
}

float zeebo_ta_batch_z(unsigned i)
{
    return ta_batches[i].zmax;
}

void zeebo_ta_batch(unsigned i, unsigned *isp, unsigned *tsp, unsigned *tex, unsigned *list_no, unsigned *first, unsigned *count)
{
    *isp = ta_batches[i].isp;
    *tsp = ta_batches[i].tsp;
    *tex = ta_batches[i].tex;
    *list_no = ta_batches[i].list;
    *first = ta_batches[i].first;
    *count = ta_batches[i].count;
}

/* ---- textures ---- */

#define TEX_MAX 1024

/* how many textures of each pixel format (0 to 7), twiddled-or-not and VQ were decoded: reported by zeebo_ta_submit */
static unsigned fmt_seen[8][2][2];
extern void zeebo_note(const char *what, unsigned value);

unsigned zeebo_vq_variant;

static unsigned spread_bits(unsigned v)
{
    v = (v | (v << 8)) & 0x00FF00FFu;
    v = (v | (v << 4)) & 0x0F0F0F0Fu;
    v = (v | (v << 2)) & 0x33333333u;
    v = (v | (v << 1)) & 0x55555555u;
    return v;
}

static unsigned tw_index(unsigned x, unsigned y, unsigned w, unsigned h)
{
    unsigned m = w < h ? w : h;
    unsigned idx = spread_bits(y & (m - 1)) | (spread_bits(x & (m - 1)) << 1);

    /* m is a power of two: the strips of m*m texels are indexed by the shift */
    if (w > h) {
        idx += (x & ~(m - 1)) * m;
    } else if (h > w) {
        idx += (y & ~(m - 1)) * m;
    }
    return idx;
}

/* FNV over the bytes, a word at a time when the data is aligned (the hash only has to change when the data does) */
static unsigned hash_bytes(unsigned hash, const unsigned char *p, unsigned n)
{
    unsigned i = 0;

    if (!((uintptr_t)p & 3)) {
        for (; i + 4 <= n; i += 4) {
            hash = (hash ^ *(const unsigned *)(p + i)) * 16777619u;
        }
    }
    for (; i < n; i++) {
        hash = (hash ^ p[i]) * 16777619u;
    }
    return hash;
}

static unsigned texel16(const unsigned char *p, unsigned fmt)
{
    unsigned v = (unsigned)p[0] | ((unsigned)p[1] << 8);
    unsigned r, g, b, a;

    if (fmt == 0) {
        a = (v & 0x8000) ? 255 : 0;
        r = ((v >> 10) & 31) * 255 / 31;
        g = ((v >> 5) & 31) * 255 / 31;
        b = (v & 31) * 255 / 31;
    } else if (fmt == 1) {
        a = 255;
        r = ((v >> 11) & 31) * 255 / 31;
        g = ((v >> 5) & 63) * 255 / 63;
        b = (v & 31) * 255 / 31;
    } else {
        a = ((v >> 12) & 15) * 17;
        r = ((v >> 8) & 15) * 17;
        g = ((v >> 4) & 15) * 17;
        b = (v & 15) * 17;
    }
    return r | (g << 8) | (b << 16) | (a << 24);
}

static unsigned ilog2(unsigned v)
{
    unsigned n = 0;

    while (v > 1) {
        v >>= 1;
        n++;
    }
    return n;
}

/* the offsets of the mipmap chains' largest level, from the start of the surface (Kamui's tables, kmtex_kamui_lib.c) */
static const unsigned texel16_off[11] = {6, 8, 16, 48, 176, 688, 2736, 10928, 43696, 174768, 699056};
static const unsigned palette4_off[11] = {1, 2, 4, 12, 44, 172, 684, 2732, 10924, 43692, 174764};
static const unsigned palette8_off[11] = {3, 4, 8, 24, 88, 344, 1368, 5464, 21848, 87384, 349528};
static const unsigned vq_index_off[11] = {1, 2, 6, 22, 86, 342, 1366, 5462, 21846, 87382, 349526};
static const unsigned vq_index_bytes[11] = {0, 1, 4, 16, 64, 256, 1024, 4096, 16384, 65536, 262144};

/* out: RGBA bytes, w*h of them (NULL: only the hash and the size). Returns 0 when the texture cannot be read. *sum is a hash of what was read, for the caller's cache */
int zeebo_ta_decode(unsigned tex, unsigned tsp, unsigned char *out, int *w_out, int *h_out, unsigned *sum)
{
    unsigned w = 8u << ((tsp >> 3) & 7);
    unsigned h = 8u << (tsp & 7);
    unsigned addr = (tex & 0x1FFFFF) << 3;
    unsigned fmt = (tex >> 27) & 7;
    int twiddled = !((tex >> 26) & 1);
    int vq = (int)((tex >> 30) & 1);
    int mip = (int)((tex >> 31) & 1);
    unsigned x, y, hash = 2166136261u, i;
    const unsigned char *src;
    unsigned lw = ilog2(w);

    if (w > TEX_MAX || h > TEX_MAX || addr >= 0x600000u /* VRAM_BYTES */) {
        return 0;
    }
    src = &zeebo_vram[addr];
    if (out) {
        static unsigned logged;

        fmt_seen[fmt][twiddled][vq]++;
        if (logged < 70) {
            logged++;
            zeebo_note("SA2G tex word", tex);
            zeebo_note("  tsp", tsp);
        }
    }
    if (vq) {
        const unsigned char *idx = src + 2048;

        if (mip) {
            idx += vq_index_off[lw] - vq_index_bytes[lw];
        }
        for (y = 0; out && y < h; y++) {
            for (x = 0; x < w; x++) {
                unsigned blk = idx[(zeebo_vq_variant & 2) ? tw_index(y >> 1, x >> 1, h >> 1, w >> 1) : tw_index(x >> 1, y >> 1, w >> 1, h >> 1)];
                unsigned t = (zeebo_vq_variant & 1) ? (((y & 1) << 1) | (x & 1)) : (((x & 1) << 1) | (y & 1));
                unsigned px = texel16(&src[blk * 8 + t * 2], fmt);

                out[(y * w + x) * 4] = (unsigned char)px;
                out[(y * w + x) * 4 + 1] = (unsigned char)(px >> 8);
                out[(y * w + x) * 4 + 2] = (unsigned char)(px >> 16);
                out[(y * w + x) * 4 + 3] = (unsigned char)(px >> 24);
            }
        }
        { unsigned n = 2048 + (w * h) / 4; hash = hash_bytes(hash, src, n < 4096 ? n : 4096); }
    } else if (fmt <= 2) {
        const unsigned char *base = src;

        if (mip && twiddled) {
            base += texel16_off[lw];
        }
        for (y = 0; out && y < h; y++) {
            for (x = 0; x < w; x++) {
                unsigned o = twiddled ? tw_index(x, y, w, h) : y * w + x;
                unsigned px = texel16(&base[o * 2], fmt);

                out[(y * w + x) * 4] = (unsigned char)px;
                out[(y * w + x) * 4 + 1] = (unsigned char)(px >> 8);
                out[(y * w + x) * 4 + 2] = (unsigned char)(px >> 16);
                out[(y * w + x) * 4 + 3] = (unsigned char)(px >> 24);
            }
        }
        { unsigned n = w * h * 2; hash = hash_bytes(hash, base, n < 4096 ? n : 4096); }
    } else if (fmt == 5 || fmt == 6) {
        /* 4 and 8 bit palettized: the texel is an index into zeebo_palette (njPalette.c) in the mode njSetPaletteMode set. The
         * selector (texture word bits 26 to 21) picks 16 colors for 4 bit; for 8 bit its top two bits pick 256 */
        const unsigned sel = (tex >> 21) & 0x3F;
        const unsigned pbase = fmt == 5 ? sel * 16 : ((sel >> 4) & 3) * 256;
        const unsigned char *base = src;

        if (mip && twiddled) {
            base += fmt == 5 ? palette4_off[lw] : palette8_off[lw];
        }
        for (y = 0; out && y < h; y++) {
            for (x = 0; x < w; x++) {
                unsigned o = twiddled ? tw_index(x, y, w, h) : y * w + x;
                unsigned idx = fmt == 5 ? ((base[o >> 1] >> ((o & 1) * 4)) & 15) : base[o];
                unsigned c = zeebo_palette[(pbase + idx) & 1023];
                unsigned px;

                if (zeebo_palette_mode == 3) {
                    px = ((c >> 16) & 255) | (c & 0xFF00) | ((c & 255) << 16) | (c & 0xFF000000u);
                } else {
                    unsigned char b2[2];

                    b2[0] = (unsigned char)c;
                    b2[1] = (unsigned char)(c >> 8);
                    px = texel16(b2, (unsigned)zeebo_palette_mode);
                }
                out[(y * w + x) * 4] = (unsigned char)px;
                out[(y * w + x) * 4 + 1] = (unsigned char)(px >> 8);
                out[(y * w + x) * 4 + 2] = (unsigned char)(px >> 16);
                out[(y * w + x) * 4 + 3] = (unsigned char)(px >> 24);
            }
        }
        { unsigned n = w * h / (fmt == 5 ? 2 : 1); hash = hash_bytes(hash, base, n < 4096 ? n : 4096); }
        for (i = 0; i < 256; i++) {
            hash = (hash ^ zeebo_palette[(pbase + i) & 1023]) * 16777619u;
        }
    } else {
        /* YUV and bump formats: a flat gray until they are read */
        for (i = 0; out && i < w * h; i++) {
            out[i * 4] = out[i * 4 + 1] = out[i * 4 + 2] = 160;
            out[i * 4 + 3] = 255;
        }
        hash ^= fmt;
    }
    *w_out = (int)w;
    *h_out = (int)h;
    *sum = hash;
    return 1;
}
