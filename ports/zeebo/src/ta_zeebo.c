/* The TA's parameter stream as the game wrote it (the store queue ring, sq_zeebo.c), read at kmRender into triangles for the
 * applet to draw: screen-space positions, a color per vertex. Textures are not read yet: a textured vertex takes its base color.
 *
 * Parameter layout (the PowerVR TA's): word 0 is the control word: bits 31-29 the type (0 end of list, 1 user clip, 2 object
 * list set, 4 polygon or modifier header, 5 sprite header, 7 vertex), bit 28 the end of a strip, bits 5-4 the color type (0
 * packed, 1 floats, 2 and 3 intensity), bit 3 texture, bit 2 offset color, bit 0 16-bit UVs. Parameters are 32 bytes, or 64 for
 * a header with an offset or volume color and for float colors with texture or sprites. */
#include <stddef.h>

extern unsigned zeebo_sq_ring[];

#define TA_RING_MASK 0xFFFFF
#define TA_MAX_VERTS 60000

static float ta_xy[TA_MAX_VERTS][2];
static unsigned char ta_rgba[TA_MAX_VERTS][4];
static unsigned ta_count;
unsigned zeebo_ta_frames;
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

static void put(float x, float y, const unsigned char *c)
{
    if (ta_count < TA_MAX_VERTS) {
        ta_xy[ta_count][0] = x;
        ta_xy[ta_count][1] = y;
        ta_rgba[ta_count][0] = c[0];
        ta_rgba[ta_count][1] = c[1];
        ta_rgba[ta_count][2] = c[2];
        ta_rgba[ta_count][3] = c[3];
        ta_count++;
    }
}

struct sv {
    float x, y;
    unsigned char c[4];
};

static void packed(unsigned argb, unsigned char *c)
{
    c[0] = (unsigned char)(argb >> 16);
    c[1] = (unsigned char)(argb >> 8);
    c[2] = (unsigned char)argb;
    c[3] = (unsigned char)(argb >> 24);
}

static void flush_strip(const struct sv *s, unsigned n)
{
    unsigned i;

    for (i = 2; i < n; i++) {
        const struct sv *a = (i & 1) ? &s[i - 1] : &s[i - 2];
        const struct sv *b = (i & 1) ? &s[i - 2] : &s[i - 1];

        put(a->x, a->y, a->c);
        put(b->x, b->y, b->c);
        put(s[i].x, s[i].y, s[i].c);
    }
}

static void list(const unsigned *w, unsigned n)
{
    unsigned pos = 0;
    unsigned hdr = 0;           /* the last polygon header's control word */
    int sprite = 0;
    unsigned char face[4] = {255, 255, 255, 255};
    struct sv strip[256];
    unsigned ns = 0;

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
            sprite = (type == 5);
            ns = 0;
            if (ct >= 2 && type == 4) {
                face[3] = byte01(f(w[pos + 4]));
                face[0] = byte01(f(w[pos + 5]));
                face[1] = byte01(f(w[pos + 6]));
                face[2] = byte01(f(w[pos + 7]));
            } else {
                face[0] = face[1] = face[2] = face[3] = 255;
            }
            pos += big ? 16 : 8;
            break;
        }
        case 7: {
            unsigned ct = (hdr >> 4) & 3;
            int tex = (hdr >> 3) & 1;
            unsigned size = 8;
            unsigned char c[4];

            if (sprite) {
                const unsigned char white[4] = {255, 255, 255, 255};
                float ax = f(w[pos + 1]), ay = f(w[pos + 2]);
                float bx = f(w[pos + 4]), by = f(w[pos + 5]);
                float cx = f(w[pos + 7]), cy = f(w[pos + 8]);
                float dx = f(w[pos + 10]), dy = f(w[pos + 11]);

                (void)white;
                put(ax, ay, face);
                put(bx, by, face);
                put(cx, cy, face);
                put(ax, ay, face);
                put(cx, cy, face);
                put(dx, dy, face);
                pos += 16;
                break;
            }
            if (ct == 1 && tex) {
                size = 16;
            }
            if (ct == 0) {
                packed(w[pos + (tex ? 6 : 6)], c);
            } else if (ct == 1) {
                unsigned o = tex ? 8 : 4;

                c[3] = byte01(f(w[pos + o]));
                c[0] = byte01(f(w[pos + o + 1]));
                c[1] = byte01(f(w[pos + o + 2]));
                c[2] = byte01(f(w[pos + o + 3]));
            } else {
                float in = f(w[pos + 6]);

                c[0] = byte01(f(w[pos + 6]) * (face[0] / 255.0F));
                c[1] = byte01(in * (face[1] / 255.0F));
                c[2] = byte01(in * (face[2] / 255.0F));
                c[3] = face[3];
            }
            if (ns < 256) {
                strip[ns].x = f(w[pos + 1]);
                strip[ns].y = f(w[pos + 2]);
                strip[ns].c[0] = c[0];
                strip[ns].c[1] = c[1];
                strip[ns].c[2] = c[2];
                strip[ns].c[3] = c[3];
                ns++;
            }
            if (ctl & 0x10000000) {
                flush_strip(strip, ns);
                ns = 0;
            }
            pos += size;
            break;
        }
        default:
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
    static const int order[3] = {0, 4, 2};
    int k;

    (void)lists;
    ta_count = 0;
    for (k = 0; k < 3; k++) {
        unsigned b = (unsigned)base[order[k]];
        unsigned n = (unsigned)(cursor[order[k]] - base[order[k]]);

        if (n > 0 && n < 0x100000) {
            list(&zeebo_sq_ring[((b & 0x3FFFFFF) >> 2) & TA_RING_MASK], n);
        }
    }
    zeebo_ta_frames++;
}

unsigned zeebo_ta_triangles(const float **xy, const unsigned char **rgba)
{
    *xy = &ta_xy[0][0];
    *rgba = &ta_rgba[0][0];
    return ta_count;
}
