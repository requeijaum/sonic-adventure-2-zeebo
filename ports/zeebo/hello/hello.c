/* hello.c: the SA2 port's Z1 bring-up applet. It runs the selftests of ported code, then 600 frames
 * on a timer, logs the uptime they took and closes. Lifecycle as the SDK's conftest sample and the
 * SA1 port's app.c: AEEClsCreateInstance -> AEEApplet_New -> EVT_APP_START. */
#include "AEEStdLib.h"
#include "AEEAppGen.h"
#include "sa2z.bid"
#include "gles/gl.h"
#include "zeebo_egl.h"

int selftest_prs(void);
int selftest_float(void);
int selftest_div(void);
int selftest_jump(void);
int selftest_vms(void);
int selftest_fibers(void);
int zfile_init(IShell *shell);
void zaudio_init(IShell *shell);
int zfile_selftest(void);
int sa2g_start(void) __attribute__((weak));
void sa2g_step(void) __attribute__((weak));
void zchain_run(void) __attribute__((weak));

#define FRAMES 100000
#define FRAME_MS 16

typedef struct {
    AEEApplet a;
    TZeeboEgl egl;
    int has_gl;
    GLuint tex;
    uint32 frame;
    uint32 start_ms;
} TSa2Z;

/* hooks zeebo_egl.c calls */
void zeebo_egl_resized(int w, int h)
{
    glViewport(0, 0, w, h);
}

/* a Gouraud triangle that turns, and a textured quad: the two things a Chunk model's vertices become */
int zmv_draw(void);
unsigned zeebo_ta_vertices(const float **pos, const unsigned char **rgba);
unsigned zeebo_ta_batch_count(void);
float zeebo_ta_batch_z(unsigned i);
void zeebo_ta_batch(unsigned i, unsigned *isp, unsigned *tsp, unsigned *tex, unsigned *list_no, unsigned *first, unsigned *count);
int zeebo_ta_decode(unsigned tex, unsigned tsp, unsigned char *out, int *w, int *h, unsigned *sum);
extern unsigned zeebo_ta_frames;

/* the textures the game's polygons name, decoded from the video memory into GL textures. The key is the texture control word and
 * the size bits of the TSP; a hash of the texels read says when the video memory changed under it */
#define TEXCACHE 192
static struct {
    unsigned key, sum;
    GLuint id;
    unsigned used, stamp, serial;
} texcache[TEXCACHE];
static unsigned char texbuf[2 * 1024 * 1024] /* high-water 1.0 MiB (512x512 RGBA); bigger textures are skipped below */;
static unsigned texclock;
extern unsigned zeebo_vram_serial; /* kmiCopyToFrameBuffer's writes into the video memory */
static unsigned drawframe; /* the draws so far: a texture checked in this one has not changed (the video memory is written by the game's step, not between draws) */

static GLuint sa2z_bound; /* the texture the batch loop has bound; an upload gives the binding back */

