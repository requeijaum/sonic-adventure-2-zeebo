/* The Sega sound driver's (sd*) game-facing calls for the Zeebo, in C, over a software model of the AICA's sound memory.
 * v1: bookkeeping and logging of the call surface (see PATCHES.md "SFX"). */
extern void zeebo_note(const char *what, unsigned value) __attribute__((weak));
extern void *zeebo_malloc(unsigned bytes);
extern void zeebo_stub_hit(void *caller);
extern unsigned zeebo_uptime_ms(void); /* hello/game_entry.c: ms (hex in the log lines: t=) */

#define NOTHING 0
#define SND_RAM (2u * 1024u * 1024u)
#define NPORT 8
#define TAG(a, b, c, d) ((unsigned)(a) | ((unsigned)(b) << 8) | ((unsigned)(c) << 16) | ((unsigned)(d) << 24))
#define T_MLT TAG('S', 'M', 'L', 'T')
#define T_DRM TAG('S', 'M', 'D', 'B')
#define T_SEQ TAG('S', 'M', 'S', 'B')
#define T_PRG TAG('S', 'M', 'P', 'B')
#define T_SHOT TAG('S', 'O', 'S', 'B')
#define T_SEQD TAG('S', 'M', 'S', 'D')

static void note(const char *w, unsigned v)
{
    if (zeebo_note) {
        zeebo_note(w, v);
    }
}


/* a line with a sequence number and hex values, so that the zeebx log does not fold repeated lines */
static unsigned lg_seq;
static void lg(const char *w, unsigned n, unsigned a, unsigned b, unsigned c, unsigned d, unsigned e)
{
    static char buf[160];
    static const char hx[] = "0123456789abcdef";
    unsigned v[6]; int i, j, k, p = 0;
    v[0] = a; v[1] = b; v[2] = c; v[3] = d; v[4] = e; v[5] = lg_seq++;
    for (i = 0; w[i] && p < 80; i++) buf[p++] = w[i];
    for (k = 0; k < (int)n && p < 150; k++) {
        buf[p++] = ' ';
        for (j = 28; j >= 0; j -= 4) if ((v[k] >> j) != 0 || j == 0) { for (; j >= 0; j -= 4) buf[p++] = hx[(v[k] >> j) & 15]; break; }
    }
    buf[p++] = ' '; buf[p++] = '#';
    for (j = 12; j >= 0; j -= 4) buf[p++] = hx[(v[5] >> j) & 15];
    buf[p++] = ' '; buf[p++] = 't'; buf[p++] = '=';
    for (j = 28; j >= 0; j -= 4) if ((zeebo_uptime_ms() >> j) != 0 || j == 0) { for (; j >= 0; j -= 4) buf[p++] = hx[(zeebo_uptime_ms() >> j) & 15]; break; }
    buf[p] = 0;
    note(buf, 0);
}

/* test knobs (data, so a test build keeps the code's layout: a build with changed code crashed at start under --dump-audio): zsd_mute 1 plays no
 * sound effect, the BGM-only baseline for --dump-audio differences; zsd_seqtest 1 starts sequences the stage test never does (below) */
static volatile int zsd_mute = 0, zsd_seqtest = 0;

/* ---- memory blocks ---- */
struct blk { int used; const unsigned char *ptr; int size; };
static struct blk blks[64];

int sdMemBlkCreate(void **h)
{
    int i;
    for (i = 0; i < 64; i++) {
        if (!blks[i].used) {
            blks[i].used = 1; blks[i].ptr = 0; blks[i].size = 0;
            if (h) *h = &blks[i];
            return NOTHING;
        }
    }
    return -1;
}
int sdMemBlkDestroy(void *h) { if (h) ((struct blk *)h)->used = 0; return NOTHING; }
int sdMemBlkSetPrm(void *h, const void *p, int size, void *cb, void *arg)
{
    (void)cb; (void)arg;
    if (!h) return -1;
    ((struct blk *)h)->ptr = p; ((struct blk *)h)->size = size;
    return NOTHING;
}
int sdMemBlkSetTransferMode(int m) { (void)m; return NOTHING; }

