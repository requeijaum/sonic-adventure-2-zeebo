/* Dynamic instruction counts of the Simple kernels on an ARM1136J-S, under qemu-system-arm (see armdyn.sh). Bare metal: no libc,
 * libgcc's soft-float; the kernel runs once over NV vertices (or a strip of NV vertices) and the program exits through
 * semihosting. Built with -DK=<kernel suffix> -DNV=<n> [-DHEAD=<chunk head>] */
#include <nj_cnk.h>
#include <sg_xpt.h>
#include <sh4zam/shz_xmtrx.h>
#include <ninja.h>

#define CAT(a, b) a##b
#define XCAT(a, b) CAT(a, b)
#define KERNEL XCAT(njCnkSimple, K)

#ifdef TEXTURE
Uint32 *KERNEL(Sint16 *strips, NJS_CNK_SIMPLE_BUF *buf, Uint32 nbstrip, Uint32 *sq, Float ambient, Float uvscale);
#elif defined(NF)
Sint32 KERNEL(struct nj_cnk_simple_work *work, Sint32 head);
#else
Sint32 KERNEL(struct nj_cnk_simple_work *work);
#endif

Uint32 _nj_control_3d_flag_;
Int _nj_draw_polygon_, _nj_calc_polygon_;
unsigned zasm_dbg_loads, zasm_dbg_zero, zasm_dbg_ident;

static float verts[NV * 8 + 16];
static NJS_CNK_SIMPLE_BUF ebuf[NV + 4] __attribute__((aligned(32)));
static Uint32 sqbuf[(NV + 4) * 8 + 64] __attribute__((aligned(32)));
static Sint16 strips[NV * 3 + 16];

static float frnd(int *s)
{
    *s = *s * 1103515245 + 12345;
    return (float)((*s >> 16) & 0x7FF) * (1.0F / 64.0F) - 16.0F;
}

int main(void)
{
    int seed = 7, i;
    struct nj_cnk_simple_work w;
    float m[16] = {1.1F, 0.1F, 0.2F, 0, 0.1F, 0.9F, -0.1F, 0, 0.0F, 0.2F, 1.2F, 0, 1.5F, -2.5F, 50.0F, 1.0F};
    volatile int sink;

    shz_xmtrx_load_4x4((const shz_mat4x4_t *)m);
    for (i = 0; i < NV * 8; i++) {
        verts[i] = frnd(&seed) * ((i % 8) > 2 ? 0.06F : 1.0F);
    }
    w.light.x = 0.3F; w.light.y = -0.5F; w.light.z = 0.8F;
    w.inten = -0.6F; w.ambient = 0.2F; w.nbvertex = NV;
    w.vertices = verts; w.buf = ebuf; w.sq = sqbuf;
    w.dist_x = 500.0F; w.dist_y = 500.0F; w.cx = 320.0F; w.cy = 240.0F;
#ifdef TEXTURE
    for (i = 0; i < NV + 4; i++) {
        ebuf[i].x = (float)(i / 2) * 8.0F;
        ebuf[i].y = (float)(i & 1) * 8.0F;
        ebuf[i].inten = 0.5F;
    }
    strips[0] = NV;
    for (i = 0; i < NV; i++) {
        strips[1 + i * 3] = (Sint16)i;
        strips[2 + i * 3] = (Sint16)(i * 7);
        strips[3 + i * 3] = (Sint16)(i * 5);
    }
    _nj_control_3d_flag_ = MIRROR;
    sink = (int)(long)KERNEL(strips, ebuf, 1, sqbuf, AMBIENT, 1.0F / 256.0F);
    sink = _nj_draw_polygon_;
#elif defined(NF)
    for (i = 0; i < NV; i++) {
        ((Uint32 *)verts)[i * 7 + 6] = (200u << 16) | (unsigned)i;
    }
    sink = KERNEL(&w, HEAD);
#else
    sink = KERNEL(&w);
#endif
    /* semihosting exit */
    __asm__ volatile("mov r0, #0x18\n\tldr r1, =0x20026\n\tsvc 0x123456" ::: "r0", "r1");
    return sink;
}

shz_xmtrx__t *shz_xmtrx_state_(void)
{
    static shz_xmtrx__t s;
    return &s;
}
void _start(void);
__asm__(".global _start\n_start:\n\tldr sp, =0x01000000\n\tbl main\n1:\tb 1b\n");