static GLuint sa2z_texture(unsigned tex, unsigned tsp)
{
    unsigned key = (tex & 0xFFFFFFFFu) ^ ((tsp & 0x3Fu) << 26) ^ 0x5A5A0000u * 0;
    unsigned sum;
    int w, h, i, slot = -1, oldest = 0;

    key = tex * 31u + (tsp & 0x3Fu);
    texclock++;
    for (i = 0; i < TEXCACHE; i++) {
        if (texcache[i].id && texcache[i].key == key) {
            slot = i;
            if (texcache[i].stamp == drawframe) {
                texcache[i].used = texclock;
                return texcache[i].id;
            }
            /* a texture that is not palettized reads only the video memory, which changes through kmiCopyToFrameBuffer alone: with no
             * such write since the last check (and a recheck every 120 draws anyway) it has not changed */
            if (((tex >> 27) & 7u) != 5u && ((tex >> 27) & 7u) != 6u && texcache[i].serial == zeebo_vram_serial && drawframe - texcache[i].stamp < 120u) {
                texcache[i].used = texclock;
                return texcache[i].id;
            }
            break;
        }
        if (texcache[i].used < texcache[oldest].used) {
            oldest = i;
        }
    }
    if (!zeebo_ta_decode(tex, tsp, 0, &w, &h, &sum)) {
        return 0;
    }
    if (slot >= 0 && texcache[slot].sum == sum) {
        texcache[slot].used = texclock;
        texcache[slot].stamp = drawframe;
        texcache[slot].serial = zeebo_vram_serial;
        return texcache[slot].id;
    }
    if ((unsigned)w * (unsigned)h * 4u > sizeof(texbuf)) {
        return 0; /* does not fit texbuf: draw untextured rather than overflow */
    }
    zeebo_ta_decode(tex, tsp, texbuf, &w, &h, &sum);
    if (slot < 0) {
        slot = oldest;
        if (!texcache[slot].id) {
            glGenTextures(1, &texcache[slot].id);
        }
    }
    glBindTexture(GL_TEXTURE_2D, texcache[slot].id);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, texbuf);
    texcache[slot].key = key;
    texcache[slot].sum = sum;
    texcache[slot].used = texclock;
    texcache[slot].stamp = drawframe;
    texcache[slot].serial = zeebo_vram_serial;
    glBindTexture(GL_TEXTURE_2D, sa2z_bound);
    return texcache[slot].id;
}

static GLenum sa2z_blend(unsigned v, int dst)
{
    switch (v & 7) {
    case 0:
        return GL_ZERO;
    case 1:
        return GL_ONE;
    case 2:
        return dst ? GL_SRC_COLOR : GL_DST_COLOR;
    case 3:
        return dst ? GL_ONE_MINUS_SRC_COLOR : GL_ONE_MINUS_DST_COLOR;
    case 4:
        return GL_SRC_ALPHA;
    case 5:
        return GL_ONE_MINUS_SRC_ALPHA;
    case 6:
        return GL_DST_ALPHA;
    default:
        return GL_ONE_MINUS_DST_ALPHA;
    }
}

