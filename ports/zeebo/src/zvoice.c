#include "zvoice.h"
#include "ahx_dec.h"
#include <string.h>

typedef struct {
    int state;                 /* ZV_STOP / ZV_PREP / ZV_PLAYING / ZV_PLAYEND */
    int vol, paused;
    short *pcm; int frames, done;
    ahx_stream s;
} zslot;

static zslot slots[ZVOICE_SLOTS];
static afs_entry toc[ZVOICE_MAX_CLIPS];
static int toc_n;
static char arch_path[96];
static void *arch;             /* open archive */
static int arch_size, arch_bad;

static int rd(void *u, uint32_t off, uint8_t *b, int n) { (void)u; return zeebo_file_read(arch, (int)off, b, n); }

int zvoice_set_archive(const char *path)
{
    int i;
    zvoice_shutdown();
    for (i = 0; path[i] && i < (int)sizeof arch_path - 1; i++) arch_path[i] = path[i];
    arch_path[i] = 0; arch_bad = 0;
    return 0;
}

static int arch_ready(void)
{
    if (arch) return 1;
    if (arch_bad || !arch_path[0]) return 0;
    arch = zeebo_file_open(arch_path, &arch_size);
    if (arch) { toc_n = afs_read_toc(rd, 0, toc, ZVOICE_MAX_CLIPS); if (toc_n <= 0) { zeebo_file_close(arch); arch = 0; toc_n = 0; } }
    if (!arch) arch_bad = 1;
    return arch != 0;
}

void zvoice_shutdown(void)
{
    int i;
    for (i = 0; i < ZVOICE_SLOTS; i++) zvoice_stop(i);
    if (arch) { zeebo_file_close(arch); arch = 0; }
    toc_n = 0;
}

void zvoice_stop(int n)
{
    zslot *z;
    if (n < 0 || n >= ZVOICE_SLOTS) return;
    z = &slots[n];
    if (z->pcm || z->state == ZV_PLAYING) zpcm_stop(n);
    z->pcm = 0; z->frames = z->done = 0; z->state = ZV_STOP; z->paused = 0;
}

void zvoice_start(int n, int id, int vol100)
{
    zslot *z;
    if (n < 0 || n >= ZVOICE_SLOTS) return;
    zvoice_stop(n);
    z = &slots[n];
    z->vol = vol100;
    /* a clip that cannot be played counts as a clip that is over (PLAYEND): the game goes on without it */
    z->state = ZV_PLAYEND;
    if (!arch_ready() || id < 0 || id >= toc_n || toc[id].size < 0x40) return;
    if (ahx_open(&z->s, rd, 0, toc[id].off, toc[id].size) < 0 || z->s.rate != 22050 || z->s.total == 0 || z->s.total > 22050u * 120u) return;
    z->frames = (int)z->s.total;
    z->pcm = zpcm_open(n, z->frames);
    if (!z->pcm) { z->frames = 0; return; }
    z->done = 0; z->state = ZV_PREP;
}

int zvoice_stat(int n) { return (n >= 0 && n < ZVOICE_SLOTS) ? slots[n].state : ZV_STOP; }

int zvoice_poll(int n)
{
    zslot *z;
    if (n < 0 || n >= ZVOICE_SLOTS) return ZV_STOP;
    z = &slots[n];
    if (z->state == ZV_PREP) {
        int want = z->frames - z->done, got;
        if (want > ZVOICE_CHUNK) want = ZVOICE_CHUNK;
        got = ahx_read(&z->s, z->pcm + z->done, want);
        z->done += got;
        if (got < want || z->done >= z->frames) {            /* done (a short clip is zero-padded) */
            if (z->done < z->frames) memset(z->pcm + z->done, 0, (size_t)(z->frames - z->done) * 2);
            if (zpcm_play(n, z->frames, z->vol) == 0) { z->state = ZV_PLAYING; if (z->paused) zpcm_pause(n, 1); }
            else { zpcm_stop(n); z->pcm = 0; z->state = ZV_PLAYEND; }
        }
    } else if (z->state == ZV_PLAYING) {
        if (!zpcm_playing(n)) { zpcm_stop(n); z->pcm = 0; z->state = ZV_PLAYEND; }
    }
    return z->state;
}

void zvoice_pause(int n, int on)
{
    if (n < 0 || n >= ZVOICE_SLOTS) return;
    slots[n].paused = on;
    if (slots[n].state == ZV_PLAYING) zpcm_pause(n, on);
}

void zvoice_volume(int n, int vol100)
{
    if (n < 0 || n >= ZVOICE_SLOTS) return;
    slots[n].vol = vol100;
    if (slots[n].state == ZV_PLAYING) zpcm_volume(n, vol100);
}

unsigned zvoice_time_ms(int n)
{
    return (n >= 0 && n < ZVOICE_SLOTS && slots[n].state == ZV_PLAYING) ? zpcm_time_ms(n) : 0;
}
