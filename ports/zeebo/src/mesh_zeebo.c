/* Zeebo bodies for src/collision/mesh.src (SH-4): the collision meshes' pools, the buckets that sort a new
 * mesh's polygons by z, and the small distance routines. Read from the assembly, whose comments give the
 * contracts (mesh.h repeats them). The floor and height searches are in mesh_search_zeebo.c.
 *
 * One change of representation. The assembly keeps the first mesh of collision_mesh_list pointing back
 * at the list's address, negated (the list lies in P1, whose addresses are negative as an Sint32, so a
 * prev of 0 or more is the list's). The Zeebo's addresses have no such sign, so the first mesh's prev is
 * null instead. Nothing outside this file reads a mesh's prev (the callers walk next). */
#include <ninja.h>
#include "collision/polygon.h"
#include "collision/mesh.h"

struct bucket {
    struct polygon *first;
    struct polygon *last;
};

#define BUCKETS 128
#define BUCKET_BITS 4

/* the first free polygon and the first free mesh; the first mesh in use; the 128 buckets */
static struct polygon *free_polygons;
static struct collision_mesh *free_meshes;
struct collision_mesh *collision_mesh_list;
static struct bucket mesh_buckets[BUCKETS];

/* link polygons[0..count) in order as the free polygons. count must be at least 2 */
void polygon_pool_init(struct polygon *polygons, int count)
{
    int i;

    free_polygons = polygons;
    for (i = 0; i < count - 1; i++) {
        polygons[i].next = &polygons[i + 1];
    }
    polygons[count - 1].next = NULL;
}

/* put a free polygon first in the mesh's polygons. an allocation never takes the pool's last record, so
 * that the free list's head is never null and a take reads its next without a test */
struct polygon *collision_mesh_add_polygon(struct collision_mesh *mesh)
{
    struct polygon *p = free_polygons;
    struct polygon *rest = p->next;

    if (rest == NULL) {
        return NULL;
    }
    free_polygons = rest;
    p->next = mesh->polygons;
    if (mesh->polygons != NULL) {
        mesh->polygons->prev = p;
    } else {
        mesh->last = p;
    }
    mesh->polygons = p;
    p->prev = NULL;
    return p;
}

void collision_mesh_pool_init(struct collision_mesh *meshes, int count)
{
    int i;

    free_meshes = meshes;
    for (i = 0; i < count - 1; i++) {
        meshes[i].next = &meshes[i + 1];
    }
    meshes[count - 1].next = NULL;
    collision_mesh_list = NULL;
}

/* take a free mesh and put it first in collision_mesh_list, writing only next and prev */
struct collision_mesh *collision_mesh_alloc(void)
{
    struct collision_mesh *mesh = free_meshes;
    struct collision_mesh *rest = mesh->next;

    if (rest == NULL) {
        return NULL;
    }
    free_meshes = rest;
    mesh->next = collision_mesh_list;
    if (collision_mesh_list != NULL) {
        collision_mesh_list->prev = mesh;
    }
    collision_mesh_list = mesh;
    mesh->prev = NULL;
    return mesh;
}

/* take the mesh out of collision_mesh_list and put it first in the free meshes */
static void mesh_release(struct collision_mesh *mesh)
{
    struct collision_mesh *next = mesh->next;
    struct collision_mesh *prev = mesh->prev;

    if (next != NULL) {
        next->prev = prev;
    }
    if (prev == NULL) {
        collision_mesh_list = next;
    } else {
        prev->next = next;
    }
    mesh->next = free_meshes;
    free_meshes = mesh;
}

/* splice the mesh's polygons onto the free polygons, null its object, and release it */
void collision_mesh_free(struct collision_mesh *mesh)
{
    if (mesh->polygons != NULL && mesh->last != NULL) {
        mesh->last->next = free_polygons;
        free_polygons = mesh->polygons;
    }
    mesh->object = NULL;
    mesh_release(mesh);
}

/* the squares of lengths: FIPR with the fourth element zeroed sums three products */
Float vector_length2(Float x, Float y, Float z)
{
    return x * x + y * y + z * z;
}

Float mesh_point_distance2(const NJS_POINT3 *from, const NJS_POINT3 *to)
{
    Float dx = from->x - to->x;
    Float dy = from->y - to->y;
    Float dz = from->z - to->z;

    return dx * dx + dy * dy + dz * dz;
}

/* leaving out y: its element of the FIPR vector is zeroed */
Float mesh_point_distance2_across(const NJS_POINT3 *from, const NJS_POINT3 *to)
{
    Float dx = from->x - to->x;
    Float dz = from->z - to->z;

    return dx * dx + dz * dz;
}

void collision_mesh_clear_buckets(void)
{
    int i;

    for (i = 0; i < BUCKETS; i++) {
        mesh_buckets[i].first = NULL;
        mesh_buckets[i].last = NULL;
    }
}

/* take a free polygon and put it first in the bucket for z: FTRC truncates z toward zero, an arithmetic
 * shift of BUCKET_BITS makes it a bucket number, BUCKETS/2 centres the numbers, and the ends clamp */
struct polygon *polygon_alloc(Float z)
{
    int bucket = ((int)z >> BUCKET_BITS) + BUCKETS / 2;
    struct bucket *b;
    struct polygon *p = free_polygons;
    struct polygon *rest = p->next;

    if (bucket < 0) {
        bucket = 0;
    }
    if (bucket > BUCKETS - 1) {
        bucket = BUCKETS - 1;
    }
    b = &mesh_buckets[bucket];
    if (rest == NULL) {
        return NULL;
    }
    free_polygons = rest;
    p->next = b->first;
    if (b->first != NULL) {
        b->first->prev = p;
    } else {
        b->last = p;
    }
    b->first = p;
    p->prev = NULL;
    return p;
}

/* join the buckets' lists, lowest z first, into the mesh's list. with every bucket empty the mesh's
 * polygons stay as they were and its last is null, as the assembly leaves them */
void collision_mesh_take_buckets(struct collision_mesh *mesh)
{
    struct polygon *last = NULL;
    int i = 0;

    while (i < BUCKETS && mesh_buckets[i].first == NULL) {
        i++;
    }
    if (i < BUCKETS) {
        mesh->polygons = mesh_buckets[i].first;
        last = mesh_buckets[i].last;
        for (i++; i < BUCKETS; i++) {
            if (mesh_buckets[i].first != NULL) {
                last->next = mesh_buckets[i].first;
                mesh_buckets[i].first->prev = last;
                last = mesh_buckets[i].last;
            }
        }
    }
    mesh->last = last;
}

/* point = XMTRX * (x, y, z, 1) in place */
void matrix_calc_point(NJS_POINT3 *point)
{
    shz_vec4_t v = shz_xmtrx_transform_vec4(shz_vec4_init(point->x, point->y, point->z, 1.0F));

    point->x = v.x;
    point->y = v.y;
    point->z = v.z;
}
