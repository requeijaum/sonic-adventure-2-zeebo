/* The ADXT_* of CRI's library (sdk/sofdec's adx_tlk2.c, which the port does not build) for the Zeebo: the game's music goes
 * to an MP3 that the DSP plays through BREW's IMedia (platform/zaudio_zeebo.c). The MP3s are made offline from the disc's ADX
 * (made on the host from the disc, by the audio conversion step): "name.mp3" is the whole track, and, for a track with a loop, "name_lp.mp3" is the part from the loop's
 * start to its end, which plays on without end after the first. They sit beside the ADX's name in the staged data, lower case.
 *
 * What the game sees of a stream (src/sound/adx.c polls ADXT_GetStat and ADXT_GetTime, steers with SetOutVol/Pause/Stop):
 *  - StartFname with a name that has an MP3 -> PLAYING at once (the DECINFO and PREP states are not shown), PLAYEND where the
 *    media says it is done (a track with a loop never is, until stopped), STOP after ADXT_Stop;
 *  - no MP3 for the name -> STOP, as a stream that failed to open does after the error;
 *  - the voices (StartAfs, clips inside event_adx[_e].afs: AHX, MPEG-2 layer II) are decoded by zvoice.c (ahx_dec.c, integer) into a PCM buffer that
 *    the platform plays (zpcm_*): PREP while decoding (time-sliced by GetStat), PLAYING, PLAYEND; a clip that cannot be played shows PLAYEND at once;
 *  - GetTime is in milliseconds of the platform's clock (scale 1000), less the time paused.
 * One MP3 stream plays at a time: the DSP has one MP3 decoder (4 encoded objects, 4 MIDI in all). */
#include <cri_adxt.h>
#include <cri_adxf.h>
#include "zvoice.h"

extern const char *zeebo_gdfs_cwd(void);
extern int zmedia_exists(const char *path);
extern int zmedia_play(int n, const char *file, const char *loopfile, int volume);
extern void zmedia_stop(int n);
extern int zmedia_stat(int n);
extern void zmedia_volume(int n, int volume);
extern void zmedia_pause(int n, int on);
extern unsigned zmedia_time_ms(int n);

#define HANDLES 4
#define NAME_BYTES 64
#define ZM_IDLE 0
#define ZM_PLAYING 1
#define ZM_DONE 2

struct zadxt {
    int used;
    int music; /* 1: plays MP3s (the stream of 2 channels), 0: a voice */
    int started;
    int stopped_by_game;
    int vol; /* tenths of a dB, as ADXT_SetOutVol takes it */
    int voice_done;
    int vslot; /* a voice handle's zvoice slot, -1 for the music handle (or no slot left) */
};

static struct zadxt handles[HANDLES];
static int init_count;
static unsigned voice_starts; /* ADXT_StartAfs calls, for the log */
extern void zeebo_note(const char *what, unsigned value);

/* the voice-volume percent of a handle: same curve as the music's */
static int vol_percent(int db10);

static int slot_of(ADXT t)
{
    return (int)((struct zadxt *)t - handles);
}

static struct zadxt *live(ADXT t)
{
    struct zadxt *h = (struct zadxt *)t;

    return (h >= handles && h < handles + HANDLES && h->used) ? h : NULL;
}

/* tenths of a decibel (0 and below; -999 is silence) to IMedia's 0..100, as a 10^(db/20) curve by 6 dB halvings */
static int vol_percent(int db10)
{
    int steps, rem, v;

    if (db10 >= 0) {
        return 100;
    }
    if (db10 <= -960) {
        return 0;
    }
    steps = (-db10) / 60;
    rem = (-db10) % 60; /* 0..59 tenths of a dB of the next halving, taken as a straight line */
    v = 100 >> steps;
    v -= (v / 2) * rem / 60;
    return v < 0 ? 0 : v;
}

void ADXT_Init(void)
{
    init_count++;
}

