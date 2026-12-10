#include <ninja.h>
#include <nj_cnk.h>
#include "zquality.h"

#ifndef ZQ_ABL_DEFAULT
#define ZQ_ABL_DEFAULT 0u
#endif
int zq_cat = ZQ_OBJ;
unsigned zq_abl = ZQ_ABL_DEFAULT;
#ifndef ZQ_ABL2_DEFAULT
#define ZQ_ABL2_DEFAULT 0u
#endif
unsigned zq_abl2 = ZQ_ABL2_DEFAULT;
int zq_vtx_frame = 0;
#ifndef ZQ_K
#define ZQ_K 1
/* shipping values: far (view depth) and min on-screen radius in pixels per category: OBJ, PLAYER, LAND, LANDD */
#define ZQ_FAR_OBJ 250.0F
#define ZQ_FAR_LAND 600.0F
#define ZQ_PX_OBJ 2.0F
#define ZQ_PX_LAND 2.0F
#define ZQ_BUDGET 0
#endif
Float zq_far[ZQ_NCAT] = {ZQ_FAR_OBJ, 0, ZQ_FAR_LAND, ZQ_FAR_LAND};
Float zq_min_px[ZQ_NCAT] = {ZQ_PX_OBJ, 0, ZQ_PX_LAND, ZQ_PX_LAND};
int zq_budget = ZQ_BUDGET;
Float zq_budget_floor = 0.3F;

void zq_frame_begin(void)
{
    zq_vtx_frame = 0;
}

int zq_skip_sphere(int cat, Float cx, Float cy, Float cz, Float r)
{
    Float far_lim, d;

    if (zq_abl & (1u << cat)) {
        return 1;
    }
    if (cat == ZQ_PLAYER) {
        return 0;
    }
    far_lim = zq_far[cat];
    if (far_lim > 0.0F && zq_budget > 0 && zq_vtx_frame > 0) {
        Float f = 1.0F - (Float)zq_vtx_frame / (Float)zq_budget;
        if (f < zq_budget_floor) {
            f = zq_budget_floor;
        }
        far_lim *= f;
    }
    if (far_lim > 0.0F || zq_min_px[cat] > 0.0F) {
        shz_vec4_t v = shz_xmtrx_transform_vec4(shz_vec4_init(cx, cy, cz, 1.0F));
        d = -v.z;
        if (far_lim > 0.0F && d - r > far_lim) {
            return 1;
        }
        if (zq_min_px[cat] > 0.0F && d > 0.0F && r * _nj_screen_.dist < zq_min_px[cat] * d) {
            return 1;
        }
    }
    return 0;
}

int zq_skip_model(const NJS_CNK_MODEL *model)
{
    return zq_skip_sphere(zq_cat, model->center.x, model->center.y, model->center.z, model->r);
}

#ifndef ZQ_SKIPNAME
#define ZQ_SKIPNAME 0
#endif
const char *zq_skipname = ZQ_SKIPNAME;

int zq_name_eq(const char *a, const char *b)
{
    while (*a && *a == *b) {
        a++;
        b++;
    }
    return *a == *b;
}