/* ---- sound memory and bank map ---- */
static unsigned char *ram;
struct bank { int adr, size; };
static struct bank map_seq[16], map_prg[16], map_shot[16], map_drm[2];

static struct bank *bank_of(unsigned type, int n)
{
    if (n < 0) return 0;
    if (type == T_SEQ && n < 16) return &map_seq[n];
    if (type == T_PRG && n < 16) return &map_prg[n];
    if (type == T_SHOT && n < 16) return &map_shot[n];
    if (type == T_DRM && n < 2) return &map_drm[n];
    return 0;
}

static unsigned sum(const unsigned char *p, int n)
{
    unsigned s = 0; int i;
    for (i = 0; i < n; i++) s = s * 31u + p[i];
    return s;
}

static int xfer(const struct blk *b, int adr, unsigned type, int bank)
{
    int i;
    lg("SD xfer tag,type,bank,adr,size,hash", 5, b->ptr ? *(const unsigned *)b->ptr : 0, type, (unsigned)bank, (unsigned)adr, (unsigned)b->size);
    lg("SD xfer hash", 1, b->ptr ? sum(b->ptr, b->size) : 0, 0, 0, 0, 0);
    if (!ram) {
        ram = zeebo_malloc(SND_RAM);
        if (!ram) { note("SD no ram", 0); return -1; }
        for (i = 0; i < (int)SND_RAM; i++) ram[i] = 0;
    }
    if (!b->ptr || adr < 0 || adr + b->size > (int)SND_RAM) { note("SD xfer out of range", (unsigned)adr); return -1; }
    for (i = 0; i < b->size; i++) ram[adr + i] = b->ptr[i];
    return NOTHING;
}

int sdBankDownload(void *h, unsigned type, int bank)
{
    struct bank *m = bank_of(type, bank);
    struct blk *b = (struct blk *)h;
    lg("SD sdBankDownload type,bank,mapadr,mapsize,blksize", 5, type, (unsigned)bank, m ? (unsigned)m->adr : 0, m ? (unsigned)m->size : 0, (unsigned)b->size);
    if (!m || m->adr == 0 || m->size <= 0) { note("SD sdBankDownload NO MAPPING", 0); return 20; }
    return xfer(b, m->adr, type, bank);
}

struct mu_head { unsigned type; unsigned char ver, u[3]; int num; unsigned char u2[20]; };
struct mu_bank { unsigned type; int bank, adr, size, ofs, dsize, u[2]; };

int sdMultiUnitDownload(void *h)
{
    struct blk *b = (struct blk *)h;
    const struct mu_head *hd;
    const struct mu_bank *r;
    int i;
    if (!b || !b->ptr) return -1;
    hd = (const struct mu_head *)b->ptr;
    lg("SD MLT size,type,ver,num,hash", 5, (unsigned)b->size, hd->type, hd->ver, (unsigned)hd->num, sum(b->ptr, b->size));
    if (hd->type != T_MLT) return -1;
    r = (const struct mu_bank *)(hd + 1);
    for (i = 0; i < hd->num; i++, r++) {
        struct bank *m = bank_of(r->type, r->bank);
        lg("SD MLT rec type,bank,adr,size,ofs", 5, r->type, (unsigned)r->bank, (unsigned)r->adr, (unsigned)r->size, (unsigned)r->ofs);
        lg("SD MLT rec dsize", 1, (unsigned)r->dsize, 0, 0, 0, 0);
        if (r->size >= 0 && m) { m->adr = r->adr; m->size = r->size; }
        if (r->dsize > 0) {
            struct blk t;
            t.used = 1; t.ptr = (const unsigned char *)hd + r->ofs; t.size = r->dsize;
            if (m && m->adr) xfer(&t, m->adr, r->type, r->bank);
        }
    }
    return NOTHING;
}

int sdDrvInit(void *h)
{
    struct blk *b = (struct blk *)h;
    lg("SD sdDrvInit size,tag", 2, b ? (unsigned)b->size : 0, b && b->ptr ? *(const unsigned *)b->ptr : 0, 0, 0, 0);
    return NOTHING;
}

