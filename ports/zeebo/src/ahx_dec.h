/* ahx_dec.h - integer-only decoder for CRI AHX voice clips (MPEG-2 LSF layer II, mono, 22.05 kHz, no CRC, bit-allocation
 * table with sblimit 30) as stored in SA2's EVENT_ADX.AFS / EVENT_ADX_E.AFS, plus a plain-AFS TOC reader.
 * No float, no libm, no malloc, no division in the sample loops: fits ARM1136J-S soft-float.
 * Written for the SA2 Zeebo port; host-tested against ffmpeg (tools/ahx_check.py). */
#ifndef AHX_DEC_H
#define AHX_DEC_H
#include <stdint.h>

/* read(user, file_offset, buf, n) -> bytes read (<n only at the end of the file), <0 error */
typedef int (*ahx_read_fn)(void *user, uint32_t off, uint8_t *buf, int n);

/* ---- plain AFS ('AFS\0', count, {offset,size}[count]) ---- */
typedef struct { uint32_t off, size; } afs_entry;
/* reads the TOC into tab (room for max entries); returns the count, or <0. Entry i is the voice id the game passes to ADXT_StartAfs. */
int afs_read_toc(ahx_read_fn rd, void *user, afs_entry *tab, int max);

/* ---- one clip ---- */
#define AHX_FRAME_SAMPLES 1152
#define AHX_GRANULE_SAMPLES 96
#define AHX_FILE_BUF 2048          /* sliding read window; >= 1 max frame (441 B) + slack */

typedef struct {
    ahx_read_fn rd; void *user;
    uint32_t base, size;           /* clip bytes inside the file */
    int      rate;                 /* 22050 */
    uint32_t total;                /* samples in the clip (header) */
    uint32_t emitted;              /* samples returned so far (= playback position when consumed in real time) */
    /* file window */
    uint8_t  fb[AHX_FILE_BUF + 4];
    uint32_t fb_off; int fb_len;   /* fb holds file bytes [fb_off, fb_off+fb_len) of the clip */
    uint32_t pos;                  /* clip offset of the current frame's sync word */
    /* current frame */
    int      have_frame, gr;       /* granule 0..11 decoded so far */
    uint32_t bitpos;               /* bit position inside the frame (after the 4 header bytes) */
    uint8_t  alloc[30], sf[30][3];
    /* synthesis */
    int      vhead;
    int32_t  V[2048];   /* 1024-entry FIFO stored twice */
    /* granule output */
    int16_t  gout[AHX_GRANULE_SAMPLES]; int gn, gi;
    int      done, err;
} ahx_stream;

/* opens the clip at [base, base+size) of the file; returns 0 or <0 (not an AHX clip) */
int  ahx_open(ahx_stream *s, ahx_read_fn rd, void *user, uint32_t base, uint32_t size);
/* decodes up to n mono s16 samples; returns the count, 0 at the end (after `total` samples) */
int  ahx_read(ahx_stream *s, int16_t *out, int n);
/* restart at the first sample (the history is cleared) */
int  ahx_rewind(ahx_stream *s);
#endif