void ADXT_Finish(void)
{
    int i;

    if (init_count > 0 && --init_count == 0) {
        for (i = 0; i < HANDLES; i++) {
            zmedia_stop(i);
            handles[i].used = 0;
        }
        zvoice_shutdown();
    }
}

void ADXT_EntryErrFunc(void (*func)(void *obj, char *msg), void *obj)
{
    (void)func;
    (void)obj;
}

ADXT ADXT_Create(Sint32 maxnch, void *work, Sint32 worksize)
{
    int i;

    (void)work;
    (void)worksize;
    for (i = 0; i < HANDLES; i++) {
        if (!handles[i].used) {
            handles[i].used = 1;
            handles[i].music = maxnch >= 2;
            handles[i].started = 0;
            handles[i].vol = 0;
            handles[i].voice_done = 0;
            handles[i].vslot = -1;
            if (maxnch < 2) {
                int v, j;

                for (v = 0; v < ZVOICE_SLOTS; v++) {
                    for (j = 0; j < HANDLES; j++) {
                        if (handles[j].used && j != i && handles[j].vslot == v) {
                            break;
                        }
                    }
                    if (j == HANDLES) {
                        handles[i].vslot = v;
                        break;
                    }
                }
            }
            return (ADXT)&handles[i];
        }
    }
    return NULL;
}

void ADXT_Destroy(ADXT adxt)
{
    struct zadxt *h = live(adxt);

    if (h != NULL) {
        zmedia_stop(slot_of(adxt));
        if (h->vslot >= 0) {
            zvoice_stop(h->vslot);
        }
        h->used = 0;
    }
}

void ADXT_SetAutoRcvr(ADXT adxt, Sint32 mode)
{
    (void)adxt;
    (void)mode;
}

void ADXT_SetSvrFreq(ADXT adxt, Sint32 freq)
{
    (void)adxt;
    (void)freq;
}

void ADXT_SetOutVol(ADXT adxt, Sint32 vol)
{
    struct zadxt *h = live(adxt);

    if (h != NULL) {
        h->vol = vol;
        if (h->vslot >= 0) {
            zvoice_volume(h->vslot, vol_percent(vol));
        } else {
            zmedia_volume(slot_of(adxt), vol_percent(vol));
        }
    }
}

Sint32 ADXT_GetOutVol(ADXT adxt)
{
    struct zadxt *h = live(adxt);

    return h != NULL ? h->vol : 0;
}

/* "ADVSNG_1.ADX;1" -> "<cwd>/advsng_1" + ext; 1 where that MP3 exists */
static int mp3_name(const char *name, const char *ext, char *out, int cap)
{
    const char *cwd = zeebo_gdfs_cwd();
    int n = 0, i, dot = -1, base;

    for (i = 0; cwd[i] != 0 && n < cap - 1; i++) {
        out[n++] = cwd[i];
    }
    if (n > 0 && n < cap - 1) {
        out[n++] = '/';
    }
    base = n;
    for (i = 0; name[i] != 0 && name[i] != ';' && n < cap - 8; i++) {
        char c = name[i];

        out[n++] = (char)((c >= 'A' && c <= 'Z') ? c + 32 : c);
        if (c == '/' || c == '\\') {
            base = n;
            dot = -1;
        } else if (c == '.') {
            dot = n - 1;
        }
    }
    if (dot >= base) {
        n = dot;
    }
    for (i = 0; ext[i] != 0; i++) {
        out[n++] = ext[i];
    }
    out[n] = 0;
    return zmedia_exists(out);
}

void ADXT_StartFname(ADXT adxt, char *fname)
{
    struct zadxt *h = live(adxt);
    char file[NAME_BYTES], loop[NAME_BYTES];
    int n;

    if (h == NULL || fname == NULL) {
        return;
    }
    n = slot_of(adxt);
    zmedia_stop(n);
    h->started = 0;
    if (!mp3_name(fname, ".mp3", file, sizeof file)) {
        return;
    }
    if (!mp3_name(fname, "_lp.mp3", loop, sizeof loop)) {
        loop[0] = 0;
    }
    /* one MP3 decoder: a new track takes it from any other */
    if (zmedia_play(n, file, loop[0] != 0 ? loop : NULL, vol_percent(h->vol)) == 0) {
        h->started = 1;
    }
}