/* ---- MIDI ports ---- */
static int port_open[NPORT];
int sdMidiOpenPort(void **h)
{
    int i;
    for (i = 0; i < NPORT; i++) {
        if (!port_open[i]) { port_open[i] = 1; if (h) *h = (void *)(unsigned)(i + 1); return NOTHING; }
    }
    if (h) *h = 0;
    return -1;
}

int sdMidiSetMes(void *h, unsigned char *mes, unsigned status, ...)
{
    __builtin_va_list ap;
    int d1, d2 = 0;
    unsigned kind = status & 0xf0u;
    __builtin_va_start(ap, status);
    d1 = __builtin_va_arg(ap, int);
    if (kind != 0xc0u && kind != 0xa0u) d2 = __builtin_va_arg(ap, int);
    __builtin_va_end(ap);
    mes[0] = (unsigned char)d2;
    mes[1] = (unsigned char)d1;
    mes[2] = (unsigned char)(((((unsigned)h) - 1u) << 4) | (status & 0xfu));
    mes[3] = (unsigned char)(status >> 4);
    return NOTHING;
}

/* ---- SMPB program banks: a note-on renders the split's sample into a PCM clip ---- */
extern short *zsfx_buffer(int *slot_out, int *max_frames);
extern int zsfx_start(int slot, int frames, int volume);
extern int zsfx_start_pan(int slot, int frames, int volume, int pan);
extern int zsfx_stamp(int slot);
extern void zsfx_stop(int slot);
extern int zsfx_rate(void);

static unsigned rd16(const unsigned char *p) { return (unsigned)p[0] | ((unsigned)p[1] << 8); }
static unsigned rd32(const unsigned char *p) { return rd16(p) | (rd16(p + 2) << 16); }

static const unsigned char adpcm_size[8] = {1, 3, 5, 7, 9, 11, 13, 15};
static const unsigned short adpcm_scale[8] = {230, 230, 230, 230, 307, 409, 512, 614};

/* 2^(i/192) in Q16, and the gain of a total level (0.375 dB a step) in Q15 */
static unsigned pow2_tab[193];
static unsigned short gain_tab[256];
static int tabs_ready;

static void tabs(void)
{
    unsigned long long r = 65536ull;
    int i;
    /* 2^(1/192) in Q32 = 4294967296 * 1.0036159 */
    const unsigned long long k = 4310300630ull;
    for (i = 0; i <= 192; i++) {
        pow2_tab[i] = (unsigned)r;
        r = (r * k) >> 32;
    }
    pow2_tab[192] = 131072u;
    r = 32768ull;
    /* 2^(-0.375/6.0206) = 0.95770 in Q32 */
    for (i = 0; i < 256; i++) {
        gain_tab[i] = (unsigned short)r;
        r = (r * 4113405000ull) >> 32;
    }
    tabs_ready = 1;
}

struct adpcm { int value, quant; };
static void adpcm_step_one(struct adpcm *a, unsigned code)
{
    int change = a->quant * adpcm_size[code & 7] / 8;
    int v;
#ifndef ZSD_NO_CHANGE_CLAMP /* the AICA holds one step's change at 0x7fff (MAME's aica.cpp; ffmpeg's adpcm_aica does not: test-only knob) */
    if (change > 0x7fff) change = 0x7fff;
#endif
    v = a->value + ((code & 8) ? -change : change);
    a->value = v > 32767 ? 32767 : v < -32768 ? -32768 : v;
    a->quant = (a->quant * adpcm_scale[code & 7]) >> 8;
    if (a->quant < 0x7f) a->quant = 0x7f;
    if (a->quant > 0x6000) a->quant = 0x6000;
}

/* decode a whole AICA ADPCM run of n samples (test hook: also used by the host unit test) */
void zsd_adpcm_decode(const unsigned char *src, int n, short *dst)
{
    struct adpcm a;
    int i;
    a.value = 0; a.quant = 0x7f;
    for (i = 0; i < n; i++) {
        adpcm_step_one(&a, (src[i >> 1] >> ((i & 1) ? 4 : 0)) & 15u);
        dst[i] = (short)a.value;
    }
}

