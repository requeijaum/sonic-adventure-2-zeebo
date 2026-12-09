/* polygon_find_floor and polygon_find_heights: src/collision/mesh.src (SH-4 asm) against
 * ports/zeebo/src/mesh_zeebo.c and mesh_search_zeebo.c, on random meshes built through the pool and bucket calls.
 * Needs the patched qemu (FIPR, FSRRA). Both sides call the same atan2f and asinf, defined here with
 * plain arithmetic, so what is compared is the search and its tests, not a libm. The angles are integers cut from
 * float products, so they may differ by a unit where the unit normal's last bit does (aunits).
 * sh4: build/dc/src/collision/mesh.o
 * zeebo: ports/zeebo/src/mesh_zeebo.c ports/zeebo/src/mesh_search_zeebo.c
 * ulps: 0
 * aunits: 0 */
#include "../oracle.h"

/* the same libm on both sides */
static float atan_poly(float x)
{
    float x2 = x * x;

    return x * (0.9998660F + x2 * (-0.3302995F + x2 * (0.1801410F + x2 * (-0.0851330F + x2 * 0.0208351F))));
}

float atan2f(float y, float x)
{
    float ax = x < 0.0F ? -x : x;
    float ay = y < 0.0F ? -y : y;
    float r;

    if (ax == 0.0F && ay == 0.0F) {
        return 0.0F;
    }
    r = ay <= ax ? atan_poly(ay / ax) : 1.5707963F - atan_poly(ax / ay);
    if (x < 0.0F) {
        r = 3.1415927F - r;
    }
    return y < 0.0F ? -r : r;
}

float asinf(float x)
{
    return atan2f(x, __builtin_sqrtf(1.0F - x * x));
}

#ifdef __sh__
double atan2(double y, double x)
{
    return atan2f((float)y, (float)x);
}
#endif

#pragma pack(push, 4)
struct pol {
    struct pol *next;
    struct pol *prev;
    float center[3];
    float radius2;
    float vertex[9];
    unsigned attr;
};
struct msh {
    struct msh *next;
    struct msh *prev;
    void *object;
    unsigned flags;
    struct pol *polygons;
    struct pol *last;
    int unk_18;
    struct pol **near;
    int unk_20;
    int near_count;
    float span;
    float unk_2c;
    float center[3];
    int unk_3c;
};
struct side {
    int found;
    unsigned flags;
    int ang_x;
    int ang_z;
    float pos;
    float normal[3];
};
struct floor_probe {
    float pos[3];
    struct side floor;
};
struct height_probe {
    float pos[3];
    struct side below;
    struct side above;
};
#pragma pack(pop)

extern struct msh *collision_mesh_list;
void polygon_pool_init(struct pol *polygons, int count);
void collision_mesh_pool_init(struct msh *meshes, int count);
struct msh *collision_mesh_alloc(void);
void collision_mesh_clear_buckets(void);
struct pol *polygon_alloc(float z);
void collision_mesh_take_buckets(struct msh *mesh);
int polygon_find_floor(struct floor_probe *probe, void *object, unsigned flags);
int polygon_find_heights(struct height_probe *probe, void *object, unsigned flags);

#define NP 24
static struct pol P[NP];
static struct msh M[4];
static char object_a;
static char object_b;
static char object_none;

static void emit_side(const char *tag, const struct side *s)
{
    emit(tag, (unsigned)s->found);
    emit("flags", s->flags);
    emit("a_angx", (unsigned)s->ang_x);
    emit("a_angz", (unsigned)s->ang_z);
    emit("f_pos", fbits(s->pos));
    emit("f_nx", fbits(s->normal[0]));
    emit("f_ny", fbits(s->normal[1]));
    emit("f_nz", fbits(s->normal[2]));
}

static void junk_side(struct side *s)
{
    s->found = 7;
    s->flags = 0x7777u;
    s->ang_x = 11;
    s->ang_z = 13;
    s->pos = 5.0F;
    s->normal[0] = s->normal[1] = s->normal[2] = 9.0F;
}

static void build(int count, float spread, float span, void *object, unsigned flags)
{
    int i;
    int j;
    struct msh *m;

    collision_mesh_clear_buckets();
    for (i = 0; i < count; i++) {
        float v[9];
        float c[3];
        float r2 = 0.0F;
        struct pol *p;

        for (j = 0; j < 9; j++) {
            v[j] = rndf(spread);
        }
        c[0] = (v[0] + v[3] + v[6]) * 0.3333F;
        c[1] = (v[1] + v[4] + v[7]) * 0.3333F;
        c[2] = (v[2] + v[5] + v[8]) * 0.3333F;
        for (j = 0; j < 3; j++) {
            float dx = v[3 * j] - c[0];
            float dy = v[3 * j + 1] - c[1];
            float dz = v[3 * j + 2] - c[2];
            float d = dx * dx + dy * dy + dz * dz;

            if (d > r2) {
                r2 = d;
            }
        }
        p = polygon_alloc(c[2]);
        if (!p) {
            break;
        }
        for (j = 0; j < 9; j++) {
            p->vertex[j] = v[j];
        }
        p->center[0] = c[0];
        p->center[1] = c[1];
        p->center[2] = c[2];
        p->radius2 = r2;
        p->attr = 0;
    }
    m = collision_mesh_alloc();
    m->object = object;
    m->flags = flags;
    m->span = span;
    collision_mesh_take_buckets(m);
}

void oracle_run(void)
{
    int trial;
    int probe;

    for (trial = 0; trial < 40; trial++) {
        int count = 3 + (int)(rnd() % 16);
        float spread = 12.0F + (float)(rnd() % 40);
        float span = 6.0F + (float)(rnd() % 40);

        polygon_pool_init(P, NP);
        collision_mesh_pool_init(M, 4);
        build(count / 2 + 1, spread, span, &object_b, 0x42u);
        build(count, spread, span, &object_a, 0x1234u + (unsigned)trial);
        emit("trial", (unsigned)trial);
        for (probe = 0; probe < 8; probe++) {
            struct floor_probe fp;
            struct height_probe hp;
            void *obj = (probe == 7) ? (void *)&object_none : (void *)&object_a;

            fp.pos[0] = rndf(spread);
            fp.pos[1] = rndf(spread);
            fp.pos[2] = rndf(spread);
            junk_side(&fp.floor);
            emit("ret_floor", (unsigned)polygon_find_floor(&fp, obj, 0));
            emit_side("floor", &fp.floor);
            hp.pos[0] = rndf(spread);
            hp.pos[1] = rndf(spread);
            hp.pos[2] = rndf(spread);
            junk_side(&hp.below);
            junk_side(&hp.above);
            emit("ret_heights", (unsigned)polygon_find_heights(&hp, obj, 0));
            emit_side("below", &hp.below);
            emit_side("above", &hp.above);
        }
    }
}
