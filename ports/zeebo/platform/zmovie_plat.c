/* The Zeebo port's movie player, platform side: pl_mpeg (phoboslab, MIT; platform/pl_mpeg.h, with the fast-read patch of
 * the SA1 port) decodes an MPEG-1 video elementary stream (.m1v, 320x240, made offline from the disc's .sfd), converts the
 * picture to RGB565 and draws it full screen through GLES 1.x. The sound is not here: the language's MP3 plays through the
 * IMedia path (zaudio_zeebo.c, slot ZMV_SLOT) and its clock, zmedia_time_ms, is the movie's clock.
 * Built with BREW's headers (own flags: pl_mpeg's structures must not be packed as the game's -fpack-struct=4 would).
 * The game side (src/zmovie_zeebo.c, the mwPly* of the Sofdec middleware) calls the zmv_* functions below. */
#include <AEEStdLib.h>
#include "gles/gl.h"
#include "zeebo_file.h"

typedef unsigned char uint8_t_z;
void zeebo_note(const char *what, unsigned value);
int zmedia_play(int n, const char *file, const char *loopfile, int volume);
void zmedia_stop(int n);
int zmedia_stat(int n);
void zmedia_pause(int n, int on);
unsigned zmedia_time_ms(int n);

void *zplm_memmove(void *d, const void *s, size_t n)
{
    unsigned char *dd = d;
    const unsigned char *ss = s;

    if (dd == ss || n == 0) {
        return d;
    }
    if (dd < ss) {
        if ((((unsigned long)dd | (unsigned long)ss) & 3) == 0) {
            while (n >= 16) {
                unsigned int *dw = (unsigned int *)dd;
                const unsigned int *sw = (const unsigned int *)ss;
                unsigned int a0 = sw[0], a1 = sw[1], a2 = sw[2], a3 = sw[3];

                dw[0] = a0; dw[1] = a1; dw[2] = a2; dw[3] = a3;
                dd += 16; ss += 16; n -= 16;
            }
        }
        while (n--) *dd++ = *ss++;
    } else {
        dd += n;
        ss += n;
        while (n--) *--dd = *--ss;
    }
    return d;
}

void *zplm_memset(void *d, int c, size_t n)
{
    unsigned char *dd = d;
    unsigned int w = (unsigned char)c * 0x01010101u;

    while (n && ((unsigned long)dd & 3)) { *dd++ = (unsigned char)c; n--; }
    while (n >= 16) {
        unsigned int *dw = (unsigned int *)dd;

        dw[0] = w; dw[1] = w; dw[2] = w; dw[3] = w;
        dd += 16; n -= 16;
    }
    while (n--) *dd++ = (unsigned char)c;
    return d;
}

/* the allocations of the decoder, counted: after zmv_close the count is 0 */
static int zmv_alloc_bytes, zmv_alloc_blocks;
static void *zmv_malloc(size_t n)
{
    unsigned *p = (unsigned *)MALLOC(n + 8);

    if (p == NULL) {
        return NULL;
    }
    p[0] = (unsigned)n;
    zmv_alloc_bytes += (int)n;
    zmv_alloc_blocks++;
    return (void *)(p + 2);
}
static void zmv_free(void *q)
{
    unsigned *p;

    if (q == NULL) {
        return;
    }
    p = (unsigned *)q - 2;
    zmv_alloc_bytes -= (int)p[0];
    zmv_alloc_blocks--;
    FREE(p);
}
static void *zmv_realloc(void *q, size_t n)
{
    void *r = zmv_malloc(n);

    if (r != NULL && q != NULL) {
        unsigned old = ((unsigned *)q)[-2];

        zplm_memmove(r, q, old < n ? old : n);
    }
    zmv_free(q);
    return r;
}
static int abs(int v) { return v < 0 ? -v : v; }
void zmv_close(void);
#define PLM_MALLOC(sz) zmv_malloc(sz)
#define PLM_FREE(p) zmv_free(p)
#define PLM_REALLOC(p, sz) zmv_realloc(p, sz)
#define PLM_NO_STDIO
#define PL_MPEG_IMPLEMENTATION
#include "pl_mpeg.h"

#define ZMV_SLOT 4 /* the IMedia slot of the movie's sound */
#define TEX_W 512
#define TEX_H 256
#define MAX_PAUSED 4
#define LATE_SKIP_B 3 /* more late than this many frames: the B pictures are skipped */