static int added_level(const unsigned char *bank, int x)
{
    unsigned lv = rd32(bank + 0x18);
    if (x < 0) x = 0;
    if (x > 127) x = 127;
    if (rd32(bank + 0x1c) && lv + 128u <= SND_RAM) {
        int l = bank[lv + (unsigned)x];
        return 2 * (127 - (l > 127 ? 127 : l));
    }
    return (127 - x) * 2;
}

static int total_level(int level, int add) { return level + add * (255 - level) / 255; }

/* mix one split's sample into out (frames of the clip's rate); returns the frames it wrote */
static int last_loops; /* the last split rendered loops: its note-off must cut the clip */
static int render_split(const unsigned char *bank_base, const unsigned char *split, int key, int tl, short *out, int maxf, int add, int gate)
{
    unsigned r00 = rd16(split), r04 = rd16(split + 2), ls = rd16(split + 4), le = rd16(split + 6);
    int fmt = (int)((r00 >> 7) & 3), loops = (int)((r00 >> 9) & 1);
    unsigned start = (unsigned)(bank_base - ram) + (((r00 & 0x7fu) << 16) | r04);
    int cents = (key - split[38]) * 100 + (signed char)split[39];
    int oct = 0, rem, idx = 0, i, frames, fade;
    unsigned inc, frac = 0, gain;
    int sidx_decoded = 0;
    struct adpcm cur, saved;
    int prev = 0, saved_ok = 0;
    long long total;

    if (le == 0 || start + 2u * le > SND_RAM) return 0;
    while (cents >= 1200) { cents -= 1200; oct++; }
    while (cents < 0) { cents += 1200; oct--; }
    rem = cents * 4 / 25; /* 1/192 octaves */
    inc = pow2_tab[rem] * 2u; /* the clip is at half the AICA's 44.1 kHz */
    if (oct > 0) inc <<= oct; else if (oct < 0) inc >>= -oct;
    if (inc == 0) inc = 1;
    gain = gain_tab[tl > 255 ? 255 : tl];
    /* length: to the end of a one-shot; a loop fills the clip */
    total = ((long long)le << 16) / inc;
    frames = (loops || total > maxf) ? maxf : (int)total;
    fade = loops ? maxf / 4 : 0;
    if (loops) last_loops = 1;
    if (loops && gate > 0 && gate + 441 < frames) { frames = gate + 441; fade = 441; } /* a gated loop: held to the note-off, then 20 ms of release */
    cur.value = 0; cur.quant = 0x7f; saved = cur;
    for (i = 0; i < frames; i++) {
        int s0, s1, v;
        if (idx + 1 >= (int)le) {
            if (loops) { idx = (int)ls; sidx_decoded = -1; } else break;
        }
        if (fmt == 2) {
            if (sidx_decoded < 0) { cur = saved; sidx_decoded = (int)ls; prev = cur.value; }
            while (sidx_decoded <= idx + 1) {
                if (loops && sidx_decoded == (int)ls && !saved_ok) { saved = cur; saved_ok = 1; }
                prev = cur.value;
                adpcm_step_one(&cur, (ram[start + (unsigned)sidx_decoded / 2u] >> ((sidx_decoded & 1) ? 4 : 0)) & 15u);
                sidx_decoded++;
            }
            s0 = prev; s1 = cur.value;
        } else if (fmt == 0) {
            s0 = (short)rd16(ram + start + 2u * (unsigned)idx); s1 = (short)rd16(ram + start + 2u * (unsigned)idx + 2u);
        } else {
            s0 = (signed char)ram[start + (unsigned)idx] * 256; s1 = (signed char)ram[start + (unsigned)idx + 1u] * 256;
        }
        v = s0 + (int)(((long long)(s1 - s0) * (int)(frac & 0xffff)) >> 16);
        v = (int)(((long long)v * (int)gain) >> 15);
        if (fade && i >= frames - fade) v = (int)((long long)v * (frames - i) / fade);
        if (add) { v += out[i]; if (v > 32767) v = 32767; if (v < -32768) v = -32768; }
        out[i] = (short)v;
        frac += inc;
        idx += (int)(frac >> 16);
        frac &= 0xffff;
    }
    return i;
}

