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

#define SLOTS 5 /* 0-3: the music handles (src/zaudio_zeebo.c), 4: the movie sound (zmovie_plat.c) */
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

/* ---- sound effects: one short mono 16-bit WAV in memory per sound, played by its own IMedia (MMD_BUFFER), as the SA1 port did.
 * The game side (src/zsd_zeebo.c) decodes a bank's sample into the slot's buffer at the moment the game starts the note; this side
 * only owns the buffers and the IMedia objects. A pool: a new sound takes a slot whose clip has ended, else the oldest. */
#define SFX_SLOTS 6
#define SFX_RATE 22050
#define SFX_MAXFRAMES (SFX_RATE * 3 / 2)

typedef struct {
    IMedia *m;
    unsigned char *buf;
    uint32 t0, dur_ms;
    uint32 serial;
    int used;
} Sfx;

static Sfx sfx[SFX_SLOTS];
static uint32 sfx_serial;

static void put16le(unsigned char *p, unsigned v)
{
    p[0] = (unsigned char)v;
    p[1] = (unsigned char)(v >> 8);
}

static void put32le(unsigned char *p, unsigned v)
{
    put16le(p, v & 0xffff);
    put16le(p + 2, v >> 16);
}

static void sfx_release(Sfx *s)
{
    if (s->m != NULL) {
        IMEDIA_Stop(s->m);
        IMEDIA_Release(s->m);
        s->m = NULL;
    }
    s->used = 0;
}

int zsfx_rate(void)
{
    return SFX_RATE;
}

/* a slot and its PCM area (SFX_MAXFRAMES 16-bit samples at most); NULL where the heap has none */
short *zsfx_buffer(int *slot_out, int *max_frames)
{
    int i, pick = -1;
    uint32 now = GETUPTIMEMS();
    Sfx *s;

    for (i = 0; i < SFX_SLOTS; i++) {
        if (!sfx[i].used || now - sfx[i].t0 >= sfx[i].dur_ms) {
            pick = i;
            break;
        }
    }
    if (pick < 0) {
        pick = 0;
        for (i = 1; i < SFX_SLOTS; i++) {
            if (sfx[i].serial < sfx[pick].serial) {
                pick = i;
            }
        }
    }
    s = &sfx[pick];
    sfx_release(s);
    if (s->buf == NULL) {
        s->buf = (unsigned char *)MALLOC(44 + SFX_MAXFRAMES * 4) /* room to widen a clip to stereo for a pan */;
        if (s->buf == NULL) {
            return NULL;
        }
    }
    *slot_out = pick;
    *max_frames = SFX_MAXFRAMES;
    return (short *)(void *)(s->buf + 44);
}

/* play the frames in the slot's PCM area, volume 0..100, pan 0..127 (64 the middle: the clip stays mono; else it widens to
 * stereo in place, backward, the louder side at full); 0 on success */
int zsfx_start_pan(int slot, int frames, int volume, int pan)
{
    Sfx *s;
    AEEMediaData md;
    int chans = 1, i;
    unsigned bytes;

    if (shell == NULL || slot < 0 || slot >= SFX_SLOTS || frames <= 0 || sfx[slot].buf == NULL) {
        return -1;
    }
    s = &sfx[slot];
    if (pan < 0) pan = 0;
    if (pan > 127) pan = 127;
    if (pan < 62 || pan > 66) {
        short *pcm = (short *)(void *)(s->buf + 44);
        int gl = pan <= 64 ? 64 : (127 - pan) * 64 / 63;
        int gr = pan >= 64 ? 64 : pan;
        for (i = frames - 1; i >= 0; i--) {
            int v = pcm[i];
            pcm[2 * i + 1] = (short)(v * gr / 64);
            pcm[2 * i] = (short)(v * gl / 64);
        }
        chans = 2;
    }
    bytes = (unsigned)frames * 2u * (unsigned)chans;
    MEMCPY(s->buf, "RIFF", 4);
    put32le(s->buf + 4, 36 + bytes);
    MEMCPY(s->buf + 8, "WAVEfmt ", 8);
    put32le(s->buf + 16, 16);
    put16le(s->buf + 20, 1);
    put16le(s->buf + 22, (unsigned)chans);
    put32le(s->buf + 24, SFX_RATE);
    put32le(s->buf + 28, SFX_RATE * 2u * (unsigned)chans);
    put16le(s->buf + 32, 2u * (unsigned)chans);
    put16le(s->buf + 34, 16);
    MEMCPY(s->buf + 36, "data", 4);
    put32le(s->buf + 40, bytes);
    if (ISHELL_CreateInstance(shell, AEECLSID_MEDIA, (void **)&s->m) != SUCCESS || s->m == NULL) {
        s->m = NULL;
        return -1;
    }
    md.clsData = MMD_BUFFER;
    md.pData = s->buf;
    md.dwSize = 44 + bytes;
    IMEDIA_SetVolume(s->m, (uint16)volume);
    if (IMEDIA_SetMediaData(s->m, &md) != SUCCESS || IMEDIA_Play(s->m) != SUCCESS) {
        sfx_release(s);
        return -1;
    }
    s->used = 1;
    s->t0 = GETUPTIMEMS();
    s->dur_ms = (uint32)frames * 1000u / SFX_RATE + 50u;
    s->serial = ++sfx_serial;
    return 0;
}

