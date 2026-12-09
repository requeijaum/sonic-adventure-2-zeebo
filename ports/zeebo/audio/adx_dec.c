/* adx_dec.c - integer-only ADX decoder (see adx_dec.h). */
#include <string.h>
#include "adx_dec.h"

static uint32_t be32(const uint8_t *p)
{
    return ((uint32_t)p[0] << 24) | ((uint32_t)p[1] << 16) | ((uint32_t)p[2] << 8) | p[3];
}
static int be16(const uint8_t *p) { return (p[0] << 8) | p[1]; }

int adx_coef_table(int cutoff, int rate, int *c1, int *c2)
{
    if (cutoff != 500) return 0;
    switch (rate) {
    case 22050: *c1 = 6569; *c2 = -2634; return 1;
    case 32000: *c1 = 7034; *c2 = -3020; return 1;
    case 44100: *c1 = 7334; *c2 = -3283; return 1;
    }
    return 0;
}

#ifdef ADX_WITH_DOUBLE /* host test / optional: needs libm */
#include <math.h>
void adx_coef_double(int cutoff, int rate, int *c1, int *c2)
{
    double a = 1.4142135623730951 - cos(2.0 * 3.14159265358979323846 * cutoff / rate);
    double b = 1.4142135623730951 - 1.0;
    double c = (a - sqrt((a + b) * (a - b))) / b;
    double v1 = c * 8192.0, v2 = -c * c * 4096.0;
    *c1 = (int)(v1 < 0 ? v1 - 0.5 : v1 + 0.5);
    *c2 = (int)(v2 < 0 ? v2 - 0.5 : v2 + 0.5);
}
#else
void adx_coef_double(int cutoff, int rate, int *c1, int *c2)
{
    if (!adx_coef_table(cutoff, rate, c1, c2)) { *c1 = 0; *c2 = 0; }
}
#endif

int adx_parse(adx_info *i, const uint8_t *h, int n)
{
    memset(i, 0, sizeof *i);
    if (n < 0x30 || h[0] != 0x80 || h[1] != 0x00) return -1;
    if (h[4] != 3 || h[5] != 18 || h[6] != 4) return -2; /* only std ADX, 4 bit */
    if (h[7] < 1 || h[7] > ADX_MAX_CH) return -3;
    i->ch = h[7];
    i->rate = (int)be32(h + 8);
    i->total = be32(h + 12);
    i->cutoff = be16(h + 16);
    i->data_off = (uint32_t)be16(h + 2) + 4;
    if (i->rate < 4000 || i->rate > 96000) return -4;
    if (!adx_coef_table(i->cutoff, i->rate, &i->c1, &i->c2)) {
        adx_coef_double(i->cutoff, i->rate, &i->c1, &i->c2);
        if (!i->c1) return -5;
    }
    if (h[18] == 3 && be32(h + 0x18) != 0) {
        uint32_t ls = be32(h + 0x1c), lb = be32(h + 0x20), le = be32(h + 0x24);
        if (lb >= i->data_off && le > ls && le <= i->total) {
            i->loop = 1; i->loop_start = ls; i->loop_start_off = lb; i->loop_end = le;
        }
    }
    return 0;
}

static inline int clip16(int v)
{
    if (v > 32767) return 32767;
    if (v < -32768) return -32768;
    return v;
}

int adx_decode_groups(const adx_info *in, adx_hist *h, const uint8_t *src, int groups, int16_t *out)
{
    const int ch = in->ch, c1 = in->c1, c2 = in->c2;
    int g, c, k;
    for (g = 0; g < groups; g++) {
        for (c = 0; c < ch; c++) {
            const uint8_t *f = src + (g * ch + c) * ADX_FRAME_BYTES;
            int scale = be16(f);
            int s1 = (int)h->h1[c], s2 = (int)h->h2[c];
            int16_t *o = out + g * ADX_FRAME_SAMPLES * ch + c;
            if (scale & 0x8000) return g; /* EOF marker frame (0x8001) */
            scale = (scale & 0x1fff) + 1;
            for (k = 0; k < 16; k++) {
                int b = f[2 + k];
                int n0 = b >> 4, n1 = b & 15;
                int s;
                n0 = (n0 ^ 8) - 8; /* sign-extend 4 bit */
                n1 = (n1 ^ 8) - 8;
                s = clip16(n0 * scale + ((c1 * s1 + c2 * s2) >> 12));
                *o = (int16_t)s; o += ch; s2 = s1; s1 = s;
                s = clip16(n1 * scale + ((c1 * s1 + c2 * s2) >> 12));
                *o = (int16_t)s; o += ch; s2 = s1; s1 = s;
            }
            h->h1[c] = s1; h->h2[c] = s2;
        }
    }
    return groups;
}


/* "Q16" mode = what the game's own decoder does (sdk/sofdec/adx_dcd3.c): the predictor history keeps
 * 16 fraction bits and is NOT clamped; only the output is (the original wraps). Integer version:
 * the float math of the original becomes int64 multiply-accumulate (SMLAL on ARMv6). */