struct chan { int bank, prog, vol, pan, init; int slot, stamp, loops; };
static struct chan chans[NPORT][16];
static unsigned nnotes, nrender, nseq;

/* mix the sound of one note (every layer of the program whose key range holds key) into out; returns the frames written */
static int render_note(const struct chan *c, int key, int vel, short *out, int maxf, int add, int gate)
{
    struct bank *m = (c->bank >= 0 && c->bank < 16) ? &map_prg[c->bank] : 0;
    const unsigned char *bk, *table, *layers;
    unsigned count, prog, layer;
    int tl_base, nlayers = 0, frames = 0;

    if (!ram || !m || m->adr == 0) { lg("SD note: no bank", 2, (unsigned)c->bank, (unsigned)c->prog, 0, 0, 0); return 0; }
    if (!tabs_ready) tabs();
    bk = ram + m->adr;
    if (rd32(bk) != T_PRG) { lg("SD note: bank not SMPB", 2, (unsigned)c->bank, rd32(bk), 0, 0, 0); return 0; }
    count = rd32(bk + 0x14);
    prog = (unsigned)c->prog;
    if (prog >= count) { lg("SD note: prog out of range", 2, prog, count, 0, 0, 0); return 0; }
    table = bk + rd32(bk + 0x10);
    if (rd32(table + 4 * prog) == 0) { lg("SD note: empty prog", 2, (unsigned)c->bank, prog, 0, 0, 0); return 0; }
    layers = bk + rd32(table + 4 * prog);
    tl_base = total_level(0, added_level(bk, vel));
    tl_base = total_level(tl_base, added_level(bk, c->vol));
    for (layer = 0; layer < 4; layer++) {
        unsigned at = rd32(layers + 4 * layer), n, first, s;
        const unsigned char *head;
        if (!at) continue;
        head = bk + at;
        n = rd32(head); first = rd32(head + 4);
        for (s = 0; s < n; s++) {
            const unsigned char *sp = bk + first + 48u * s;
            int f, tl;
            if (key < sp[36] || key > sp[37]) continue;
            tl = total_level(sp[21], tl_base);
            f = render_split(bk, sp, key, tl > 255 ? 255 : tl, out, maxf, add || nlayers > 0, gate);
            if (f > frames) frames = f;
            nlayers++;
            break;
        }
    }
    return frames;
}

/* a MIDI pan 0..127 and the volume it plays at for the clip */
static void note_on(unsigned port, unsigned ch, int key, int vel)
{
    struct chan *c = &chans[port][ch];
    int slot, maxf, frames;
    short *out;

    if (zsd_mute) return;
    out = zsfx_buffer(&slot, &maxf);
    if (!out) return;
    last_loops = 0;
    frames = render_note(c, key, vel, out, maxf, 0, -1);
    lg("SD render bank,prog,key,frames,loops", 5, (unsigned)c->bank, (unsigned)c->prog, (unsigned)key, (unsigned)frames, (unsigned)last_loops);
    if (frames <= 0) { zsfx_stop(slot); return; }
    nrender++;
    zsfx_start_pan(slot, frames, 100, c->pan);
    c->slot = slot; c->stamp = zsfx_stamp(slot); c->loops = last_loops;
}

static void note_off(unsigned port, unsigned ch)
{
    struct chan *c = &chans[port][ch];
    if (c->loops && c->stamp && zsfx_stamp(c->slot) == c->stamp) {
        lg("SD note-off cuts a looped clip port,ch,slot", 3, port, ch, (unsigned)c->slot, 0, 0);
        zsfx_stop(c->slot);
    }
    c->loops = 0; c->stamp = 0;
}

static void chan_reset(struct chan *c) { c->vol = 127; c->pan = 64; }

