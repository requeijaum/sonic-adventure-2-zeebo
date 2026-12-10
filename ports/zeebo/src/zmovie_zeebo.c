/* The Sofdec middleware's player (mwPly*, the SFD_* the game calls) for the Zeebo. The Dreamcast's Sofdec decodes the disc's .sfd
 * (MPEG-1 video + ADX in a program stream) on the SH-4 and draws through Ninja; here the movies are made offline from them:
 * movie_zeebo/eNNNN.m1v (the MPEG-1 video elementary stream, 320x240) and movie_zeebo/eNNNN_j.mp3 / eNNNN_e.mp3 (the two
 * languages' sound). The decode, the picture upload and the draw are platform/zmovie_plat.c (pl_mpeg + GLES); the sound is the
 * IMedia path (platform/zaudio_zeebo.c). This file is the game's side: the player object with the function table the game
 * expects (sg_mwply.h's MWD_IF) and the state machine
 *     STOP -> PREP (StartFname) -> PLAYING (first picture decoded) -> PLAYEND (video and sound done) | ERROR
 * A movie whose files are not there is skipped cleanly: PREP, PLAYING, then PLAYEND at the first un-pause, so the game goes on.
 * What the full-screen movie (modules/event/fullscreen.c) calls is all here; the in-scene movies (movie_scene.c: .M1V overlays
 * and textures through mwPlyExecTexSvr/ExecDrawSvr/GetMvFrm) get benign values and no picture: TODO (docs/zeebo/OTIMIZACAO-PENDENTE.md). */
#include <sfdfx_mw.h>
#include <sg_mwply.h>
#include <sfd_player.h>
#include <string.h>

extern const char *zeebo_gdfs_cwd(void);
extern void zeebo_note(const char *what, unsigned value);
extern int zmedia_exists(const char *path);
int zmv_open(const char *path);
int zmv_decode_first(void);
int zmv_audio_start(const char *mp3, int volume);
void zmv_pause(int on);
int zmv_step(void);
void zmv_set_bright(int b);
void zmv_show(int on);
void zmv_close(void);

#define NAME_BYTES 96
#define MOVIE_DIR "movie_zeebo/"

struct zply {
    MWD_IF *vtbl; /* first: MW_PLY_OBJ */
    int used;
    MWE_PLY_STAT stat;
    int real; /* 1: the files are there and the platform decodes; 0: skip */
    int paused;
    int video_sw, audio_sw;
    int audio_ch; /* 0 Japanese, 1 English (SFD_SetAudioCh) */
    int vol;
    int started_audio;
    char base[NAME_BYTES]; /* "e0428" */
    char mp3[2][NAME_BYTES];
};

static struct zply player;
static MW_PLY_ERRFN err_fn;
static void *err_obj;
static int inited;
struct sfd_handle *sfd_hn_last;
static unsigned plays, skips;

/* ---- the file names: "e0428.sfd" (or any dir/name.ext) -> the base "e0428"; the converter's files sit in movie_zeebo/ beside the
 * ADX/MP3 data, relative to the root or to the game's current directory ---- */
static int try_path(const char *dir, const char *file, char *out, int cap)
{
    int n = 0;
    const char *s;

    for (s = dir; *s != 0 && n < cap - 2; s++) {
        out[n++] = *s;
    }
    if (n > 0 && out[n - 1] != '/') {
        out[n++] = '/';
    }
    for (s = MOVIE_DIR; *s != 0 && n < cap - 1; s++) {
        out[n++] = *s;
    }
    for (s = file; *s != 0 && n < cap - 1; s++) {
        out[n++] = *s;
    }
    out[n] = 0;
    return zmedia_exists(out);
}

/* the converter's files: movie_zeebo/ under the game's current directory, under sonic2/ (where the staged data is) or at the root */
static int resolve(const char *file, char *out, int cap)
{
    const char *cwd = zeebo_gdfs_cwd();

    return (cwd != NULL && cwd[0] != 0 && try_path(cwd, file, out, cap)) || try_path("sonic2", file, out, cap) ||
           try_path("", file, out, cap);
}

static void base_of(const char *name, char *base)
{
    const char *p = name, *s;
    int n = 0;

    for (s = name; *s != 0; s++) {
        if (*s == '/' || *s == '\\') {
            p = s + 1;
        }
    }
    for (; *p != 0 && *p != '.' && *p != ';' && n < 40; p++) {
        base[n++] = (*p >= 'A' && *p <= 'Z') ? (char)(*p + 32) : *p;
    }
    base[n] = 0;
}

static void cat(char *dst, int cap, const char *a, const char *b)
{
    int n = 0;

    while (*a != 0 && n < cap - 1) {
        dst[n++] = *a++;
    }
    while (*b != 0 && n < cap - 1) {
        dst[n++] = *b++;
    }
    dst[n] = 0;
}

