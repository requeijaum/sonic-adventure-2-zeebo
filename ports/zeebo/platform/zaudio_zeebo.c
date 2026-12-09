/* The Zeebo port's music player: BREW's IMedia over MP3 files, one object per stream, the DSP decoding (no ARM cycles).
 * The game side (src/zaudio_zeebo.c, the ADXT_* of CRI's library) asks through the plain-C calls below; this file is built with
 * BREW's headers, that one with the tree's, so no type crosses. Written for this port from the BREW IMedia API; the SA1
 * port's zaudio.c did the same job (its MP3 files: name.mp3 once, then name_lp.mp3 repeated, chained on MM_STATUS_DONE). */
#include <AEEStdLib.h>
#include <AEEShell.h>
#include <AEEClassIDs.h>
#include <AEEMedia.h>

#include "zeebo_file.h"

#define ZMM_FILE_NAME 0
#define ZMM_PARM_PLAY_REPEAT 11
#define ZMM_STATUS_DONE 2
#define ZMM_CMD_PLAY 4

#define SLOTS 4
#define NAME_BYTES 64

/* states zmedia_stat returns */
#define ZM_IDLE 0
#define ZM_PLAYING 1
#define ZM_DONE 2 /* played to the end (a looping slot never gets here) */

typedef struct {
    IMedia *m;
    char file[NAME_BYTES];
    char loopfile[NAME_BYTES]; /* played, repeated without end, when file is done: "" for none */
    int state;
    int paused;
    int volume; /* 0..100 */
    uint32 t0;  /* GETUPTIMEMS at the (re)start, less the time played before a pause */
    uint32 tpause;
} Slot;

static IShell *shell;
static Slot slot[SLOTS];

void zaudio_init(IShell *sh)
{
    shell = sh;
}

int zmedia_exists(const char *path)
{
    int size = 0;
    void *f = zeebo_file_open(path, &size);

    if (f == NULL) {
        return 0;
    }
    zeebo_file_close(f);
    return size > 0;
}

static void release(Slot *s)
{
    if (s->m != NULL) {
        IMEDIA_RegisterNotify(s->m, NULL, NULL);
        IMEDIA_Stop(s->m);
        IMEDIA_Release(s->m);
        s->m = NULL;
    }
}

static int start_file(Slot *s, const char *path, int repeat_forever)
{
    AEEMediaData md;

    md.clsData = ZMM_FILE_NAME;
    md.pData = (void *)path; /* the media may read it after the call returns: it is the slot's own copy */
    md.dwSize = 0;
    if (IMEDIA_SetMediaData(s->m, &md) != SUCCESS) {
        return -1;
    }
    if (repeat_forever) {
        IMEDIA_SetMediaParm(s->m, ZMM_PARM_PLAY_REPEAT, 0, 0); /* 0: without end */
    }
    IMEDIA_SetVolume(s->m, (uint16)s->volume);
    return IMEDIA_Play(s->m) == SUCCESS ? 0 : -1;
}

static void notify(void *user, AEEMediaCmdNotify *c)
{
    Slot *s = (Slot *)user;

    if (s == NULL || c == NULL || c->nCmd != ZMM_CMD_PLAY || c->nStatus != ZMM_STATUS_DONE || s->m == NULL) {
        return;
    }
    if (s->loopfile[0] != 0) {
        /* the whole track is done: the same object plays the loop, without end */
        int i;

        for (i = 0; s->loopfile[i] != 0 && i < NAME_BYTES - 1; i++) {
            s->file[i] = s->loopfile[i];
        }
        s->file[i] = 0;
        s->loopfile[0] = 0;
        if (start_file(s, s->file, 1) == 0) {
            return;
        }
    }
    s->state = ZM_DONE;
}

/* play file on slot n, then loopfile ("" or NULL: none) without end. 0 on success */
int zmedia_play(int n, const char *file, const char *loopfile, int volume)
{
    Slot *s;
    int i;

    if (shell == NULL || n < 0 || n >= SLOTS) {
        return -1;
    }
    s = &slot[n];
    release(s);
    s->state = ZM_IDLE;
    s->paused = 0;
    s->volume = volume;
    for (i = 0; file[i] != 0 && i < NAME_BYTES - 1; i++) {
        s->file[i] = file[i];
    }
    s->file[i] = 0;
    s->loopfile[0] = 0;
    for (i = 0; loopfile != NULL && loopfile[i] != 0 && i < NAME_BYTES - 1; i++) {
        s->loopfile[i] = loopfile[i];
        s->loopfile[i + 1] = 0;
    }
    if (ISHELL_CreateInstance(shell, AEECLSID_MEDIA, (void **)&s->m) != SUCCESS || s->m == NULL) {
        s->m = NULL;
        return -1;
    }
    IMEDIA_RegisterNotify(s->m, notify, s);
    if (start_file(s, s->file, 0) != 0) {
        release(s);
        return -1;
    }
    s->t0 = GETUPTIMEMS();
    s->state = ZM_PLAYING;
    return 0;
}

void zmedia_stop(int n)
{
    if (n >= 0 && n < SLOTS) {
        release(&slot[n]);
        slot[n].state = ZM_IDLE;
        slot[n].paused = 0;
    }
}

int zmedia_stat(int n)
{
    return (n >= 0 && n < SLOTS) ? slot[n].state : ZM_IDLE;
}

void zmedia_volume(int n, int volume)
{
    if (n >= 0 && n < SLOTS) {
        slot[n].volume = volume;
        if (slot[n].m != NULL) {
            IMEDIA_SetVolume(slot[n].m, (uint16)volume);
        }
    }
}

void zmedia_pause(int n, int on)
{
    Slot *s;

    if (n < 0 || n >= SLOTS) {
        return;
    }
    s = &slot[n];
    if (s->m == NULL || s->state != ZM_PLAYING || (on != 0) == s->paused) {
        return;
    }
    s->paused = on != 0;
    if (on) {
        s->tpause = GETUPTIMEMS();
        IMEDIA_Pause(s->m);
    } else {
        s->t0 += GETUPTIMEMS() - s->tpause;
        IMEDIA_Resume(s->m);
    }
}

/* ms played, as the wall clock of the platform saw it (the media's own position is not asked: the stream is the DSP's) */
unsigned zmedia_time_ms(int n)
{
    Slot *s;

    if (n < 0 || n >= SLOTS || slot[n].state == ZM_IDLE) {
        return 0;
    }
    s = &slot[n];
    return (s->paused ? s->tpause : GETUPTIMEMS()) - s->t0;
}