static struct {
    void *file;
    int fsize, fpos;
    plm_buffer_t *buf;
    plm_video_t *video;
    int open, ended; /* the video's end */
    int w, h;
    double fps;
    unsigned short *pix; /* w*h RGB565 of the picture on show */
    int have_pic;
    int pic_dirty;
    GLuint tex;
    int tex_ready;
    int shown; /* decoded pictures so far */
    int skipped;
    unsigned t0; /* wall-clock start of the video clock, when no sound plays */
    int audio; /* 1: the MP3 plays and is the clock */
    int audio_started;
    int paused;
    unsigned tpause;
    int bright; /* 0..255 */
    int ram0;
    int visible; /* the draw hook shows the picture */
    unsigned long long decode_us;
    int late_max;
    int paused_slots[MAX_PAUSED];
} z;

static unsigned char chunk[16 * 1024];

static void read_more(plm_buffer_t *b, void *user)
{
    int got;

    (void)user;
    got = z.file ? zeebo_file_read(z.file, z.fpos, chunk, (int)sizeof chunk) : 0;
    if (got <= 0) {
        plm_buffer_signal_end(b);
        return;
    }
    z.fpos += got;
    plm_buffer_write(b, chunk, (size_t)got);
}

static unsigned now_ms(void)
{
    return GETUPTIMEMS();
}

/* the movie's clock in ms: the sound's, or the wall's from the start, less the pauses */
static unsigned clock_ms(void)
{
    if (z.audio && z.audio_started) {
        return zmedia_time_ms(ZMV_SLOT);
    }
    return (z.paused ? z.tpause : now_ms()) - z.t0;
}

int zmv_is_open(void) { return z.open; }
int zmv_width(void) { return z.w; }
int zmv_height(void) { return z.h; }

/* open the .m1v (path as the file layer takes it). 0 on success; the first picture is decoded when it returns */
int zmv_open(const char *path)
{
    uint32 total = 0, maxb = 0;

    if (z.open) {
        return -1;
    }
    zplm_memset(&z, 0, sizeof z);
    z.file = zeebo_file_open(path, &z.fsize);
    if (z.file == NULL || z.fsize <= 0) {
        if (z.file) {
            zeebo_file_close(z.file);
        }
        zplm_memset(&z, 0, sizeof z);
        return -1;
    }
    GETRAMFREE(&total, &maxb);
    z.ram0 = (int)maxb;
    z.buf = plm_buffer_create_with_capacity(96 * 1024);
    plm_buffer_set_load_callback(z.buf, read_more, NULL);
    z.video = plm_video_create_with_buffer(z.buf, 1);
    if (z.video == NULL || !plm_video_has_header(z.video)) {
        z.open = 1;
        zmv_close();
        return -1;
    }
    z.w = plm_video_get_width(z.video);
    z.h = plm_video_get_height(z.video);
    z.fps = plm_video_get_framerate(z.video);
    if (z.fps < 1.0) {
        z.fps = 24.0;
    }
    z.pix = (unsigned short *)zmv_malloc((size_t)z.w * (size_t)z.h * 2);
    if (z.pix == NULL || z.w > TEX_W || z.h > TEX_H) {
        z.open = 1;
        zmv_close();
        return -1;
    }
    z.open = 1;
    z.bright = 255;
    z.t0 = now_ms();
    zeebo_note("SA2G movie open", (unsigned)(z.w << 16 | z.h));
    zeebo_note("SA2G movie fps*100", (unsigned)(z.fps * 100.0));
    return 0;
}

/* YUV 4:2:0 -> RGB565 */
static void convert(const plm_frame_t *f)
{
    int x, y, w = z.w < (int)f->width ? z.w : (int)f->width, h = z.h < (int)f->height ? z.h : (int)f->height;

    for (y = 0; y < h; y++) {
        const uint8_t *py = f->y.data + y * f->y.width;
        const uint8_t *pcb = f->cb.data + (y >> 1) * f->cb.width;
        const uint8_t *pcr = f->cr.data + (y >> 1) * f->cr.width;
        unsigned short *o = z.pix + y * z.w;

        for (x = 0; x < w; x++) {
            int Y = (py[x] - 16) * 298;
            int cb = pcb[x >> 1] - 128, cr = pcr[x >> 1] - 128;
            int r = (Y + 409 * cr + 128) >> 8;
            int g = (Y - 100 * cb - 208 * cr + 128) >> 8;
            int b = (Y + 516 * cb + 128) >> 8;

            r = r < 0 ? 0 : r > 255 ? 255 : r;
            g = g < 0 ? 0 : g > 255 ? 255 : g;
            b = b < 0 ? 0 : b > 255 ? 255 : b;
            o[x] = (unsigned short)(((r >> 3) << 11) | ((g >> 2) << 5) | (b >> 3));
        }
    }
}

