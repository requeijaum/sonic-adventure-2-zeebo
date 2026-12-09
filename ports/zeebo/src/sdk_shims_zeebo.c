/* Zeebo shims for SDK and engine entry points that only mean something on the Dreamcast's SH-4: the cache
 * and interrupt controls, the Kamui internal copies, the 16:9 and pacing hooks of engine/dc, the batch point
 * kernel. Each says what it stands for. Not the SDK services with a behavior to port (the GD-ROM driver, the
 * flash, fibers, Sofdec): those need their own bodies. */
#include <ninja.h>
#include <shinobi.h>
#include <kamui.h>
#include <kamui_internal.h>
#include <machine.h>
#include <string.h>

/* the SH-4's cache control: the ARM1136 under BREW keeps its caches coherent for the applet's heap, and
 * DMA buffers are the host's concern. nothing to write back or purge */
void syCacheICI_P2_(void)
{
}

void syCacheInit_P2_(SY_CACHE_FORM form)
{
    (void)form;
}

void syCacheOCBI(void *address, Uint32 size)
{
    (void)address;
    (void)size;
}

void syCacheOCBP(void *address, Uint32 size)
{
    (void)address;
    (void)size;
}

void syCacheOCWB(void *address, Uint32 size)
{
    (void)address;
    (void)size;
}

void syCachePurgeAll(void)
{
}

void ADXF_Ocbi(void *buf, Sint32 bsize)
{
    (void)buf;
    (void)bsize;
}

void kmiPurgeCache(void *address)
{
    (void)address;
}

/* the SH-4's interrupt controller and the break handler's return: the Zeebo's events come through BREW */
void syIntInit(SY_INT_MODE mode, void *stack)
{
    (void)mode;
    (void)stack;
}

void syIntBrkRteRte(void)
{
}

/* Kamui's internal copies take byte counts, 4-byte aligned */
void kmiMemCopy4(void *dst, const void *src, KMDWORD size)
{
    memcpy(dst, src, size);
}

void kmiMemCopy8(KMDWORD *dst, const KMDWORD *src, KMDWORD size)
{
    memcpy(dst, src, size);
}

/* runs the callback where the Dreamcast's would run it, in privileged mode */
void kmiExCallBackFunc(PKMCALLBACKFUNC callback, void *argument)
{
    callback(argument);
}

/* engine/dc: the frame split, the timing readout and the 16:9 draws are off. present_step draws the one picture */
void present_step(int done, void (*draw)(void))
{
    (void)done;
    if (draw != NULL) {
        draw();
    }
}

int readout_timing;

void readout_task_time(void (*call)(struct task *task), const char *name, Uint32 began, int draw)
{
    (void)call;
    (void)name;
    (void)began;
    (void)draw;
}

/* the Dreamcast's call that has the boot ROM's system data ready again (sbInitSystem opens with it): nothing to ready */
void rom_system_reload(void)
{
}

#undef njDrawSprite2D /* engine/dc/port.h maps it to the function below */
#undef njProjectScreen
void wide_draw_sprite_2d(NJS_SPRITE *sp, Int n, Float pri, Uint32 attr)
{
    njDrawSprite2D(sp, n, pri, attr);
}

void wide_project_screen(NJS_MATRIX *m, NJS_POINT3 *p3, NJS_POINT2 *p2)
{
    njProjectScreen(m, p3, p2);
}

/* the batch point kernel: out = XMTRX * (x, y, z, 1) for count points, each stored before the next is loaded
 * (engine/dc/xmtrx.c's host C model) */
void zam_xmtrx_transform_points(const float *in, uint32_t in_stride, float *out, uint32_t out_stride, uint32_t count)
{
    while (count--) {
        shz_vec4_t v = shz_xmtrx_transform_vec4(shz_vec4_init(in[0], in[1], in[2], 1.0F));

        out[0] = v.x;
        out[1] = v.y;
        out[2] = v.z;
        in = (const float *)((const char *)in + in_stride);
        out = (float *)((char *)out + out_stride);
    }
}

/* njMemCopy8/16/32: num blocks of that many bytes (ninja.h); the SH-4 moves float pairs and takes cache lines, a
 * memcpy does the same job */
void njMemCopy8(void *dst, const void *src, Sint32 num)
{
    memcpy(dst, src, (size_t)num * 8);
}

void njMemCopy16(void *dst, const void *src, Sint32 num)
{
    memcpy(dst, src, (size_t)num * 16);
}

void njMemCopy32(void *dst, const void *src, Sint32 num)
{
    memcpy(dst, src, (size_t)num * 32);
}

/* njMemCopySQ: num blocks of 32 bytes through the store queues (ninja.h). no store queues here: a copy */
void njMemCopySQ(void *dst, const void *src, Sint32 num)
{
    memcpy(dst, src, (size_t)num * 32);
}