static void seq_play(unsigned port, int bank, int num, int prio);
/* test builds: the stage test never plays a sequence effect, so start bank 0's no. 5, 6 and 20 on ports 3 to 5 at 60, 70 and 80 s */
static void seqtest(void)
{
    static int done;
    if (!zsd_seqtest) return;
    unsigned t = zeebo_uptime_ms();
    if (done < 1 && t > 60000u) { done = 1; lg("SD SEQTEST 5", 0, 0, 0, 0, 0, 0); seq_play(3, 0, 5, 0); }
    if (done < 2 && t > 70000u) { done = 2; lg("SD SEQTEST 6", 0, 0, 0, 0, 0, 0); seq_play(4, 0, 6, 0); }
    if (done < 3 && t > 80000u) { done = 3; lg("SD SEQTEST 20", 0, 0, 0, 0, 0, 0); seq_play(5, 0, 20, 0); }
}

int sdMidiSendMes(void *h, const unsigned char *mes, int prio)
{
    unsigned port = mes[2] >> 4, ch = mes[2] & 15, kind = ((unsigned)mes[3] << 4) | 0x80u;
    struct chan *c;
    (void)h;
    seqtest();
    if (port >= NPORT) return -1;
    c = &chans[port][ch];
    if (!c->init) { c->init = 1; chan_reset(c); }
    switch (kind) {
    case 0xb0:
        if (mes[1] == 0x20) c->bank = mes[0];       /* SDD_MIDI_CTL_CHG_MSB + _BANK */
        else if (mes[1] == 0x07) c->vol = mes[0];
        else if (mes[1] == 0x0a) c->pan = mes[0];
        else if (mes[1] == 0x79) chan_reset(c);
        break;
    case 0xc0: c->prog = mes[1]; break;
    case 0x80: note_off(port, ch); break;
    case 0x90:
        if (mes[0] != 0) {
            if (nnotes++ < 200) {
                lg("SD NOTE-ON port,ch,prio,bank,prog", 5, port, ch, (unsigned)prio, (unsigned)c->bank, (unsigned)c->prog);
                lg("SD  note key,vel,vol,pan", 4, mes[1], mes[0], (unsigned)c->vol, (unsigned)c->pan, 0);
            }
            note_on(port, ch, mes[1], mes[0]);
        } else note_off(port, ch);
        break;
    default: break;
    }
    return NOTHING;
}

/* ---- SMSB sequences (the format SA1's driver reads, engine/pc/sound.cpp): a bank holds its size at 8, its count at 12 and
 * each sequence's offset from 16; a sequence "SMSD" holds its tempo at 8 and its events from 12. A tick lasts tempo/800 ms.
 * An event: a first byte below 0x80 is a note (low nibble the channel; key, velocity, gate [2 bytes if bit 0x20], step [2 bytes if
 * bit 0x10]); 0x84 tempo (2 bytes, step); 0xbn controller (2 bytes, step); 0xcn program (1, step); 0x82 skipped (2 bytes, step);
 * 0x83 the end. Played offline when the game starts it: the notes mixed by their times into one clip. */
struct port { int vol, pan, slot, stamp, playing, notes; unsigned t0, dur_ms; };
static struct port ports[NPORT];

static void port_stop(unsigned p)
{
    struct port *q = &ports[p];
    if (q->stamp && zsfx_stamp(q->slot) == q->stamp) zsfx_stop(q->slot);
    q->stamp = 0; q->playing = 0;
}