/* decode one picture (without showing it unless want_show) */
static int decode_one(int want_show)
{
    plm_frame_t *f = plm_video_decode(z.video);

    if (f == NULL) {
        z.ended = 1;
        return 0;
    }
    z.shown++;
    if (want_show) {
        convert(f);
        if ((z.shown % 300) == 1) {
            unsigned sum = 0;
            int k;

            for (k = 0; k < z.w * z.h; k += 7) {
                sum += z.pix[k];
            }
            zeebo_note("SA2G movie pic sum", sum);
        }
        z.have_pic = 1;
        z.pic_dirty = 1;
    }
    return 1;
}

/* decode what the clock asks. Returns 1 once a first picture is there */
int zmv_decode_first(void)
{
    if (!z.open) {
        return 0;
    }
    if (!z.have_pic && !z.ended) {
        decode_one(1);
    }
    return z.have_pic;
}

/* the sound of the movie (an MP3 file path): starts at once (zmv_pause(0) after a pause), the video's clock */
int zmv_audio_start(const char *mp3, int volume)
{
    int i;

    if (!z.open || z.audio_started || mp3 == NULL) {
        return -1;
    }
    /* one MP3 decoder in the DSP: what plays (the BGM) waits */
    for (i = 0; i < MAX_PAUSED; i++) {
        z.paused_slots[i] = 0;
        if (zmedia_stat(i) == 1) {
            zmedia_pause(i, 1);
            z.paused_slots[i] = 1;
        }
    }
    if (zmedia_play(ZMV_SLOT, mp3, NULL, volume) != 0) {
        for (i = 0; i < MAX_PAUSED; i++) {
            if (z.paused_slots[i]) {
                zmedia_pause(i, 0);
            }
        }
        return -1;
    }
    z.audio = 1;
    z.audio_started = 1;
    return 0;
}

void zmv_set_bright(int b) { z.bright = b < 0 ? 0 : b > 255 ? 255 : b; }
void zmv_show(int on) { z.visible = on; }

void zmv_pause(int on)
{
    if (!z.open || (on != 0) == z.paused) {
        return;
    }
    z.paused = on != 0;
    if (on) {
        z.tpause = now_ms();
    } else {
        z.t0 += now_ms() - z.tpause;
    }
    if (z.audio_started) {
        zmedia_pause(ZMV_SLOT, on);
    }
}

/* one step per game frame: decode up to the clock. Returns 1 while it plays, 0 at the end (video ended and the sound done) */
int zmv_step(void)
{
    unsigned c;
    int target, lag, n = 0;

    if (!z.open) {
        return 0;
    }
    if (z.paused) {
        return 1;
    }
    c = clock_ms();
    target = (int)((double)c * z.fps / 1000.0);
    lag = target - z.shown;
    if (lag > z.late_max) {
        z.late_max = lag;
    }
    while (!z.ended && z.shown < target + 1 && n < 4) {
        int late = target - z.shown;
        int skipb = late > LATE_SKIP_B;

        plm_video_set_skip_b(z.video, skipb);
        if (skipb) {
            z.skipped++;
        }
        /* only the last of the batch is converted */
        decode_one(z.shown >= target || n == 3);
        n++;
    }
    if (z.ended) {
        if (z.audio_started && zmedia_stat(ZMV_SLOT) == 1) {
            return 1; /* the sound goes on over the last picture */
        }
        return 0;
    }
    return 1;
}