/* what the game drew: the batches zeebo_ta_submit read from the TA's lists, in screen coordinates (640x480, y down) */
static int sa2z_draw_game(void)
{
    const float *pos;
    const unsigned char *rgba;
    unsigned n = zeebo_ta_vertices(&pos, &rgba);
    unsigned nb = zeebo_ta_batch_count(), k;

    drawframe++;

    if (zmv_draw()) { /* a movie shows (platform/zmovie_plat.c): its picture is the whole frame */
        return 1;
    }
    if (zeebo_ta_frames == 0) {
        return 0;
    }
    glClearColor(0.0f, 0.0f, 0.0f, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT);
    glMatrixMode(GL_PROJECTION);
    glLoadIdentity();
    glOrthof(0.0f, 640.0f, 480.0f, 0.0f, -1.0f, 1.0f);
    glMatrixMode(GL_MODELVIEW);
    glLoadIdentity();
    glClearDepthf(1.0f);
    glClear(GL_DEPTH_BUFFER_BIT);
    glEnable(GL_DEPTH_TEST);
    glDisable(GL_CULL_FACE);
    glEnableClientState(GL_VERTEX_ARRAY);
    glEnableClientState(GL_COLOR_ARRAY);
#ifdef SA2Z_SHEET
    /* debugging aid: every distinct texture of the frame, in a grid of 80x60 cells */
    if (zeebo_ta_frames > 3160) {
        unsigned cell = 0;

        glDisable(GL_BLEND);
        glDisable(GL_DEPTH_TEST);
        glDisableClientState(GL_COLOR_ARRAY);
        glColor4f(1, 1, 1, 1);
        glEnable(GL_TEXTURE_2D);
        glTexEnvx(GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, GL_REPLACE);
        glEnableClientState(GL_TEXTURE_COORD_ARRAY);
        for (k = 0; k < nb && cell < 64; k++) {
            unsigned isp, tsp, tex, list_no, first, count, j;
            int seen = 0;

            zeebo_ta_batch(k, &isp, &tsp, &tex, &list_no, &first, &count);
            for (j = 0; j < k && !seen; j++) {
                unsigned i2, t2, x2, l2, f2, c2;

                zeebo_ta_batch(j, &i2, &t2, &x2, &l2, &f2, &c2);
                seen = (x2 == tex);
            }
            if (tex && !seen) {
                GLfloat x0 = (GLfloat)((cell % 8) * 80), y0 = (GLfloat)((cell / 8) * 60);
                GLfloat q[20];
                static const GLfloat tc[8] = {0, 0, 1, 0, 0, 1, 1, 1};
                int e;

                for (e = 0; e < 4; e++) {
                    q[e * 5] = x0 + ((e & 1) ? 78.0f : 0.0f);
                    q[e * 5 + 1] = y0 + ((e & 2) ? 58.0f : 0.0f);
                    q[e * 5 + 2] = 0.0f;
                    q[e * 5 + 3] = tc[e * 2];
                    q[e * 5 + 4] = tc[e * 2 + 1];
                }
                glBindTexture(GL_TEXTURE_2D, sa2z_texture(tex, tsp));
                glVertexPointer(3, GL_FLOAT, 5 * sizeof(float), q);
                glTexCoordPointer(2, GL_FLOAT, 5 * sizeof(float), q + 3);
                glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
                cell++;
            }
        }
        return 1;
    }
#endif
#ifdef SA2Z_DEBUG_TEX
    /* debugging aid: the texture word SA2Z_DEBUG_TEX, when a batch uses it, over the whole screen */
    for (k = 0; k < nb && zeebo_ta_frames > 2200; k++) {
        unsigned isp, tsp, tex, list_no, first, count;

        zeebo_ta_batch(k, &isp, &tsp, &tex, &list_no, &first, &count);
        if (tex == (unsigned)SA2Z_DEBUG_TEX) {
            static const GLfloat q[] = {0, 0, 0, 0, 0, 640, 0, 0, 1, 0, 0, 480, 0, 0, 1, 640, 480, 0, 1, 1};
            GLuint id = sa2z_texture(tex, tsp);

            glDisable(GL_BLEND);
            glDisableClientState(GL_COLOR_ARRAY);
            glColor4f(1, 1, 1, 1);
            glEnable(GL_TEXTURE_2D);
            glBindTexture(GL_TEXTURE_2D, id);
            glTexEnvx(GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, GL_REPLACE);
            glEnableClientState(GL_TEXTURE_COORD_ARRAY);
            glVertexPointer(3, GL_FLOAT, 5 * sizeof(float), q);
            glTexCoordPointer(2, GL_FLOAT, 5 * sizeof(float), q + 3);
            glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
            return 1;
        }
    }
#endif
    glVertexPointer(3, GL_FLOAT, 5 * sizeof(float), pos);
    glColorPointer(4, GL_UNSIGNED_BYTE, 0, rgba);
    glTexCoordPointer(2, GL_FLOAT, 5 * sizeof(float), pos + 3);
    /* the order: opaque and punch-through batches as submitted, then the translucent ones far to near (the TA sorts them), ties in
     * submission order */
    static unsigned short order[4096];
    unsigned m = 0, oi, oj;

    for (k = 0; k < nb && m < 4096; k++) {
        unsigned isp0, tsp0, tex0, list0, first0, count0;

        zeebo_ta_batch(k, &isp0, &tsp0, &tex0, &list0, &first0, &count0);
        if (list0 == 0 || list0 == 4) {
            order[m++] = (unsigned short)k;
        }
    }
    for (k = 0; k < nb && m < 4096; k++) {
        unsigned isp0, tsp0, tex0, list0, first0, count0;

        zeebo_ta_batch(k, &isp0, &tsp0, &tex0, &list0, &first0, &count0);
        if (list0 != 0 && list0 != 4) {
            oi = m++;
            while (oi > 0 && zeebo_ta_batch_z(order[oi - 1]) > zeebo_ta_batch_z((unsigned)k) && order[oi - 1] >= 0) {
                unsigned a0, b0, c0, d0, e0, f0;

                zeebo_ta_batch(order[oi - 1], &a0, &b0, &c0, &d0, &e0, &f0);
                if (d0 == 0 || d0 == 4) {
                    break;
                }
                order[oi] = order[oi - 1];
                oi--;
            }
            order[oi] = (unsigned short)k;
        }
    }
    (void)oj;
    {
        /* GL state is set only when it changes (the batches are many and most share the previous one's state), and adjacent batches
         * whose state is equal and whose vertices are contiguous go out as one draw. Texture parameters live in the texture object,
         * so they are remembered per texture id. */
        static unsigned short tpar[4096]; /* by texture id: 1 | filter << 1 | wrapS << 2 | wrapT << 3; 0 unknown */
        int c_tex = -1, c_env = -1, c_depthfn = -1, c_mask = -1, c_blend = -1;
        GLuint c_bound = 0;

        sa2z_bound = 0;
        GLenum c_src = 0, c_dst = 0;
        unsigned pfirst = 0, pcount = 0;
        int flush_tex_on = -1;

        (void)flush_tex_on;
        for (oi = 0; oi <= m; oi++) {
            unsigned isp, tsp, tex, list_no, first, count;
            GLuint id = 0;
            int want_tex, env = 0, depthfn, mask, blend;
            GLenum src = 0, dst = 0;
            unsigned par = 0;

            if (oi < m) {
                k = order[oi];
                zeebo_ta_batch(k, &isp, &tsp, &tex, &list_no, &first, &count);
                if (count == 0 || first + count > n) {
                    continue;
                }
                if (tex) {
                    id = sa2z_texture(tex, tsp);
                }
                want_tex = id != 0;
                depthfn = (int)((isp >> 29) & 7);
                mask = (isp & (1u << 26)) ? 0 : 1;
                blend = list_no != 0;
                if (want_tex) {
                    env = (((tsp >> 6) & 3) & 1) ? 1 : 0;
                    par = 1u | (((tsp >> 13) & 3) ? 2u : 0u) | (((tsp >> 15) & 1) ? 4u : 0u) | (((tsp >> 16) & 1) ? 8u : 0u);
                }
                if (blend) {
                    src = sa2z_blend(tsp >> 29, 0);
                    dst = sa2z_blend(tsp >> 26, 1);
                }
                /* same state as the pending draw and the next vertices? then extend it */
                if (pcount && first == pfirst + pcount && want_tex == (c_tex == 1) && (int)id == (int)c_bound * want_tex &&
                    (!want_tex || env == c_env) && depthfn == c_depthfn && mask == c_mask && blend == c_blend &&
                    (!blend || (src == c_src && dst == c_dst)) &&
                    (!want_tex || (id < 4096 && tpar[id] == par))) {
                    pcount += count;
                    continue;
                }
            }
            if (pcount) {
                glDrawArrays(GL_TRIANGLES, (GLint)pfirst, (GLsizei)pcount);
                pcount = 0;
            }
            if (oi == m) {
                break;
            }
            if (want_tex) {
                if (c_tex != 1) {
                    glEnable(GL_TEXTURE_2D);
                    glEnableClientState(GL_TEXTURE_COORD_ARRAY);
                    c_tex = 1;
                }
                if (c_bound != id) {
                    glBindTexture(GL_TEXTURE_2D, id);
                    c_bound = id;
                    sa2z_bound = id;
                }
                if (env != c_env) {
                    glTexEnvx(GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, env ? GL_MODULATE : GL_REPLACE);
                    c_env = env;
                }
                if (id >= 4096 || tpar[id] != par) {
                    glTexParameterx(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, (par & 2) ? GL_LINEAR : GL_NEAREST);
                    glTexParameterx(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, (par & 2) ? GL_LINEAR : GL_NEAREST);
                    glTexParameterx(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, (par & 4) ? GL_CLAMP_TO_EDGE : GL_REPEAT);
                    glTexParameterx(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, (par & 8) ? GL_CLAMP_TO_EDGE : GL_REPEAT);
                    if (id < 4096) {
                        tpar[id] = (unsigned short)par;
                    }
                }
            } else if (c_tex != 0) {
                glDisable(GL_TEXTURE_2D);
                glDisableClientState(GL_TEXTURE_COORD_ARRAY);
                c_tex = 0;
            }
            if (depthfn != c_depthfn) {
                static const GLenum cmp[8] = {GL_NEVER, GL_GREATER, GL_EQUAL, GL_GEQUAL, GL_LESS, GL_NOTEQUAL, GL_LEQUAL, GL_ALWAYS};

                glDepthFunc(cmp[depthfn]);
                c_depthfn = depthfn;
            }
            if (mask != c_mask) {
                glDepthMask(mask ? GL_TRUE : GL_FALSE);
                c_mask = mask;
            }
            if (!blend) {
                if (c_blend != 0) {
                    glDisable(GL_BLEND);
                    c_blend = 0;
                }
            } else {
                if (c_blend != 1) {
                    glEnable(GL_BLEND);
                    c_blend = 1;
                    c_src = c_dst = 0;
                }
                if (src != c_src || dst != c_dst) {
                    glBlendFunc(src, dst);
                    c_src = src;
                    c_dst = dst;
                }
            }
            pfirst = first;
            pcount = count;
        }
    }
    glDisableClientState(GL_TEXTURE_COORD_ARRAY);
    glDisableClientState(GL_COLOR_ARRAY);
    return 1;
}

