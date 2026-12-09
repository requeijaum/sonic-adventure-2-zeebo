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
unsigned zeebo_ta_vertices(const float **pos, const unsigned char **rgba);
unsigned zeebo_ta_batch_count(void);
void zeebo_ta_batch(unsigned i, unsigned *isp, unsigned *tsp, unsigned *tex, unsigned *list_no, unsigned *first, unsigned *count);
int zeebo_ta_decode(unsigned tex, unsigned tsp, unsigned char *out, int *w, int *h, unsigned *sum);
extern unsigned zeebo_ta_frames;

/* the textures the game's polygons name, decoded from the video memory into GL textures. The key is the texture control word and
 * the size bits of the TSP; a hash of the texels read says when the video memory changed under it */
#define TEXCACHE 192
static struct {
    unsigned key, sum;
    GLuint id;
    unsigned used;
} texcache[TEXCACHE];
static unsigned char texbuf[1024 * 1024 * 4];
static unsigned texclock;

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
        return texcache[slot].id;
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
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_CULL_FACE);
    glEnableClientState(GL_VERTEX_ARRAY);
    glEnableClientState(GL_COLOR_ARRAY);
    glVertexPointer(2, GL_FLOAT, 4 * sizeof(float), pos);
    glColorPointer(4, GL_UNSIGNED_BYTE, 0, rgba);
    glTexCoordPointer(2, GL_FLOAT, 4 * sizeof(float), pos + 2);
    for (k = 0; k < nb; k++) {
        unsigned isp, tsp, tex, list_no, first, count;
        GLuint id = 0;

        zeebo_ta_batch(k, &isp, &tsp, &tex, &list_no, &first, &count);
        if (count == 0 || first + count > n) {
            continue;
        }
        if (tex) {
            id = sa2z_texture(tex, tsp);
        }
        if (id) {
            glEnable(GL_TEXTURE_2D);
            glBindTexture(GL_TEXTURE_2D, id);
            glEnableClientState(GL_TEXTURE_COORD_ARRAY);
            glTexEnvx(GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, (((tsp >> 6) & 3) & 1) ? GL_MODULATE : GL_REPLACE);
            glTexParameterx(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, ((tsp >> 13) & 3) ? GL_LINEAR : GL_NEAREST);
            glTexParameterx(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, ((tsp >> 13) & 3) ? GL_LINEAR : GL_NEAREST);
            glTexParameterx(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, ((tsp >> 15) & 1) ? GL_CLAMP_TO_EDGE : GL_REPEAT);
            glTexParameterx(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, ((tsp >> 16) & 1) ? GL_CLAMP_TO_EDGE : GL_REPEAT);
        } else {
            glDisable(GL_TEXTURE_2D);
            glDisableClientState(GL_TEXTURE_COORD_ARRAY);
        }
        if (list_no == 0) {
            glDisable(GL_BLEND);
        } else {
            glEnable(GL_BLEND);
            glBlendFunc(sa2z_blend(tsp >> 29, 0), sa2z_blend(tsp >> 26, 1));
        }
        glDrawArrays(GL_TRIANGLES, (GLint)first, (GLsizei)count);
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

static void sa2z_tick(void *cx)
{
    TSa2Z *me = (TSa2Z *)cx;

    me->frame++;
    if (zchain_run) {
        zchain_run(); /* the vertical blank's handlers */
    }
    if (sa2g_step) {
        sa2g_step();
    }
    if (me->has_gl) {
        sa2z_draw(me);
        zeebo_egl_swap(&me->egl);
    }
    if (me->frame >= FRAMES) {
        uint32 ms = GETUPTIMEMS() - me->start_ms;

        DBGPRINTF("SA2Z frames=%d ms=%d", (int)me->frame, (int)ms);
        DBGPRINTF("SA2Z done");
        ISHELL_CloseApplet(me->a.m_pIShell, FALSE);
        return;
    }
    ISHELL_SetTimer(me->a.m_pIShell, FRAME_MS, sa2z_tick, me);
}

static boolean sa2z_event(IApplet *pi, AEEEvent ev, uint16 w, uint32 dw)
{
    TSa2Z *me = (TSa2Z *)pi;

    (void)w;
    (void)dw;
    switch (ev) {
    case EVT_APP_START:
        DBGPRINTF("SA2Z start");
        DBGPRINTF("SA2Z selftest prs=%d float=%d div=%d jump=%d vms=%d fibers=%d", selftest_prs(), selftest_float(), selftest_div(),
                  selftest_jump(), selftest_vms(), selftest_fibers());
        me->has_gl = zeebo_egl_iniciar(&me->egl, me->a.m_pIShell, me->a.m_pIDisplay);
        DBGPRINTF("SA2Z gl=%d size=%dx%d", me->has_gl, me->egl.largura, me->egl.altura);
        if (me->has_gl) {
            sa2z_make_texture(me);
        }
        DBGPRINTF("SA2Z zfile init=%d selftest=%d", zfile_init(me->a.m_pIShell), zfile_selftest());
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