void ADXT_StartAfs(ADXT adxt, Sint32 ptid, Sint32 flid)
{
    struct zadxt *h = live(adxt);

    (void)ptid;
    if (h != NULL) {
        if (++voice_starts <= 8) {
            zeebo_note("SA2G ADXT_StartAfs clip", (unsigned)flid);
        }
        if (h->vslot >= 0) {
            zvoice_start(h->vslot, flid, vol_percent(h->vol));
            if (voice_starts <= 8) {
                zeebo_note("SA2G voice stat after start", (unsigned)zvoice_stat(h->vslot));
            }
        } else {
            h->voice_done = 1;
        }
    }
}

/* the voice partition: the game gives the archive's name ("event_adx_e.afs"); it is opened at the first clip */
Sint32 ADXF_LoadPartition(Sint32 ptid, char *fname, void *ptinfo, Sint32 nfile)
{
    char path[64];
    int n = 0, i;
    const char *dir = "SONIC2/";

    (void)ptid;
    (void)ptinfo;
    (void)nfile;
    if (fname == NULL) {
        return ADXF_ERR_FATAL;
    }
    for (i = 0; dir[i] != 0; i++) {
        path[n++] = dir[i];
    }
    for (i = 0; fname[i] != 0 && n < (int)sizeof path - 1; i++) {
        path[n++] = fname[i];
    }
    path[n] = 0;
    return zvoice_set_archive(path) == 0 ? ADXF_ERR_OK : ADXF_ERR_FATAL;
}

void ADXT_Stop(ADXT adxt)
{
    struct zadxt *h = live(adxt);

    if (h != NULL) {
        zmedia_stop(slot_of(adxt));
        if (h->vslot >= 0) {
            zvoice_stop(h->vslot);
        }
        h->started = 0;
        h->voice_done = 0;
    }
}

void ADXT_Pause(ADXT adxt, Sint32 sw)
{
    struct zadxt *h = live(adxt);

    if (h != NULL && h->vslot >= 0) {
        zvoice_pause(h->vslot, sw != 0);
    } else if (h != NULL) {
        zmedia_pause(slot_of(adxt), sw != 0);
    }
}

Sint32 ADXT_GetStat(ADXT adxt)
{
    struct zadxt *h = live(adxt);

    if (h == NULL) {
        return ADXT_STAT_STOP;
    }
    if (h->vslot >= 0) {
        {
            static int last[ZVOICE_SLOTS];
            static unsigned changes;
            int st = zvoice_poll(h->vslot);

            if (st != last[h->vslot]) {
                last[h->vslot] = st;
                if (++changes <= 24) {
                    zeebo_note("SA2G voice stat change", (unsigned)(h->vslot << 8 | st));
                }
            }
            return st;
        }
    }
    if (h->started) {
        switch (zmedia_stat(slot_of(adxt))) {
        case ZM_PLAYING:
            return ADXT_STAT_PLAYING;
        case ZM_DONE:
            return ADXT_STAT_PLAYEND;
        default:
            break;
        }
        return ADXT_STAT_STOP;
    }
    return h->voice_done ? ADXT_STAT_PLAYEND : ADXT_STAT_STOP;
}

void ADXT_GetTime(ADXT adxt, Sint32 *ncount, Sint32 *tscale)
{
    struct zadxt *h = live(adxt);

    if (h != NULL && h->vslot >= 0) {
        *ncount = (Sint32)zvoice_time_ms(h->vslot);
        *tscale = 1000;
        return;
    }
    *ncount = (h != NULL && h->started) ? (Sint32)zmedia_time_ms(slot_of(adxt)) : 0;
    *tscale = 1000;
}