static int seq_notes_cap = 24;
static void seq_play(unsigned port, int bank, int num, int prio)
{
    struct port *q = &ports[port];
    struct bank *m = bank_of(T_SEQ, bank);
    const unsigned char *bk, *e, *end, *sq;
    struct chan lc[16];
    unsigned count, off, tempo, ev = 0, nnote = 0, step_frames_q16;
    unsigned long long pos_q16 = 0, last_end = 0;
    short *out = 0;
    int slot = -1, maxf = 0, i, frames = 0, first_pan = -1;

    port_stop(port);
    q->notes = 0; q->dur_ms = 0;
    if (!ram || !m || m->adr == 0) return;
    bk = ram + m->adr;
    if (rd32(bk) != T_SEQ) return;
    count = rd32(bk + 12);
    if (num < 0 || (unsigned)num >= count) { lg("SD seq: number out of range", 2, (unsigned)num, count, 0, 0, 0); return; }
    off = rd32(bk + 16 + 4 * (unsigned)num);
    sq = bk + off;
    if (off + 12 > (unsigned)m->size || rd32(sq) != T_SEQD) return;
    end = bk + (rd32(bk + 8) < (unsigned)m->size ? rd32(bk + 8) : (unsigned)m->size);
    tempo = rd32(sq + 8);
    step_frames_q16 = (unsigned)(((unsigned long long)zsfx_rate() * tempo * 65536ull) / 800000ull);
    for (i = 0; i < 16; i++) { lc[i] = chans[port][i]; if (!lc[i].init) { lc[i].init = 1; chan_reset(&lc[i]); } lc[i].loops = 0; }
    e = sq + 12;
    while (e < end && ev++ < 4096) {
        unsigned c = e[0], step = 0, used = 0;
        if (c < 0x80 && e + 5 <= end) {
            unsigned gate = (c & 0x20) ? ((unsigned)e[3] << 8 | e[4]) : e[3];
            unsigned at = (c & 0x20) ? 5 : 4;
            if (e + at + ((c & 0x10) ? 2 : 1) > end) break;
            step = (c & 0x10) ? ((unsigned)e[at] << 8 | e[at + 1]) : e[at];
            used = at + ((c & 0x10) ? 2 : 1);
            if (e[2] != 0 && nnote < (unsigned)(zsd_mute ? 0 : seq_notes_cap)) {
                unsigned long long gf = ((unsigned long long)gate * step_frames_q16) >> 16;
                unsigned long long sf = pos_q16 >> 16;
                if (gf + sf > last_end) last_end = gf + sf;
                if (!out) {
                    out = zsfx_buffer(&slot, &maxf);
                    if (!out) return;
                    for (i = 0; i < maxf; i++) out[i] = 0;
                }
                if (sf < (unsigned long long)maxf) {
                    int f;
                    last_loops = 0;
                    f = render_note(&lc[c & 15], e[1], e[2], out + sf, maxf - (int)sf, 1, (int)(gf > 0x7fffffff ? 0x7fffffff : gf));
                    if (f > 0) {
                        if ((int)sf + f > frames) frames = (int)sf + f;
                        if (first_pan < 0) first_pan = lc[c & 15].pan;
                        nnote++;
                    }
                    lg("SD seq note ch,key,vel,startf,frames", 5, c & 15, e[1], e[2], (unsigned)sf, (unsigned)f);
                }
            }
        } else if (c == 0x84 && e + 4 <= end) {
            tempo = (unsigned)e[1] << 8 | e[2];
            step_frames_q16 = (unsigned)(((unsigned long long)zsfx_rate() * tempo * 65536ull) / 800000ull);
            step = e[3]; used = 4;
        } else if ((c & 0xf0) == 0xb0 && e + 4 <= end) {
            struct chan *l = &lc[c & 15];
            if (e[1] == 0x20) l->bank = e[2]; else if (e[1] == 0x07) l->vol = e[2]; else if (e[1] == 0x0a) l->pan = e[2]; else if (e[1] == 0x79) chan_reset(l);
            step = e[3]; used = 4;
        } else if ((c & 0xf0) == 0xc0 && e + 3 <= end) {
            lc[c & 15].prog = e[1]; step = e[2]; used = 3;
        } else if (c == 0x82 && e + 3 <= end) {
            step = e[2]; used = 3;
        }
        if (used == 0) break; /* 0x83 end, or an event not known */
        e += used;
        pos_q16 += (unsigned long long)step * step_frames_q16;
    }
    if (pos_q16 >> 16 > last_end) last_end = pos_q16 >> 16;
    /* the sequence's bank/program/volume/pan changes stay on the port's channels: the character port's setup sequence (bank 2, no. 31)
     * is what gives its channels the ring and the character's programs, which sound_update then plays as plain notes */
    for (i = 0; i < 16; i++) {
        struct chan *r = &chans[port][i];
        if (!r->init || r->bank != lc[i].bank || r->prog != lc[i].prog || r->vol != lc[i].vol || r->pan != lc[i].pan) {
            if (nseq < 80 && i < 4) lg("SD seq sets port,ch,bank,prog,vol", 5, port, (unsigned)i, (unsigned)lc[i].bank, (unsigned)lc[i].prog, (unsigned)lc[i].vol);
            r->init = 1; r->bank = lc[i].bank; r->prog = lc[i].prog; r->vol = lc[i].vol; r->pan = lc[i].pan;
        }
    }
    nseq++;
    q->notes = (int)nnote;
    if (!out) { lg("SD seq no notes bank,num,port", 3, (unsigned)bank, (unsigned)num, port, 0, 0); return; }
    if (frames <= 0) { zsfx_stop(slot); return; }
    /* the port's volume (0 nominal, -127 silent) and pan (-127..127 around 0); the first note's channel pan counts as its offset */
    {
        int vol = q->vol > 0 ? 0 : q->vol, v100 = (127 + vol) * 100 / 127;
        int pan = 64 + q->pan / 2 + (first_pan >= 0 ? first_pan - 64 : 0);
        (void)prio;
        zsfx_start_pan(slot, frames, v100 < 0 ? 0 : v100, pan);
        q->slot = slot; q->stamp = zsfx_stamp(slot);
        q->t0 = zeebo_uptime_ms();
        q->dur_ms = (unsigned)((last_end * 1000ull) / (unsigned)zsfx_rate());
        q->playing = 1;
        lg("SD seq played port,bank,num,notes,dur_ms", 5, port, (unsigned)bank, (unsigned)num, nnote, q->dur_ms);
    }
}