static void sa2z_draw(TSa2Z *me)
{
    if (sa2z_draw_game()) {
        return;
    }
    static const GLfloat tri[] = {-0.5f, -0.4f, 0.5f, -0.4f, 0.0f, 0.5f};
    static const GLubyte col[] = {255, 0, 0, 255, 0, 255, 0, 255, 0, 0, 255, 255};
    static const GLfloat quad[] = {-1.0f, -1.0f, -0.6f, -1.0f, -1.0f, -0.6f, -0.6f, -0.6f};
    static const GLfloat uv[] = {0, 0, 1, 0, 0, 1, 1, 1};

    glClearColor(0.1f, 0.1f, 0.3f, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT);
    glMatrixMode(GL_PROJECTION);
    glLoadIdentity();
    glMatrixMode(GL_MODELVIEW);
    glLoadIdentity();
    glRotatef((GLfloat)(me->frame * 3), 0.0f, 0.0f, 1.0f);
    glEnableClientState(GL_VERTEX_ARRAY);
    glEnableClientState(GL_COLOR_ARRAY);
    glDisable(GL_TEXTURE_2D);
    glVertexPointer(2, GL_FLOAT, 0, tri);
    glColorPointer(4, GL_UNSIGNED_BYTE, 0, col);
    glDrawArrays(GL_TRIANGLES, 0, 3);
    glDisableClientState(GL_COLOR_ARRAY);
    glLoadIdentity();
    glColor4f(1.0f, 1.0f, 1.0f, 1.0f);
    glEnable(GL_TEXTURE_2D);
    glBindTexture(GL_TEXTURE_2D, me->tex);
    glEnableClientState(GL_TEXTURE_COORD_ARRAY);
    glVertexPointer(2, GL_FLOAT, 0, quad);
    glTexCoordPointer(2, GL_FLOAT, 0, uv);
    glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
    glDisableClientState(GL_TEXTURE_COORD_ARRAY);
}

