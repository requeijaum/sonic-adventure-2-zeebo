/* Zeebo bodies for the surface searches of src/collision/mesh.src (SH-4): polygon_find_floor and
 * polygon_find_heights, and the tests they run on each polygon. Read from the assembly and its comments, which
 * mesh.h repeats. The order of every float operation follows the assembly, including the two shipped bugs it
 * tags (the floor search passes one polygon untested where it skips ahead; its comparison of two floors reads
 * the normal's y where the point's belongs), because the game's physics was tuned with them.
 *
 * Two departures, both where the assembly reads memory that holds no polygon (the original reads low RAM, the
 * Zeebo would fault): a mesh with no polygon returns at once, and a skip that runs off the end of the mesh's
 * list ends the search. */
#include <ninja.h>
#include <machine.h>
#include "collision/polygon.h"
#include "collision/surface.h"
#include "collision/mesh.h"

/* a search tests a polygon only where the probe's pos lies within the polygon's radius2 plus this of its
 * center, as a squared distance */
#define MESH_MARGIN2 900.0F
/* Ninja angles a radian: 10430, where 65536 / 2 pi is 10430.38 */
#define MESH_ANGLE_PER_RADIAN 10430.0F
/* a polygon is edge-on where its normal's y, squared, is at most this (0.0001); the level divides by that y */
#define MESH_EDGE_ON_Y2 1.0e-4F
/* how far under and over the probe's y a height search starts below's and above's levels */
#define MESH_LEVEL_START 220.0F

extern struct collision_mesh *collision_mesh_list;

/* whether the search under way has taken a surface, which it returns */
static Sint32 mesh_found;

/* FR0 = (x - a.x)(b.z - a.z) - (z - a.z)(b.x - a.x): its sign says which side of the line through a and b the
 * point (x, z) lies on */
static Float mesh_edge_side(const NJS_POINT3 *a, const NJS_POINT3 *b, Float x, Float z)
{
    Float bx = b->x - a->x;
    Float bz = b->z - a->z;
    Float px = x - a->x;
    Float pz = z - a->z;

    return px * bz - pz * bx;
}

/* the polygon counts where the point's x and z lie within its three edges or on one: no two of the three
 * sides disagree, a product under 0 being a disagreement */
static Bool mesh_inside(const struct polygon *poly, Float x, Float z, Float side[3])
{
    Float s1 = mesh_edge_side(&poly->vertex[0], &poly->vertex[1], x, z);
    Float s2 = mesh_edge_side(&poly->vertex[1], &poly->vertex[2], x, z);
    Float s3 = mesh_edge_side(&poly->vertex[2], &poly->vertex[0], x, z);

    side[0] = s1;
    side[1] = s2;
    side[2] = s3;
    if (0.0F > s1 * s2) {
        return FALSE;
    }
    if (0.0F > s2 * s3) {
        return FALSE;
    }
    if (0.0F > s1 * s3) {
        return FALSE;
    }
    return TRUE;
}

/* (b - a) x (c - a): twice the triangle's area, in the order the assembly takes the products */
static void mesh_triangle_normal(const struct polygon *poly, NJS_VECTOR *n)
{
    Float bx = poly->vertex[1].x - poly->vertex[0].x;
    Float by = poly->vertex[1].y - poly->vertex[0].y;
    Float bz = poly->vertex[1].z - poly->vertex[0].z;
    Float cx = poly->vertex[2].x - poly->vertex[0].x;
    Float cy = poly->vertex[2].y - poly->vertex[0].y;
    Float cz = poly->vertex[2].z - poly->vertex[0].z;

    n->x = by * cz - bz * cy;
    n->y = bz * cx - bx * cz;
    n->z = bx * cy - by * cx;
}

/* the surface the polygon gives at the probe's x and z: its level, its unit normal (FIPR's sum of squares, then
 * FSRRA), and the tilt that turns y to that normal, cut toward 0 */
static void mesh_take(struct surface_side *side, Uint32 flags, Float level, const NJS_VECTOR *n)
{
    Float sum = n->x * n->x + n->y * n->y + n->z * n->z + 0.0F;
    Float inv = fsrra(sum);
    NJS_VECTOR unit;

    mesh_found = 1;
    side->found = TRUE;
    side->flags = flags;
    side->pos = level;
    unit.x = n->x * inv;
    unit.y = n->y * inv;
    unit.z = n->z * inv;
    side->normal = unit;
    side->ang_z = (Angle)(-(atan2f(unit.x, unit.y) * MESH_ANGLE_PER_RADIAN));
    side->ang_x = (Angle)(asinf(unit.z) * MESH_ANGLE_PER_RADIAN);
}

/* the plane's y at the probe's x and z: (n . a - n.x * x - n.z * z) / n.y. the assembly sums n . a by FIPR, which
 * adds its four products from zero in order (the fourth is 0 * 0) */
static Float mesh_level(const struct polygon *poly, const NJS_VECTOR *n, Float x, Float z)
{
    Float dot = 0.0F;

    dot += poly->vertex[0].x * n->x;
    dot += poly->vertex[0].y * n->y;
    dot += poly->vertex[0].z * n->z;
    dot += 0.0F * 0.0F;
    return -(x * n->x + z * n->z + -dot) / n->y;
}

/* test the polygon against the floor probe */
static void mesh_test_floor(struct floor_probe *probe, const struct polygon *poly, Uint32 mesh_flags)
{
    Float side[3];
    NJS_VECTOR n;
    Float level;

    if (!mesh_inside(poly, probe->pos.x, probe->pos.z, side)) {
        return;
    }
    mesh_triangle_normal(poly, &n);
    if (!(n.y * n.y > MESH_EDGE_ON_Y2)) {
        return;
    }
    level = mesh_level(poly, &n, probe->pos.x, probe->pos.z);
    if (probe->floor.found != 0) {
        /* @bug logic, as the assembly has it: each distance is measured from the normal's y, and the second
         * FABS takes the new level's again, so the kept floor's stays signed */
        Float fresh = level - n.y;
        Float kept = probe->floor.pos - n.y;

        if (fresh < 0.0F) {
            fresh = -fresh;
        }
        if (!(kept > fresh)) {
            return;
        }
    }
    mesh_take(&probe->floor, mesh_flags, level, &n);
}