int adx_decode_groups_q16(const adx_info *in, adx_hist *h, const uint8_t *src, int groups, int16_t *out)
{
    const int ch = in->ch;
    const int64_t c1 = in->c1, c2 = in->c2;
    int g, c, k;
    for (g = 0; g < groups; g++) {
        for (c = 0; c < ch; c++) {
            const uint8_t *f = src + (g * ch + c) * ADX_FRAME_BYTES;
            int scale = be16(f);
            int64_t s1 = h->h1[c], s2 = h->h2[c];   /* Q16, unclamped like the game */
            int16_t *o = out + g * ADX_FRAME_SAMPLES * ch + c;
            if (scale & 0x8000) return g;
            scale = (scale & 0x1fff) + 1;
            for (k = 0; k < 16; k++) {
                int b = f[2 + k];
                int n0 = ((b >> 4) ^ 8) - 8, n1 = ((b & 15) ^ 8) - 8;
                int64_t x;
                x = ((c1 * s1 + c2 * s2) >> 12) + ((int64_t)(n0 * scale) << 16);
                *o = (int16_t)clip16((int)(x >> 16)); o += ch; s2 = s1; s1 = x;
                x = ((c1 * s1 + c2 * s2) >> 12) + ((int64_t)(n1 * scale) << 16);
                *o = (int16_t)clip16((int)(x >> 16)); o += ch; s2 = s1; s1 = x;
            }
            h->h1[c] = s1; h->h2[c] = s2;
        }
    }
    return groups;
}

/* ---------------- stream ---------------- */

int adx_stream_seek_start(adx_stream *s)
{
    memset(&s->hist, 0, sizeof s->hist);
    s->loop_hist_ok = 0;
    s->cur_group = 0;
    s->pos = 0;
    s->emitted = 0;
    s->blk_n = s->blk_i = 0;
    s->blk_first_sample = 0;
    s->done = 0;
    return 0;
}

int adx_stream_open(adx_stream *s, adx_read_fn rd, void *user, int loops, int mode)
{
    uint8_t hdr[0x40];
    int r;
    memset(s, 0, sizeof *s);
    s->rd = rd; s->user = user; s->mode = mode;
    r = rd(user, 0, hdr, sizeof hdr);
    if (r < 0x30) return -10;
    r = adx_parse(&s->info, hdr, r);
    if (r) return r;
    s->loops_left = s->info.loop ? loops : 0;
    adx_stream_seek_start(s);
    return 0;
}

/* refill blk with the next ADX_STREAM_GROUPS groups (or fewer near the end/loop point) */
static int refill(adx_stream *s)
{
    const adx_info *in = &s->info;
    uint32_t total_groups = (in->total + 31) / 32;
    uint32_t loop_g = 0, end_g = total_groups;
    int want = ADX_STREAM_GROUPS, got, bytes_per = in->ch * ADX_FRAME_BYTES;
    uint32_t g = s->cur_group;

    if (in->loop) {
        loop_g = (in->loop_start_off - in->data_off) / bytes_per;
        end_g = (in->loop_end + 31) / 32;
        /* snapshot history right before decoding the loop start group */
        if (!s->loop_hist_ok && g <= loop_g) {
            if (g == loop_g) { s->loop_hist = s->hist; s->loop_hist_ok = 1; }
            else if (g + (uint32_t)want > loop_g) want = (int)(loop_g - g); /* stop at it */
        }
        if (s->loops_left != 0 && g < end_g && g + (uint32_t)want > end_g) want = (int)(end_g - g);
        if (s->loops_left == 0) end_g = total_groups;
    }
    if (g + (uint32_t)want > end_g) want = (int)(end_g > g ? end_g - g : 0);
    if (want <= 0) return 0;
    got = s->rd(s->user, in->data_off + g * bytes_per, s->fbuf, want * bytes_per);
    if (got < bytes_per) return 0;
    want = got / bytes_per;
    want = (s->mode ? adx_decode_groups_q16 : adx_decode_groups)(in, &s->hist, s->fbuf, want, s->blk);
    if (want <= 0) return 0;
    s->blk_first_sample = g * 32;
    s->cur_group = g + want;
    s->blk_n = want * 32;
    s->blk_i = 0;
    return 1;
}

int adx_stream_read(adx_stream *s, int16_t *out, int frames)
{
    const adx_info *in = &s->info;
    const int ch = in->ch;
    int n = 0;
    while (n < frames && !s->done) {
        uint32_t limit;
        int avail;
        if (s->blk_i >= s->blk_n) {
            if (!refill(s)) { s->done = 1; break; }
            if (s->pos > s->blk_first_sample) s->blk_i = (int)(s->pos - s->blk_first_sample);
        }
        /* where does the current region end (in file sample position)? */
        limit = in->total;
        if (in->loop && s->loops_left != 0) limit = in->loop_end;
        if (s->pos >= limit) {
            if (in->loop && s->loops_left != 0) {
                if (s->loops_left > 0) s->loops_left--;
                /* jump back: restore history, restart at loop start group */
                s->hist = s->loop_hist;
                s->cur_group = (in->loop_start_off - in->data_off) / (ch * ADX_FRAME_BYTES);
                s->pos = in->loop_start;
                s->blk_n = s->blk_i = 0;
                continue;
            }
            s->done = 1; break;
        }
        avail = s->blk_n - s->blk_i;
        if ((uint32_t)avail > limit - s->pos) avail = (int)(limit - s->pos);
        if (avail > frames - n) avail = frames - n;
        memcpy(out + (size_t)n * ch, s->blk + (size_t)s->blk_i * ch, (size_t)avail * ch * sizeof(int16_t));
        s->blk_i += avail; s->pos += avail; n += avail;
        s->emitted += avail;
    }
    return n;
}