/* the game's picture of the moment: draws the full screen if a movie shows (ZMV_SHOW). 1 if it drew */
int zmv_draw(void)
{
    static const GLfloat q[] = {0, 0, 0, 0, 0, 640, 0, 0, 1, 0, 0, 480, 0, 0, 1, 640, 480, 0, 1, 1};
    GLfloat qq[20];
    int i;
    GLfloat bright;

    if (!z.open || !z.visible || !z.have_pic) {
        return 0;
    }
    if (!z.tex_ready) {
        glGenTextures(1, &z.tex);
        glBindTexture(GL_TEXTURE_2D, z.tex);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGB, TEX_W, TEX_H, 0, GL_RGB, GL_UNSIGNED_SHORT_5_6_5, NULL);
        glTexParameterx(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        glTexParameterx(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTexParameterx(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTexParameterx(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        z.tex_ready = 1;
        z.pic_dirty = 1;
    }
    glBindTexture(GL_TEXTURE_2D, z.tex);
    if (z.pic_dirty) {
        glPixelStorei(GL_UNPACK_ALIGNMENT, 2);
        glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, z.w, z.h, GL_RGB, GL_UNSIGNED_SHORT_5_6_5, z.pix);
        z.pic_dirty = 0;
    }
    for (i = 0; i < 20; i++) {
        qq[i] = q[i];
    }
    qq[8] = qq[18] = (GLfloat)z.w / (GLfloat)TEX_W;
    qq[4] = 0; qq[9] = 0;
    qq[14] = qq[19] = (GLfloat)z.h / (GLfloat)TEX_H;
    qq[9] = 0;
    /* vertex order: (0,0) (640,0) (0,480) (640,480); u in [3], v in [4] of each 5-float vertex */
    qq[3] = 0;               qq[4] = 0;
    qq[8] = (GLfloat)z.w / TEX_W; qq[9] = 0;
    qq[13] = 0;              qq[14] = (GLfloat)z.h / TEX_H;
    qq[18] = (GLfloat)z.w / TEX_W; qq[19] = (GLfloat)z.h / TEX_H;
    bright = (GLfloat)z.bright / 255.0f;
    glClearColor(0.0f, 0.0f, 0.0f, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    glMatrixMode(GL_PROJECTION);
    glLoadIdentity();
    glOrthof(0.0f, 640.0f, 480.0f, 0.0f, -1.0f, 1.0f);
    glMatrixMode(GL_MODELVIEW);
    glLoadIdentity();
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_BLEND);
    glDisable(GL_CULL_FACE);
    glEnable(GL_TEXTURE_2D);
    glTexEnvx(GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, GL_MODULATE);
    glDisableClientState(GL_COLOR_ARRAY);
    glEnableClientState(GL_VERTEX_ARRAY);
    glEnableClientState(GL_TEXTURE_COORD_ARRAY);
    glColor4f(bright, bright, bright, 1.0f);
    glVertexPointer(3, GL_FLOAT, 5 * sizeof(float), qq);
    glTexCoordPointer(2, GL_FLOAT, 5 * sizeof(float), qq + 3);
    glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
    glColor4f(1.0f, 1.0f, 1.0f, 1.0f);
    return 1;
}

/* everything back: the decoder, the picture, the texture, the sound (and the sounds this paused go on) */
void zmv_close(void)
{
    int i;

    if (!z.open) {
        return;
    }
    if (z.audio_started) {
        zmedia_stop(ZMV_SLOT);
        for (i = 0; i < MAX_PAUSED; i++) {
            if (z.paused_slots[i]) {
                zmedia_pause(i, 0);
            }
        }
    }
    if (z.video) {
        plm_video_destroy(z.video); /* its buffer goes with it (destroy_when_done) */
        z.video = NULL;
    }
    if (z.pix) {
        zmv_free(z.pix);
        z.pix = NULL;
    }
    if (z.tex_ready) {
        glDeleteTextures(1, &z.tex);
        z.tex_ready = 0;
    }
    if (z.file) {
        zeebo_file_close(z.file);
        z.file = NULL;
    }
    zeebo_note("SA2G movie shown", (unsigned)z.shown);
    zeebo_note("SA2G movie skipB", (unsigned)z.skipped);
    zeebo_note("SA2G movie late max", (unsigned)z.late_max);
    zeebo_note("SA2G movie leak bytes", (unsigned)zmv_alloc_bytes);
    {
        uint32 total = 0, maxb = 0;

        GETRAMFREE(&total, &maxb);
        zeebo_note("SA2G movie ram max block before", (unsigned)z.ram0);
        zeebo_note("SA2G movie ram max block after", (unsigned)maxb);
    }
    z.open = 0;
    z.visible = 0;
    z.have_pic = 0;
}