/* test the polygon against the height probe: a level at or under the probe's y replaces below's where it is
 * higher or below has none; a level over it replaces above's where it is no higher or above has none */
static void mesh_test_heights(struct height_probe *probe, const struct polygon *poly, Uint32 mesh_flags)
{
    Float side[3];
    NJS_VECTOR n;
    Float level;
    struct surface_side *target;

    if (!mesh_inside(poly, probe->pos.x, probe->pos.z, side)) {
        return;
    }
    mesh_triangle_normal(poly, &n);
    if (!(n.y * n.y > MESH_EDGE_ON_Y2)) {
        return;
    }
    level = mesh_level(poly, &n, probe->pos.x, probe->pos.z);
    if (level > probe->pos.y) {
        target = &probe->above;
        if (target->found != 0 && level > target->pos) {
            return;
        }
    } else {
        target = &probe->below;
        if (target->found != 0 && !(level > target->pos)) {
            return;
        }
    }
    mesh_take(target, mesh_flags, level, &n);
}

/* whether the polygon's center lies within the polygon's radius2 + MESH_MARGIN2 of pos, the three squared
 * differences added in turn and each sum tested */
static Bool mesh_near(const struct polygon *poly, const NJS_POINT3 *pos)
{
    Float reach = poly->radius2 + MESH_MARGIN2;
    Float dx = poly->center.x - pos->x;
    Float d = dx * dx;
    Float dy;
    Float dz;

    if (d > reach) {
        return FALSE;
    }
    dy = poly->center.y - pos->y;
    d = d + dy * dy;
    if (d > reach) {
        return FALSE;
    }
    dz = poly->center.z - pos->z;
    d = d + dz * dz;
    return !(d > reach);
}

/* the walk both searches share: a window in z from z - span to z + span; the walk starts at the mesh's first
 * polygon where its center lies at or past the window's low end, else at the mesh's last, going back, where
 * that center lies at or before the high end, else at the polygon a skip forward leaves it on. skip_tests_next
 * is the one difference between the two searches' skips: the floor's tests the center of the polygon it leaves
 * (so it passes the first polygon at or past the low end untested), the heights' the one it moves to */
static void mesh_walk(const struct collision_mesh *mesh, const NJS_POINT3 *pos, Bool skip_tests_next,
                      void (*test)(void *, const struct polygon *, Uint32), void *probe)
{
    Float lo = pos->z - mesh->span;
    Float hi = pos->z + mesh->span;
    struct polygon *p = mesh->polygons;
    Float cz;

    if (p == NULL) {
        return;
    }
    cz = p->center.z;
    if (lo > cz) {
        if (mesh->last->center.z > hi) {
            Float seen = cz;

            for (;;) {
                p = p->next;
                if (skip_tests_next) {
                    if (p == NULL) {
                        return;
                    }
                    seen = p->center.z;
                    if (!(lo > seen)) {
                        break;
                    }
                } else {
                    Bool again = lo > seen;

                    if (p == NULL) {
                        return;
                    }
                    seen = p->center.z;
                    if (!again) {
                        break;
                    }
                }
            }
        } else {
            /* backward from the last polygon, to the first center before the window's low end */
            for (p = mesh->last; p != NULL; p = p->prev) {
                if (lo > p->center.z) {
                    break;
                }
                if (mesh_near(p, pos)) {
                    test(probe, p, mesh->flags);
                }
            }
            return;
        }
    }
    /* forward from p, to the first center at or past the window's high end */
    for (; p != NULL; p = p->next) {
        if (!(hi > p->center.z)) {
            break;
        }
        if (mesh_near(p, pos)) {
            test(probe, p, mesh->flags);
        }
    }
}

static void floor_test(void *probe, const struct polygon *p, Uint32 flags)
{
    mesh_test_floor(probe, p, flags);
}

static void heights_test(void *probe, const struct polygon *p, Uint32 flags)
{
    mesh_test_heights(probe, p, flags);
}

static struct collision_mesh *mesh_of(NJS_OBJECT *object)
{
    struct collision_mesh *mesh;

    for (mesh = collision_mesh_list; mesh != NULL; mesh = mesh->next) {
        if (mesh->object == object) {
            return mesh;
        }
    }
    return NULL;
}

Bool polygon_find_floor(struct floor_probe *probe, NJS_OBJECT *object, Uint32 flags)
{
    struct collision_mesh *mesh;

    (void)flags;
    probe->floor.found = 0;
    mesh = mesh_of(object);
    if (mesh == NULL) {
        return 0;
    }
    mesh_found = 0;
    mesh_walk(mesh, &probe->pos, FALSE, floor_test, probe);
    return mesh_found;
}

Bool polygon_find_heights(struct height_probe *probe, NJS_OBJECT *object, Uint32 flags)
{
    struct collision_mesh *mesh;

    (void)flags;
    probe->below.found = 0;
    probe->above.found = 0;
    mesh = mesh_of(object);
    if (mesh == NULL) {
        return 0;
    }
    mesh_found = 0;
    probe->below.pos = probe->pos.y - MESH_LEVEL_START;
    probe->above.pos = probe->pos.y + MESH_LEVEL_START;
    mesh_walk(mesh, &probe->pos, TRUE, heights_test, probe);
    return mesh_found;
}
