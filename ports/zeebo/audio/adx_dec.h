/* adx_dec.h - integer-only CRI ADX (type 3, 4-bit, 18-byte frame) streaming decoder.
 * No floating point, no libm, no malloc: fits an ARM1136J-S without VFP.
 * Prototype for the SA2 Zeebo port (Z5). Host-tested against adx_ref.py. */
#ifndef ADX_DEC_H
#define ADX_DEC_H

#include <stdint.h>

#define ADX_FRAME_BYTES 18
#define ADX_FRAME_SAMPLES 32
#define ADX_MAX_CH 2

typedef struct {
    int      ch;            /* 1 or 2 */
    int      rate;          /* Hz */
    uint32_t total;         /* samples per channel */
    uint32_t data_off;      /* byte offset of first frame group in the file */
    int      cutoff;        /* high-pass cutoff in the header (500 on all SA2 files) */
    int      c1, c2;        /* predictor coefs, Q12 */
    int      loop;          /* 1 if the header has a loop */
    uint32_t loop_start;    /* sample */
    uint32_t loop_start_off;/* byte offset (file) of the loop start frame group */
    uint32_t loop_end;      /* sample (exclusive) */
} adx_info;

/* Parse a header (needs >= 0x30 bytes). Returns 0 or <0 on error. */
int adx_parse(adx_info *i, const uint8_t *hdr, int n);

/* Q12 coefficients without floating point: exact table for the
 * (cutoff=500, rate) pairs present on the disc; returns 0 if the pair
 * is unknown. adx_coef_double() (host/optional) computes any pair. */
int adx_coef_table(int cutoff, int rate, int *c1, int *c2);
void adx_coef_double(int cutoff, int rate, int *c1, int *c2);

typedef struct {
    int64_t h1[ADX_MAX_CH], h2[ADX_MAX_CH]; /* Q0 (mode 0) or Q16 (mode 1); int64 because the game does not clamp the history */
} adx_hist;

/* Decode `groups` frame groups (ch frames of 18 bytes each) starting at src.
 * Writes groups*32 interleaved s16 frames (ch samples each) to out.
 * Updates hist. Returns groups decoded (stops at an end marker frame, scale>=0x8000... see .c). */
int adx_decode_groups(const adx_info *i, adx_hist *h, const uint8_t *src, int groups, int16_t *out);

int adx_decode_groups_q16(const adx_info *i, adx_hist *h, const uint8_t *src, int groups, int16_t *out);

/* ---- streaming reader with loop support -------------------------------
 * read(user, file_offset, buf, n) -> bytes read. Keeps 2 KB-ish chunks. */
typedef int (*adx_read_fn)(void *user, uint32_t off, uint8_t *buf, int n);

#define ADX_STREAM_GROUPS 32 /* groups per file read: 32*36 = 1152 B stereo */

typedef struct {
    adx_info  info;
    adx_hist  hist, loop_hist;
    int       loop_hist_ok;
    adx_read_fn rd; void *user;
    uint32_t  pos;          /* next sample (per channel) to produce, absolute in the "unrolled" stream */
    uint32_t  cur_group;    /* next group index in file */
    uint32_t  emitted;      /* samples emitted in total (loops counted) */
    int       loops_left;   /* -1 = infinite */
    int16_t   blk[ADX_STREAM_GROUPS * ADX_FRAME_SAMPLES * ADX_MAX_CH];
    int       blk_n, blk_i; /* frames in blk, next frame */
    uint32_t  blk_first_sample; /* sample index (file position) of blk[0] */
    uint8_t   fbuf[ADX_STREAM_GROUPS * ADX_FRAME_BYTES * ADX_MAX_CH];
    int       done;
    int       mode;         /* 1 = Q16 history (matches the game decoder), 0 = 16-bit history (faster) */
} adx_stream;

/* loops: -1 forever, 0 play once ignoring loop, n>0 repeat the loop n times */
int  adx_stream_open(adx_stream *s, adx_read_fn rd, void *user, int loops, int mode);
/* Fill up to `frames` interleaved s16 frames; returns frames produced (0 = ended). */
int  adx_stream_read(adx_stream *s, int16_t *out, int frames);
int  adx_stream_seek_start(adx_stream *s);

#endif
