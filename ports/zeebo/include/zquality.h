/* ZEEBO quality policy: what the 528 MHz soft-float ARM11 cannot afford to draw. Every knob is a data
 * variable (zquality.c) at its shipping value; ablation builds change the defaults there. */
#ifndef ZQUALITY_H
#define ZQUALITY_H
#include <ninja.h>

/* categories of a Chunk model draw: who asked for it */
enum { ZQ_OBJ, ZQ_PLAYER, ZQ_LAND, ZQ_LANDD, ZQ_NCAT };
extern int zq_cat;
extern unsigned zq_abl;        /* ablation mask: bit n set = draw of category n skipped (bit 8+level = task draws of that level) */
extern unsigned zq_abl2;       /* 1 = skip TA submit, 2 = skip direct-draw land */
extern int zq_task_cat_set;    /* nonzero: the task draw sets zq_cat itself */
extern int zq_vtx_frame;       /* chunk vertices drawn this frame (budget accounting) */
extern Float zq_far[ZQ_NCAT];  /* far limit (view depth) per category, 0 = off */
extern Float zq_min_px[ZQ_NCAT]; /* smallest on-screen radius (pixels) drawn, 0 = off */
extern int zq_budget;          /* vertices per frame; 0 = off */
extern Float zq_budget_floor;  /* far limit never falls below this fraction when the budget is used up */
extern const char *zq_skipname; /* ablation only: skip the draw of tasks of this name (NULL = none) */
int zq_name_eq(const char *a, const char *b);
int zq_skip_sphere(int cat, Float cx, Float cy, Float cz, Float r);
/* nonzero: skip this model (call with the model's matrix current) */
int zq_skip_model(const NJS_CNK_MODEL *model);
void zq_frame_begin(void);
extern int zc_enable, zc_fixed, zc_max;
extern unsigned zc_logic_total, zc_draw_total;
void zc_init(void);
/* logic-step phases: ZP_PAD, ZP_TASK0..5, ZP_COLL (+ ZP_C_* parts), ZP_MESH, ZP_CLOCK. zp_acc = virtual ms spent (bench), zc_abl bit = skip */
enum { ZP_PAD, ZP_TASK0, ZP_TASK1, ZP_TASK2, ZP_TASK3, ZP_TASK4, ZP_TASK5, ZP_COLL, ZP_MESH, ZP_CLOCK,
       ZP_C_PLAYERS, ZP_C_ATTACKS, ZP_C_UNK9, ZP_C_ENEMIES, ZP_C_OBJECTS, ZP_C_MUTUAL, ZP_LOOP, ZP_FADE, ZP_CYCLE, ZP_GAP, ZP_WAITSTEP, ZP_PRESENT,
       ZP_DRAW0, ZP_DRAW1, ZP_DRAW2, ZP_DRAW3, ZP_DRAW4, ZP_DRAW5, ZP_DRAWALL, ZP_HUD, ZP_VSYNC, ZP_SUBMIT, ZP_VERTS, ZP_BATCHES, ZP_NSUB, ZP_LLIST, ZP_LENT, ZP_LMOT, ZP_LDIR, ZP_LCNK, ZP_N };
extern unsigned zc_abl, zp_acc[ZP_N];
extern unsigned zeebo_uptime_ms(void);
#define ZP_ON(i) (!(zc_abl & (1u << (i))))
#define ZP_RUN(i, stmt) do { if (ZP_ON(i)) { unsigned zp_t = zeebo_uptime_ms(); stmt; zp_acc[i] += zeebo_uptime_ms() - zp_t; } } while (0)
int zc_steps(void); /* logic steps to run before the next drawn frame */
#endif
