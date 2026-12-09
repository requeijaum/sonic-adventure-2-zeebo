/* the collision pools and buckets: src/collision/mesh.src (SH-4 asm) against ports/zeebo/src/mesh_zeebo.c.
 * The records are laid out as the tree's (collision/polygon.h) under pack(4), so the asm's offsets hold on the
 * SH-4 and the host's own pointer size holds on the host; what is emitted is a record's index in its array,
 * never an address. The first mesh's prev is not compared: the asm keeps the list's negated address there,
 * the Zeebo body keeps null.
 * sh4: build/dc/src/collision/mesh.o
 * zeebo: ports/zeebo/src/mesh_zeebo.c
 * ulps: 0 */
#include "../oracle.h"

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
#pragma pack(pop)

extern struct msh *collision_mesh_list;
void polygon_pool_init(struct pol *polygons, int count);
struct pol *collision_mesh_add_polygon(struct msh *mesh);
void collision_mesh_pool_init(struct msh *meshes, int count);
struct msh *collision_mesh_alloc(void);
void collision_mesh_free(struct msh *mesh);
void collision_mesh_clear_buckets(void);
struct pol *polygon_alloc(float z);
void collision_mesh_take_buckets(struct msh *mesh);

#define NP 12
#define NM 5
static struct pol P[NP];
static struct msh M[NM];

static unsigned pidx(const struct pol *p)
{
    return p ? (unsigned)(p - P) : 99u;
}

static unsigned midx(const struct msh *m)
{
    return m ? (unsigned)(m - M) : 99u;
}

static void walk_polygons(const char *tag, const struct msh *m)
{
    const struct pol *p;
    int n = 0;

    emit("first", pidx(m->polygons));
    emit("last", pidx(m->last));
    for (p = m->polygons; p && n < NP; p = p->next, n++) {
        emit(tag, pidx(p));
    }
    for (p = m->last, n = 0; p && n < NP; p = p->prev, n++) {
        emit("back", pidx(p));
    }
}

static void walk_list(const char *tag)
{
    const struct msh *m;
    int n = 0;

    for (m = collision_mesh_list; m && n < NM; m = m->next, n++) {
        emit(tag, midx(m));
        if (m != collision_mesh_list) {
            emit("mprev", midx(m->prev));
        }
    }
    emit("end", (unsigned)n);
}

void oracle_run(void)
{
    static const float zs[] = {-1000.0F, -17.0F, -16.0F, -1.0F, 0.0F, 5.0F, 16.0F, 100.0F, 999.0F, 1000.0F, 2000.0F};
    struct msh *a;
    struct msh *b;
    struct msh *c;
    unsigned i;

    polygon_pool_init(P, NP);
    collision_mesh_pool_init(M, NM);
    emit("list0", collision_mesh_list == 0);
    collision_mesh_clear_buckets();
    for (i = 0; i < sizeof zs / sizeof zs[0]; i++) {
        struct pol *p = polygon_alloc(zs[i]);

        emit("alloc", pidx(p));
    }
    emit("alloc_full", pidx(polygon_alloc(3.0F)));
    a = collision_mesh_alloc();
    emit("mesh_a", midx(a));
    a->polygons = (struct pol *)0;
    collision_mesh_take_buckets(a);
    walk_polygons("a", a);
    walk_list("l1");
    b = collision_mesh_alloc();
    c = collision_mesh_alloc();
    emit("mesh_b", midx(b));
    emit("mesh_c", midx(c));
    walk_list("l2");
    emit("mesh_full", midx(collision_mesh_alloc()));
    collision_mesh_free(b);
    walk_list("l3");
    collision_mesh_free(c);
    walk_list("l4");
    collision_mesh_free(a);
    walk_list("l5");
    /* the polygons of a went back to the pool: a new pool use must find them */
    collision_mesh_clear_buckets();
    emit("again", pidx(polygon_alloc(40.0F)));
    emit("again2", pidx(polygon_alloc(-40.0F)));
    b = collision_mesh_alloc();
    emit("reuse_b", midx(b));
    b->polygons = (struct pol *)0;
    b->last = (struct pol *)0;
    emit("add1", pidx(collision_mesh_add_polygon(b)));
    emit("add2", pidx(collision_mesh_add_polygon(b)));
    walk_polygons("b", b);
}
