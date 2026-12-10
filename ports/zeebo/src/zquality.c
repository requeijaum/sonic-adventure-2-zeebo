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

/* ZEEBO logic/draw decoupling (catch-up). The Dreamcast game runs one 60 Hz logic step per vsync; here a drawn frame takes
 * ~70 ms, so with one step per frame the game clock runs at ~0.2x. stage_run asks zc_steps() how many logic steps (no draw,
 * no TA submit) to run before the next drawn frame: the steps owed by the clock (zeebo_uptime_ms, the clock of syTmr).
 * knobs (data): zc_enable 0/1, zc_fixed (>0: always that many steps per drawn frame), zc_max (cap of the dynamic count) */
#ifndef ZC_ENABLE
#define ZC_ENABLE 0
#endif
#ifndef ZC_MAX
#define ZC_MAX 3
#endif
#ifndef ZC_FIXED
#define ZC_FIXED 0
#endif
unsigned zc_abl; /* ablation mask (bench only): bit n set = logic phase n skipped (zquality.h ZP_*) */
unsigned zp_acc[ZP_N];
int zc_enable = ZC_ENABLE;
int zc_fixed = ZC_FIXED;
int zc_max = ZC_MAX;
unsigned zc_logic_total;
unsigned zc_draw_total;
static unsigned zc_last_ms;
static int zc_have_last;
static int zc_owed_us;
extern unsigned zeebo_uptime_ms(void);

extern void *zeebo_file_open(const char *path, int *size);
extern int zeebo_file_read(void *file, int offset, void *buf, int bytes);
extern void zeebo_file_close(void *file);

/* test knob: staged file zc.txt "ENABLE FIXED MAX" (decimal ints), e.g. "1 0 3"; absent = the defaults above */
static void zc_load(void)
{
    int size = 0;
    void *f = zeebo_file_open("zc.txt", &size);
    char b[48];
    int v[4] = {zc_enable, zc_fixed, zc_max, 0}, k = 0, i, n, in = 0;

    if (f == 0) {
        return;
    }
    n = zeebo_file_read(f, 0, b, size < 47 ? size : 47);
    zeebo_file_close(f);
    for (i = 0; i < n && k < 4; i++) {
        if (b[i] >= '0' && b[i] <= '9') {
            if (!in) {
                v[k] = 0;
                in = 1;
            }
            v[k] = v[k] * 10 + (b[i] - '0');
        } else if (in) {
            in = 0;
            k++;
        }
    }
    zc_enable = v[0];
    zc_fixed = v[1];
    zc_max = v[2];
    zc_abl = (unsigned)v[3];
}

void zc_init(void)
{
    static int loaded;

    if (!loaded) {
        loaded = 1;
        zc_load();
    }
}

int zc_steps(void)
{
    unsigned now = zeebo_uptime_ms();
    int n;
    zc_init();
    {
        static unsigned last_call;
        if (last_call) {
            zp_acc[ZP_CYCLE] += now - last_call;
        }
        last_call = now;
    }
    zc_draw_total++;
    if (zc_fixed > 0) {
        zc_have_last = 0;
        zc_logic_total += (unsigned)zc_fixed;
        return zc_fixed;
    }
    if (!zc_have_last) {
        zc_have_last = 1;
        zc_last_ms = now;
        zc_owed_us = 0;
        zc_logic_total++;
        return 1;
    }
    zc_owed_us += (int)(now - zc_last_ms) * 1000;
    zc_last_ms = now;
    n = zc_owed_us / 16667;
    zc_owed_us -= n * 16667;
    if (n < 1) {
        n = 1;
        zc_owed_us -= 16667;
        if (zc_owed_us < -33334) {
            zc_owed_us = -33334;
        }
    }
    if (n > zc_max) {
        n = zc_max;
        zc_owed_us = 0; /* lag beyond the cap is dropped (the game slows down instead of spiralling) */
    }
    zc_logic_total += (unsigned)n;
    return n;
}