static void sa2z_make_texture(TSa2Z *me)
{
    GLubyte px[8 * 8 * 4];
    int i;

    for (i = 0; i < 64; i++) {
        GLubyte on = (GLubyte)((((i & 7) ^ (i >> 3)) & 1) ? 255 : 40);

        px[i * 4] = on;
        px[i * 4 + 1] = on;
        px[i * 4 + 2] = 0;
        px[i * 4 + 3] = 255;
    }
    glGenTextures(1, &me->tex);
    glBindTexture(GL_TEXTURE_2D, me->tex);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, 8, 8, 0, GL_RGBA, GL_UNSIGNED_BYTE, px);
    glTexParameterx(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameterx(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
}

static void sa2z_hid_poll(void);

static unsigned tk_chain, tk_step, tk_draw, tk_swap, tk_all, tk_last, tk_gap;

static void sa2z_tick(void *cx)
{
    TSa2Z *me = (TSa2Z *)cx;
    unsigned t0 = GETUPTIMEMS(), t1, t2, t3, t4;

    if (tk_last) {
        tk_gap += t0 - tk_last; /* from the end of the last tick to the start of this: idle time (timer wait) */
    }
    me->frame++;
    sa2z_hid_poll();
    if (zchain_run) {
        zchain_run(); /* the vertical blank's handlers */
    }
    t1 = GETUPTIMEMS();
    if (sa2g_step) {
        sa2g_step();
    }
    t2 = GETUPTIMEMS();
    if (me->has_gl) {
        sa2z_draw(me);
        t3 = GETUPTIMEMS();
        zeebo_egl_swap(&me->egl);
    } else {
        t3 = t2;
    }
    t4 = GETUPTIMEMS();
    tk_chain += t1 - t0;
    tk_step += t2 - t1;
    tk_draw += t3 - t2;
    tk_swap += t4 - t3;
    tk_all += t4 - t0;
    tk_last = t4;
    if ((me->frame % 120) == 0) {
        DBGPRINTF("SA2G tick %d: chain %d step %d draw %d swap %d busy %d idle-gap %d (ms, cumulative)", (int)me->frame, (int)tk_chain,
                  (int)tk_step, (int)tk_draw, (int)tk_swap, (int)tk_all, (int)tk_gap);
    }
    if (me->frame >= FRAMES) {
        uint32 ms = GETUPTIMEMS() - me->start_ms;

        DBGPRINTF("SA2Z frames=%d ms=%d", (int)me->frame, (int)ms);
        DBGPRINTF("SA2Z done");
        ISHELL_CloseApplet(me->a.m_pIShell, FALSE);
        return;
    }
    {
        /* the next tick is due FRAME_MS after this one began, not FRAME_MS after it ended: a slow frame (game + draw + swap > 16 ms)
         * used to be followed by another 16 ms of idle wait (measured: 16 of the 60 ms of a City Escape frame) */
        unsigned spent = GETUPTIMEMS() - t0;
        int wait = spent >= FRAME_MS ? 1 : (int)(FRAME_MS - spent);

        ISHELL_SetTimer(me->a.m_pIShell, wait, sa2z_tick, me);
    }
}


/* ---- the Z-Pad through IHID: every button and both sticks (EVT_KEY only gives the d-pad and a few keys). One controller. The UID
 * numbering is the Z-Pad's, not the header's: the printed 1 (the lower one) arrives as the UID the header calls Button_2
 * (measured in zeebx and by the SA1 port). Buttons go to the Shinobi bits at once (PDD_DGT_*); the triggers are TL and TR */
#include "AEEHID.bid"
#include "AEEIHID.h"
#include "AEEIHIDDevice.h"
#include "AEEHIDDevice_Joystick.h"

void zpad_hid(unsigned bits, int lx, int ly, int rx, int ry);

static IHID *sa2z_hid;
static IHIDDevice *sa2z_dev;
static unsigned sa2z_hid_bits;
static int sa2z_axis_field[4] = {-1, -1, -1, -1};
static int sa2z_axis_min[6], sa2z_axis_max[6];
static int sa2z_hid_retry;

static int sa2z_field(const AEEHIDPositionInfo *p, int i)
{
    switch (i) {
    case 0:
        return p->nX;
    case 1:
        return p->nY;
    case 2:
        return p->nZ;
    case 3:
        return p->nRx;
    case 4:
        return p->nRy;
    default:
        return p->nRz;
    }
}

static unsigned sa2z_uid_bits(int uid)
{
    switch ((unsigned)uid) {
    case AEEUID_HIDJoystick_DPad_Up:
        return 1u << 4;
    case AEEUID_HIDJoystick_DPad_Down:
        return 1u << 5;
    case AEEUID_HIDJoystick_DPad_Left:
        return 1u << 6;
    case AEEUID_HIDJoystick_DPad_Right:
        return 1u << 7;
    case AEEUID_HIDJoystick_Start:
    case AEEUID_HIDJoystick_Back:
        return 1u << 3;
    case AEEUID_HIDJoystick_Button_2:
        return 1u << 2; /* A */
    case AEEUID_HIDJoystick_Button_1:
        return 1u << 10; /* X */
    case AEEUID_HIDJoystick_Button_3:
        return 1u << 9; /* Y */
    case AEEUID_HIDJoystick_Button_4:
        return 1u << 1; /* B */
    case AEEUID_HIDJoystick_Left_Shoulder_Upper:
        return 1u << 17; /* L */
    case AEEUID_HIDJoystick_Right_Shoulder_Upper:
        return 1u << 16; /* R */
    default:
        return 0;
    }
}

static void sa2z_hid_open_device(void)
{
    int h[4], n = 0, f, i;
    AEEHIDPositionInfo ax, lo, hi;
    static const int want[4] = {AEEUID_HIDJoystick_LeftThumb_X, AEEUID_HIDJoystick_LeftThumb_Y, AEEUID_HIDJoystick_RightThumb_X,
                                AEEUID_HIDJoystick_RightThumb_Y};

    if (!sa2z_hid || IHID_GetConnectedDevices(sa2z_hid, AEEUID_HID_Joystick_Device, h, 4, &n) != SUCCESS || n < 1) {
        DBGPRINTF("SA2Z hid: no joystick (hid=%d n=%d)", sa2z_hid != 0, n);
        return;
    }
    DBGPRINTF("SA2Z hid: %d joystick(s)", n);
    if (IHID_CreateDevice(sa2z_hid, h[0], &sa2z_dev) != SUCCESS || !sa2z_dev) {
        sa2z_dev = 0;
        return;
    }
    MEMSET(&ax, 0, sizeof(ax));
    MEMSET(&lo, 0, sizeof(lo));
    MEMSET(&hi, 0, sizeof(hi));
    IHIDDevice_GetAxesInfo(sa2z_dev, &ax);
    IHIDDevice_GetMinPositionInfo(sa2z_dev, &lo);
    IHIDDevice_GetMaxPositionInfo(sa2z_dev, &hi);
    for (i = 0; i < 4; i++) {
        sa2z_axis_field[i] = -1;
    }
    for (f = 0; f < 6; f++) {
        sa2z_axis_min[f] = sa2z_field(&lo, f);
        sa2z_axis_max[f] = sa2z_field(&hi, f);
        for (i = 0; i < 4; i++) {
            if (sa2z_field(&ax, f) == want[i]) {
                sa2z_axis_field[i] = f;
            }
        }
    }
    sa2z_hid_bits = 0;
}

static void sa2z_hid_open(IShell *shell)
{
    if (ISHELL_CreateInstance(shell, AEECLSID_HID, (void **)&sa2z_hid) != SUCCESS) {
        sa2z_hid = 0;
        return;
    }
    sa2z_hid_open_device();
}

static void sa2z_hid_close(void)
{
    if (sa2z_dev) {
        IHIDDevice_Release(sa2z_dev);
        sa2z_dev = 0;
    }
    if (sa2z_hid) {
        IHID_Release(sa2z_hid);
        sa2z_hid = 0;
    }
}

static int sa2z_axis(int i, const AEEHIDPositionInfo *p)
{
    int f = sa2z_axis_field[i], span, v;

    if (f < 0) {
        return 0;
    }
    span = sa2z_axis_max[f] - sa2z_axis_min[f];
    if (span <= 0) {
        return 0;
    }
    v = (int)(((long long)(sa2z_field(p, f) - sa2z_axis_min[f]) * 255) / span) - 128;
    return v < -128 ? -128 : (v > 127 ? 127 : v);
}

/* once a frame, before the game's slice */
static void sa2z_hid_poll(void)
{
    AEEHIDButtonInfo b;
    AEEHIDPositionInfo p;
    uint32 ts = 0;
    boolean lost = FALSE;
    int events;

    if (!sa2z_dev) {
        if (sa2z_hid && --sa2z_hid_retry <= 0) {
            sa2z_hid_retry = 60;
            sa2z_hid_open_device();
        }
        if (!sa2z_dev) {
            return;
        }
    }
    for (events = 0; events < 64 && IHIDDevice_GetNextButtonEvent(sa2z_dev, &b, &ts, &lost) == SUCCESS; events++) {
        unsigned bit = sa2z_uid_bits(b.nButtonUID);


        if (b.nState) {
            sa2z_hid_bits |= bit;
        } else {
            sa2z_hid_bits &= ~bit;
        }
    }
    MEMSET(&p, 0, sizeof(p));
    if (IHIDDevice_GetPositionState(sa2z_dev, &p) == SUCCESS) {
        zpad_hid(sa2z_hid_bits, sa2z_axis(0, &p), sa2z_axis(1, &p), sa2z_axis(2, &p), sa2z_axis(3, &p));
    } else {
        zpad_hid(sa2z_hid_bits, 0, 0, 0, 0);
    }
}

void zpad_key(int down, unsigned bits);

/* the Zeebo's keys as Shinobi button bits (PDD_DGT_*): the d-pad, 1 as A (the Z-Pad and zeebx send it as AVK_CONFIRM, 0xe064), Home
 * (AVK_CLR) as B, the soft keys as Start and X, Send as Y */
static unsigned sa2z_key_bits(uint16 key)
{
    switch (key) {
    case AVK_UP:
        return 1u << 4;
    case AVK_DOWN:
        return 1u << 5;
    case AVK_LEFT:
        return 1u << 6;
    case AVK_RIGHT:
        return 1u << 7;
    case AVK_SELECT:
    case 0xe064:
        return 1u << 2;
    case AVK_CLR:
        return 1u << 1;
    case AVK_SOFT1:
        return 1u << 3;
    case AVK_SOFT2:
        return 1u << 10;
    case AVK_SEND:
        return 1u << 9;
    default:
        return 0;
    }
}

static boolean sa2z_event(IApplet *pi, AEEEvent ev, uint16 w, uint32 dw)
{
    TSa2Z *me = (TSa2Z *)pi;

    (void)w;
    (void)dw;
    switch (ev) {
    case EVT_KEY:
        zpad_key(1, sa2z_key_bits(w));
        return TRUE;
    case EVT_KEY_RELEASE:
        zpad_key(0, sa2z_key_bits(w));
        return TRUE;
    case EVT_APP_START:
        DBGPRINTF("SA2Z start");
        DBGPRINTF("SA2Z selftest prs=%d float=%d div=%d jump=%d vms=%d fibers=%d", selftest_prs(), selftest_float(), selftest_div(),
                  selftest_jump(), selftest_vms(), selftest_fibers());
        sa2z_hid_open(me->a.m_pIShell);
        me->has_gl = zeebo_egl_iniciar(&me->egl, me->a.m_pIShell, me->a.m_pIDisplay);
        DBGPRINTF("SA2Z gl=%d size=%dx%d", me->has_gl, me->egl.largura, me->egl.altura);
        if (me->has_gl) {
            sa2z_make_texture(me);
        }
        DBGPRINTF("SA2Z zfile init=%d selftest=%d", zfile_init(me->a.m_pIShell), zfile_selftest());
        zaudio_init(me->a.m_pIShell);
        if (sa2g_start) {
            DBGPRINTF("SA2Z game start=%d", sa2g_start());
        }
        me->frame = 0;
        me->start_ms = GETUPTIMEMS();
        ISHELL_SetTimer(me->a.m_pIShell, FRAME_MS, sa2z_tick, me);
        return TRUE;
    case EVT_APP_STOP:
        ISHELL_CancelTimer(me->a.m_pIShell, sa2z_tick, me);
        return TRUE;
    case EVT_APP_NO_SLEEP:
        return TRUE;
    default:
        return FALSE;
    }
}

int AEEClsCreateInstance(AEECLSID id, IShell *sh, IModule *mod, void **obj)
{
    *obj = NULL;
    if (id == AEECLSID_SA2Z &&
        AEEApplet_New(sizeof(TSa2Z), id, sh, mod, (IApplet **)obj, (AEEHANDLER)sa2z_event, NULL) == TRUE) {
        return AEE_SUCCESS;
    }
    return EFAILED;
}