int zsfx_start(int slot, int frames, int volume)
{
    return zsfx_start_pan(slot, frames, volume, 64);
}

/* a clip's serial, to tell later whether the slot still plays it */
int zsfx_stamp(int slot)
{
    return (slot >= 0 && slot < SFX_SLOTS && sfx[slot].used) ? (int)sfx[slot].serial : 0;
}

void zsfx_stop(int slot)
{
    if (slot >= 0 && slot < SFX_SLOTS) {
        sfx_release(&sfx[slot]);
    }
}

void zsfx_volume(int slot, int volume)
{
    if (slot >= 0 && slot < SFX_SLOTS && sfx[slot].m != NULL) {
        IMEDIA_SetVolume(sfx[slot].m, (uint16)volume);
    }
}

/* ---- voices (src/zvoice.c): whole-clip PCM decoded from the AHX clips of EVENT_ADX[_E].AFS, one IMedia per voice slot (from audio/voice/zpcm_platform.c.txt) */
/* To merge into ports/zeebo/platform/zaudio_zeebo.c (BREW side). Same technique as zsfx_buffer()/zsfx_start() above it. NOT compiled here. */
#define VOICE_SLOTS 2
#define VOICE_RATE 22050
typedef struct { IMedia *m; unsigned char *buf; int cap_frames; int frames; uint32 t0, tpause; int paused, state; } Vox; /* state 0 idle 1 playing 2 done */
static Vox vox[VOICE_SLOTS];

static void vox_release(Vox *v, int free_buf)
{
    if (v->m) { IMEDIA_Stop(v->m); IMEDIA_Release(v->m); v->m = NULL; }
    if (free_buf && v->buf) { FREE(v->buf); v->buf = NULL; v->cap_frames = 0; }
    v->state = 0; v->paused = 0;
}
/* PCM area for `frames` samples (44 B RIFF header kept in front). Reuses the slot's buffer when it is big enough. */
short *zpcm_open(int slot, int frames)
{
    Vox *v = &vox[slot];
    vox_release(v, 0);
    if (v->buf && v->cap_frames < frames) { FREE(v->buf); v->buf = NULL; v->cap_frames = 0; }
    if (!v->buf) { v->buf = (unsigned char *)MALLOC(44 + (uint32)frames * 2); if (!v->buf) return NULL; v->cap_frames = frames; }
    v->frames = frames;
    return (short *)(void *)(v->buf + 44);
}
int zpcm_play(int slot, int frames, int vol100)
{
    Vox *v = &vox[slot]; AEEMediaData md; unsigned bytes = (unsigned)frames * 2u;
    /* RIFF header exactly as zsfx_start(): PCM, 1 ch, VOICE_RATE, 16 bit */
    MEMCPY(v->buf, "RIFF", 4); put32le(v->buf + 4, 36 + bytes); MEMCPY(v->buf + 8, "WAVEfmt ", 8); put32le(v->buf + 16, 16);
    put16le(v->buf + 20, 1); put16le(v->buf + 22, 1); put32le(v->buf + 24, VOICE_RATE); put32le(v->buf + 28, VOICE_RATE * 2);
    put16le(v->buf + 32, 2); put16le(v->buf + 34, 16); MEMCPY(v->buf + 36, "data", 4); put32le(v->buf + 40, bytes);
    if (ISHELL_CreateInstance(shell, AEECLSID_MEDIA, (void **)&v->m) != SUCCESS || !v->m) { v->m = NULL; return -1; }
    md.clsData = MMD_BUFFER; md.pData = v->buf; md.dwSize = 44 + bytes;
    IMEDIA_SetVolume(v->m, (uint16)vol100);
    if (IMEDIA_SetMediaData(v->m, &md) != SUCCESS || IMEDIA_Play(v->m) != SUCCESS) { vox_release(v, 0); return -1; }
    v->state = 1; v->t0 = GETUPTIMEMS(); v->paused = 0;
    return 0;
}
/* 1 while playing (or paused). Time based, like the SFX pool; also register an IMEDIA notify (MM_STATUS_DONE/ABORT -> state = 2) if available. */
int zpcm_playing(int slot)
{
    Vox *v = &vox[slot];
    if (v->state != 1) return 0;
    if (v->paused) return 1;
    return (GETUPTIMEMS() - v->t0) < (uint32)((unsigned)v->frames * 1000u / VOICE_RATE + 50u);
}
void zpcm_stop(int slot) { vox_release(&vox[slot], 1); }          /* releases the PCM buffer too (heap back to the game) */
void zpcm_pause(int slot, int on)
{
    Vox *v = &vox[slot];
    if (!v->m || on == v->paused) return;
    if (on) { v->tpause = GETUPTIMEMS() - v->t0; IMEDIA_Pause(v->m); }
    else { v->t0 = GETUPTIMEMS() - v->tpause; IMEDIA_Resume(v->m); }
    v->paused = on;
}
void zpcm_volume(int slot, int vol100) { if (vox[slot].m) IMEDIA_SetVolume(vox[slot].m, (uint16)vol100); }
unsigned zpcm_time_ms(int slot) { Vox *v = &vox[slot]; return v->paused ? v->tpause : (v->state == 1 ? GETUPTIMEMS() - v->t0 : 0); }