/* 1 if the converter's video of a movie name (the disc's "e0428.sfd") is staged */
int zmovie_available(const char *name)
{
    char base[NAME_BYTES], file[NAME_BYTES], path[NAME_BYTES];

    base_of(name, base);
    cat(file, sizeof file, base, ".m1v");
    return resolve(file, path, sizeof path);
}

/* ---- the function table ---- */
static void if_nop(void) {}
static void if_nop_p(MWPLY h) { (void)h; }

static void if_destroy(MWPLY h)
{
    struct zply *p = (struct zply *)h;

    if (p->real) {
        zmv_close();
    }
    p->used = 0;
    p->real = 0;
    p->stat = MWE_PLY_STAT_STOP;
    sfd_hn_last = NULL;
}

static void if_stop(MWPLY h)
{
    struct zply *p = (struct zply *)h;

    if (p->real) {
        zmv_close(); /* sound and decoder go; the heap is the game's again */
        p->real = 0;
    }
    p->stat = MWE_PLY_STAT_STOP;
}

static void if_start_fname(MWPLY h, Sint8 *filename)
{
    struct zply *p = (struct zply *)h;
    char m1v[NAME_BYTES], file[NAME_BYTES];
    int i;

    if (p->real) {
        zmv_close();
        p->real = 0;
    }
    p->started_audio = 0;
    p->stat = MWE_PLY_STAT_PREP;
    base_of((const char *)filename, p->base);
    cat(file, sizeof file, p->base, ".m1v");
    for (i = 0; i < 2; i++) {
        p->mp3[i][0] = 0;
    }
    if (resolve(file, m1v, sizeof m1v) && zmv_open(m1v) == 0) {
        char f2[NAME_BYTES];

        p->real = 1;
        p->paused = 1; /* the game un-pauses to start */
        cat(f2, sizeof f2, p->base, "_j.mp3");
        resolve(f2, p->mp3[0], NAME_BYTES);
        cat(f2, sizeof f2, p->base, "_e.mp3");
        resolve(f2, p->mp3[1], NAME_BYTES);
        zeebo_note("SA2G movie start (real) ", ++plays);
    } else {
        p->paused = 0; /* nothing to wait for: the in-scene movies never pause, they end */
        zeebo_note("SA2G movie skipped (no m1v)", ++skips);
    }
}

static MWE_PLY_STAT if_get_stat(MWPLY h)
{
    return ((struct zply *)h)->stat;
}

static void if_get_time(MWPLY h, Sint32 *count, Sint32 *scale)
{
    (void)h;
    *count = 0;
    *scale = 1000;
}

static void if_pause(MWPLY h, Sint32 paused)
{
    struct zply *p = (struct zply *)h;

    p->paused = paused != 0;
    if (p->real) {
        if (!p->paused && p->stat == MWE_PLY_STAT_PLAYING && !p->started_audio) {
            const char *mp3 = p->mp3[p->audio_ch ? 1 : 0];

            if (!p->audio_sw || mp3[0] == 0 || zmv_audio_start(mp3, 100) != 0) {
                zeebo_note("SA2G movie no audio", (unsigned)p->audio_ch);
            }
            p->started_audio = 1;
        }
        zmv_pause(p->paused);
    }
}

static void if_set_out_vol(MWPLY h, Sint32 v) { ((struct zply *)h)->vol = v; }
static Sint32 if_get_out_vol(MWPLY h) { return ((struct zply *)h)->vol; }
static void if_set_out_pan(MWPLY h, Sint32 c, Sint32 pan) { (void)h; (void)c; (void)pan; }
static Sint32 if_get_out_pan(MWPLY h, Sint32 c) { (void)h; (void)c; return 0; }
static void if_start_sj(MWPLY h, SJ sj) { (void)h; (void)sj; }
static void if_start_mem(MWPLY h, void *d, Sint32 n) { (void)h; (void)d; (void)n; }

static MWD_IF table = {
    (void (*)(void))if_nop, (void (*)(void))if_nop, (void (*)(void))if_nop, if_nop_p, if_nop_p, if_destroy, if_start_fname,
    if_stop, if_get_stat, if_get_time, if_pause, if_set_out_vol, if_get_out_vol, if_set_out_pan, if_get_out_pan, if_start_sj,
    if_start_mem};

/* ---- the system ---- */
void mwPlyPreInitSofdec(void) {}
void mwPlyInitSofdec(MWS_PLY_INIT_SFD *display) { (void)display; inited = 1; }
void mwPlyFinishSofdec(void) { inited = 0; }
void mwPlyInitSystem(void) {}
void mwPlyExitSystem(void) {}
void mwPlyInitSfdFx(MWS_PLY_INIT_SFD *d) { (void)d; }
void mwPlyResetSfdFx(MWS_PLY_INIT_SFD *d) { (void)d; }
void mwPlyFinishSfdFx(void) {}
void mwPlyInitSfdNj2(MWS_PLY_INIT_SFD *d) { (void)d; }
void mwPlyFinishNj2(void) {}

