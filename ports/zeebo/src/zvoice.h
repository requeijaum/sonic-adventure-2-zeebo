/* zvoice.h - SA2 Zeebo voice player (game side, plain C, no BREW types): ADXT_StartAfs(afs, id) voices from the disc's
 * EVENT_ADX[_E].AFS, AHX clips decoded by ahx_dec.c into a 22.05 kHz mono s16 buffer that the platform plays (IMedia, MMD_BUFFER).
 * The decode is time-sliced: zvoice_poll() (called from ADXT_GetStat) decodes ZVOICE_CHUNK samples per call; the slot reports PREP
 * meanwhile (the original ADXT reported DECINFO/PREP while it filled its buffer) and PLAYING once the buffer plays. */
#ifndef ZVOICE_H
#define ZVOICE_H

#define ZVOICE_SLOTS 2            /* the game's VOICES */
#define ZVOICE_MAX_CLIPS 4096     /* TOC room (SA2: 2678 per language) */
#ifndef ZVOICE_CHUNK
#define ZVOICE_CHUNK 8192         /* samples decoded per poll (371 ms of audio, ~1.5 M ARM instructions) */
#endif

/* ADXT_STAT_* values (cri_adxt.h) */
#define ZV_STOP 0
#define ZV_PREP 2
#define ZV_PLAYING 3
#define ZV_PLAYEND 5

/* ---- what the platform (platform/zaudio_zeebo.c, BREW side) provides ---- */
extern short *zpcm_open(int slot, int frames);              /* PCM area for `frames` s16 mono samples at 22050 Hz (RIFF header room kept before it); NULL = out of memory */
extern int    zpcm_play(int slot, int frames, int vol100);  /* wrap in a RIFF WAV, IMedia MMD_BUFFER, play; 0 = ok */
extern int    zpcm_playing(int slot);                       /* 1 while the media plays (or is paused) */
extern void   zpcm_stop(int slot);                          /* stop + release the media and the buffer */
extern void   zpcm_pause(int slot, int on);
extern void   zpcm_volume(int slot, int vol100);
extern unsigned zpcm_time_ms(int slot);                     /* ms played (not counting a pause) */
/* file service (zeebo_file.h) */
extern void *zeebo_file_open(const char *path, int *size);
extern int   zeebo_file_read(void *file, int offset, void *buf, int bytes);
extern void  zeebo_file_close(void *file);

/* ADXF_LoadPartition(0, "event_adx_e.afs", ...) -> remember the archive; opened at the first clip. path = "SONIC2/EVENT_ADX_E.AFS" style, case free. 0 = ok */
int  zvoice_set_archive(const char *path);
void zvoice_shutdown(void);
/* ADXT_StartAfs: n = voice slot, id = AFS index. Any clip playing on n is stopped. */
void zvoice_start(int n, int id, int vol100);
void zvoice_stop(int n);
int  zvoice_poll(int n);        /* decode a slice, update, return the ADXT_STAT_ value */
int  zvoice_stat(int n);        /* no decoding */
void zvoice_pause(int n, int on);
void zvoice_volume(int n, int vol100);
unsigned zvoice_time_ms(int n); /* ADXT_GetTime with tscale 1000 */
#endif