static unsigned nplay;
int sdMidiPlay(void *h, int bank, int data, int prio)
{
    unsigned port = (unsigned)h - 1u;
    if (port >= NPORT) return -1;
    if (nplay++ < 150) lg("SD sdMidiPlay port,bank,data,prio", 4, port, (unsigned)bank, (unsigned)data, (unsigned)prio, 0);
    seq_play(port, bank, data, prio);
    return NOTHING;
}

int sdMidiStop(void *h)
{
    unsigned port = (unsigned)h - 1u;
    if (port >= NPORT) return -1;
    port_stop(port);
    return NOTHING;
}
int sdMidiSetVol(void *h, int vol, int fade) { unsigned p = (unsigned)h - 1u; (void)fade; if (p >= NPORT) return -1; ports[p].vol = (signed char)vol; return NOTHING; }
int sdMidiSetPan(void *h, int pan, int fade) { unsigned p = (unsigned)h - 1u; (void)fade; if (p >= NPORT) return -1; ports[p].pan = (signed char)pan; return NOTHING; }

/* SDS_MIDI_STAT: rsv s16, vol s8, pan s8, fxlev s8, drctlev s8, pitch s16, speed s16, total beat u32, cur adr s32, err u32, flg u32 */
struct midi_stat { short rsv; signed char vol, pan, fx, drct; short pitch, speed; unsigned beat; int cur; unsigned err, flg; };
int sdMidiGetStat(void *h, struct midi_stat *st)
{
    unsigned p = (unsigned)h - 1u;
    struct port *q;
    unsigned char *z = (unsigned char *)st;
    unsigned i;
    if (p >= NPORT || !st) return -1;
    q = &ports[p];
    for (i = 0; i < sizeof *st; i++) z[i] = 0;
    st->vol = (signed char)q->vol; st->pan = (signed char)q->pan;
    /* a sequence plays for its length; one without a note (the reset sequences) is over at once */
    if (q->playing && q->notes > 0 && zeebo_uptime_ms() - q->t0 < q->dur_ms) st->flg = 1u;
    else q->playing = 0;
    return NOTHING;
}

/* the sd* calls still zero stubs: first call of each name is logged with its caller, then at each 2^n-th call */
struct hit { const char *n; unsigned c; };
static struct hit hits[200];
void zsd_hit(const char *name, void *caller)
{
    int i;
    zeebo_stub_hit(caller);
    for (i = 0; i < 200 && hits[i].n; i++) if (hits[i].n == name) break;
    if (i == 200) return;
    if (!hits[i].n) hits[i].n = name;
    hits[i].c++;
    if ((hits[i].c & (hits[i].c - 1)) == 0) {
        note(name, hits[i].c);
        if (hits[i].c == 1) note("  ^ first call, caller", (unsigned)caller);
    }
}