Sint32 mwPlyCalcWorkSofdec(Sint32 type, Sint32 bps, Sint32 width, Sint32 height, Sint32 frames)
{
    (void)type; (void)bps; (void)width; (void)height; (void)frames;
    return 64; /* the game only passes it on: the decoder lives in the platform side's heap */
}

Sint32 mwPlyCalcWorkCprmSfd(MWS_PLY_CPRM_SFD *parameters)
{
    (void)parameters;
    return 64;
}

MWPLY mwPlyCreateSofdec(MWS_PLY_CPRM_SFD *parameters)
{
    (void)parameters;
    if (player.used) {
        return NULL;
    }
    memset(&player, 0, sizeof player);
    player.vtbl = &table;
    player.used = 1;
    player.stat = MWE_PLY_STAT_STOP;
    player.video_sw = 1;
    player.audio_sw = 1;
    player.vol = 0;
    sfd_hn_last = (struct sfd_handle *)&player;
    return (MWPLY)&player;
}

void mwPlyEntryErrFunc(MW_PLY_ERRFN errfn, void *obj)
{
    err_fn = errfn;
    err_obj = obj;
}

void mwPlySetVideoSw(MWPLY h, Sint32 on) { ((struct zply *)h)->video_sw = on != 0; }
void mwPlySetAudioSw(MWPLY h, Sint32 on) { ((struct zply *)h)->audio_sw = on != 0; }

void mwPlySetBright(MWPLY h, Sint32 b)
{
    (void)h;
    zmv_set_bright((int)b);
}

/* called by the full-screen loop once per frame, after njWaitVSync. On the Zeebo njWaitVSync does not hand the CPU to the applet
 * (the game's frame pacing does, src/system/frame.c), so a loop that only waits on it would starve the applet's tick: no picture is
 * drawn, no sound event arrives. The wait is here: one tick of the applet (draw, swap, the vertical blank's handlers) */
extern void zeebo_game_yield(void);
void mwPlyStartFrame(void)
{
    zeebo_game_yield();
}

/* once per game frame: PREP -> PLAYING at the first picture; PLAYING: decode to the clock; the end -> PLAYEND */
void mwPlyExecServer(void)
{
    struct zply *p = &player;

    if (!p->used) {
        return;
    }
    if (p->stat == MWE_PLY_STAT_PREP) {
        if (p->real) {
            if (zmv_decode_first()) {
                p->stat = MWE_PLY_STAT_PLAYING;
                zmv_show(p->video_sw);
            } else {
                p->stat = MWE_PLY_STAT_ERROR;
            }
        } else {
            p->stat = MWE_PLY_STAT_PLAYING;
        }
        return;
    }
    if (p->stat == MWE_PLY_STAT_PLAYING && !p->paused) {
        if (!p->real) {
            p->stat = MWE_PLY_STAT_PLAYEND;
        } else if (!zmv_step()) {
            p->stat = MWE_PLY_STAT_PLAYEND;
        }
    }
}

/* the in-scene movies: no picture yet. The calls the game makes get what a movie that has no frame gives */
void mwPlyExecTexSvr(void) { mwPlyExecServer(); }
void mwPlyExecDrawSvr(void) {}
Sint32 mwPlyGetMvFrm(MWPLY h, MWS_PLY_MVFRM *frame) { (void)h; (void)frame; return 0; }
void mwPlySetCompoMode(MWPLY h, Sint32 m) { (void)h; (void)m; }
void mwPlySetAlphTbl(MWPLY h, Sint32 b, const Float *a) { (void)h; (void)b; (void)a; }
void mwPlySetDispPos(MWPLY h, Float x, Float y) { (void)h; (void)x; (void)y; }
void mwPlySetDispZ(MWPLY h, Float z) { (void)h; (void)z; }

/* ---- the SFD handle the game keeps (sfd_hn_last) ---- */
Sint32 SFD_SetVideoCh(struct sfd_handle *h, Sint32 ch) { (void)h; (void)ch; return 0; }

Sint32 SFD_SetAudioCh(struct sfd_handle *h, Sint32 ch)
{
    if (h == (struct sfd_handle *)&player) {
        player.audio_ch = ch != 0;
    }
    return 0;
}

Sint32 SFD_SetErrFn(struct sfd_handle *h, void (*report)(void *, Sint32), void *obj)
{
    (void)h; (void)report; (void)obj;
    return 0;
}
