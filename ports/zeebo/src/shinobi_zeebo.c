/* The parts of the Shinobi SDK that touch the SH-4's registers (sdk/shinobi/sg_syCbl.c, sh4tmr.c, syChain.c, ...), with a
 * body for the Zeebo. What the game does not need to work is a zero stub (zstubs_hw.c, tools/zeebo/gen_hw_stubs.py). */

/* the video cable: a Zeebo's is a composite one (SYE_CBL_CABLE_VBS) */
int syCblCheckCable(void)
{
    return 3;
}

unsigned syCblCheckCableType(void)
{
    return 0x0300;
}

/* syTmr: the game measures time by the CPU's counter, 1.28 us a count. The count here is BREW's uptime in microseconds
 * scaled to that (a count = 1.28 us = 32/25 us), from the start. */
extern unsigned zeebo_uptime_ms(void) __attribute__((weak));
static unsigned tmr_base;
static unsigned tmr_started;

static unsigned tmr_micro(void)
{
    unsigned ms = zeebo_uptime_ms ? zeebo_uptime_ms() : 0;

    if (!tmr_started) {
        tmr_started = 1;
        tmr_base = ms;
    }
    return (ms - tmr_base) * 1000u;
}

void syTmrInit(void)
{
    tmr_started = 0;
    (void)tmr_micro();
}

/* a wait loop that polls the clock and never yields shows here: the caller is logged once (the applet cannot preempt the
 * game's fiber, so a spin would be silent otherwise) */
extern void zeebo_note(const char *what, unsigned value) __attribute__((weak));
unsigned zeebo_polls;

/* every zero stub calls this: a wait loop that polls one never yields, and the applet cannot preempt the game's fiber */
void zeebo_stub_hit(void *caller)
{
    if (++zeebo_polls == 300000u && zeebo_note) {
        zeebo_note("SA2G stub polled without yield, caller", (unsigned)caller);
    }
}

/* the stubs by name (the literal's address keys a slot): first hit and every 2^k-th are noted, zeebo_stub_dump gives the top ones */
#define STUB_SLOTS 1024
static const char *stub_name[STUB_SLOTS];
static unsigned stub_count[STUB_SLOTS];
unsigned zeebo_stub_total;

void zeebo_stub_hit_n(const char *name, void *caller)
{
    unsigned h = ((unsigned)name >> 2) * 2654435761u >> 22, n;

    zeebo_stub_total++;
    while (stub_name[h & (STUB_SLOTS - 1)] && stub_name[h & (STUB_SLOTS - 1)] != name) {
        h++;
    }
    h &= STUB_SLOTS - 1;
    stub_name[h] = name;
    n = ++stub_count[h];
    if (zeebo_note && (n & (n - 1)) == 0 && n >= 1) {
        zeebo_note(name, n);
    }
    zeebo_stub_hit(caller);
}

/* the five most called stubs so far, as notes "SA2G stubtop <name>" with the count */
void zeebo_stub_dump(void)
{
    unsigned last = ~0u, k, i, best, bi;

    for (k = 0; k < 6; k++) {
        best = 0;
        bi = STUB_SLOTS;
        for (i = 0; i < STUB_SLOTS; i++) {
            if (stub_name[i] && stub_count[i] > best && stub_count[i] < last) {
                best = stub_count[i];
                bi = i;
            }
        }
        if (bi == STUB_SLOTS) {
            break;
        }
        last = best;
        if (zeebo_note) {
            zeebo_note("SA2G stubtop", best);
            zeebo_note(stub_name[bi], best);
        }
    }
}

unsigned syTmrGetCount(void)
{
    if (++zeebo_polls == 200000u && zeebo_note) {
        zeebo_note("SA2G clock poll without yield, caller", (unsigned)__builtin_return_address(0));
    }
    return (unsigned)(((unsigned long long)tmr_micro() * 25u) / 32u);
}

unsigned syTmrDiffCount(unsigned count1, unsigned count2)
{
    return count2 - count1;
}

unsigned syTmrCountToMicro(unsigned count)
{
    return (unsigned)(((unsigned long long)count * 32u) / 25u);
}

unsigned syTmrMicroToCount(unsigned micro)
{
    return (unsigned)(((unsigned long long)micro * 25u) / 32u);
}

/* syChain: the interrupt handlers. Only the vertical blank exists here: the applet's tick runs them (zchain_run) once a
 * frame, before it gives the game its slice. The game registers its ADX and vsync handlers and expects them each blank. */
#define CHAIN_MAX 24

struct chain {
    void (*func)(void *);
    void *arg;
    int used;
};

static struct chain chain[CHAIN_MAX];

void *syChainAddHandler(int event, void (*func)(void *), int priority, void *arg)
{
    int i;

    (void)event;
    (void)priority;
    for (i = 0; i < CHAIN_MAX; i++) {
        if (!chain[i].used) {
            chain[i].func = func;
            chain[i].arg = arg;
            chain[i].used = 1;
            return &chain[i];
        }
    }
    return 0;
}

void syChainDeleteHandler(void *handle)
{
    struct chain *c = (struct chain *)handle;

    if (c != 0) {
        c->used = 0;
    }
}

extern void zeebo_note(const char *what, unsigned value);

void zchain_run(void)
{
    int i;
    static int logged;
    for (i = 0; i < CHAIN_MAX; i++) {
        if (chain[i].used && chain[i].func != 0) {
            if (logged < 12) {
                logged++;
                zeebo_note("SA2G chain handler", (unsigned)chain[i].func);
            }
            chain[i].func(chain[i].arg);
        }
    }
}

/* The backup library (VMU saves), not there yet: every drive answers "no file, plenty of room" so that card_check passes, and the
 * rest of the buXxx calls are zero stubs (zstubs_hw.c). A Zeebo save goes to the file system in its own pass. */
long buInit(int capacity, int drives, void *work, void *cb)
{
    (void)capacity;
    (void)drives;
    (void)work;
    (void)cb;
    return 0;
}

/* pdGetPeripheralInfo was a zero stub returning NULL; pad.c:284, file_select.c:478/652/666, save.c:1536 and mcwarn.c:229 all
 * dereference the result (->type), reading whatever lives at address 0. A static all-zero record means "nothing plugged in" (no
 * controller/storage/vibration bits), the same answer the NULL read gave on zeebx, without the NULL dereference. To offer a save
 * card, set PDD_DEVTYPE_STORAGE (1 << 1) in .type for the sockets (drive_ports[], file_select.c:90) once buXxx is file-backed. */
const void *pdGetPeripheralInfo(unsigned port)
{
    static struct { unsigned type, reserved[3]; unsigned char is_root, area_code, connector_dir[2]; char product_name[32], license[64]; unsigned short stdby_pow, max_pow; } info;

    (void)port;
    return &info;
}

long buFindFirstFile(int drive, char *name)
{
    (void)drive;
    (void)name;
    return (long)0xffffff05; /* BUD_ERR_FILE_NOT_FOUND */
}

long buFindNextFile(int drive, char *name)
{
    return buFindFirstFile(drive, name);
}

long buGetDiskFree(int drive, int type)
{
    (void)drive;
    (void)type;
    return 0x7fff;
}

/* Kamui's vertex buffer, as far as the game's draws need it. The game writes each polygon's parameter words to the TA list it
 * has opened, at the address pCurrentPtr[list] holds, through the store queues (nj_km.h: SQ_ADDRESS lands in zeebo_sq_ring by the
 * address' offset). Here the five lists are consecutive stretches of fake addresses, sized by the percentages njInitVertexBuffer
 * asks for; kmRender hands the written ranges to the renderer (zeebo_ta_submit, once there is one), and kmFlipFrameBuffer
 * starts the lists over, as the DC's Kamui does when it swaps the buffer. */
#include <kamui.h>
#include "zquality.h"

#define TA_LISTS 5
#define TA_FAKE_BASE 0x30000000u
#define TA_RING_WORDS 0x100000u

static KMDWORD *ta_base[TA_LISTS];
static KMDWORD *ta_cursor[TA_LISTS];
static KMDWORD *ta_end[TA_LISTS];
static KMCURRENTLISTSTATE ta_state;
static KMDWORD ta_global[16];

extern void zeebo_ta_submit(KMDWORD *const *base, KMDWORD *const *cursor, int lists);

static void ta_rewind(void)
{
    int i;

    for (i = 0; i < TA_LISTS; i++) {
        ta_cursor[i] = ta_base[i];
    }
}

KMSTATUS kmSetSystemConfiguration(PKMSYSTEMCONFIGSTRUCT setup)
{
    unsigned words = setup->nVertexBufferSize;
    unsigned used = 0x400; /* the ring's first words stay free */
    int i;
    unsigned sz[TA_LISTS], fixed = 0, nobuf = 0, share;

    if (words > TA_RING_WORDS - used) {
        words = TA_RING_WORDS - used;
    }
    for (i = 0; i < TA_LISTS; i++) {
        sz[i] = (unsigned)(setup->fBufferSize[i] * (float)words / 100.0F);
        if (sz[i] > 0 && sz[i] < 0x1000) {
            nobuf++; /* a list given only njSystem's NOBUF_WORDS (100) has no buffer on the Dreamcast: its polygons go straight into
                      * the TA, whose FIFO takes any amount. Here it gets a share of what the other lists leave of the ring */
        } else {
            fixed += sz[i];
        }
    }
    share = 0;
    if (nobuf > 0 && used + fixed < TA_RING_WORDS) {
        share = (TA_RING_WORDS - used - fixed) / nobuf;
    }
    for (i = 0; i < TA_LISTS; i++) {
        unsigned n = sz[i];

        if (n > 0 && n < 0x1000 && share > 0) {
            n = share;
        }
        if (used + n > TA_RING_WORDS) {
            n = TA_RING_WORDS - used;
        }

        ta_base[i] = (KMDWORD *)(TA_FAKE_BASE + used * 4u);
        ta_end[i] = (KMDWORD *)(TA_FAKE_BASE + (used + n) * 4u);
        used += n;
    }
    ta_rewind();
    zeebo_note("SA2G TA config: buffer words", setup->nVertexBufferSize);
    for (i = 0; i < TA_LISTS; i++) {
        zeebo_note("  percent x1000", (unsigned)(setup->fBufferSize[i] * 1000.0F));
        zeebo_note("  words", (unsigned)(ta_end[i] - ta_base[i]));
    }
    if (setup->pBufferDesc != 0) {
        setup->pBufferDesc->pCurrentPtr = ta_cursor;
        setup->pBufferDesc->pGlobalParam = ta_global;
        setup->pBufferDesc->pCurrentListState = &ta_state;
        setup->pBufferDesc->ppBuffer = 0;
        setup->pBufferDesc->Reserved0 = 0x1f;
    }
    return 0;
}

KMSTATUS kmDiscardVertexBuffer(PKMVERTEXBUFFDESC desc)
{
    (void)desc;
    return 0;
}

KMSTATUS kmRender(void)
{
    static int frames;

    int i;
    static int reported;

    frames++;
    for (i = 0; i < TA_LISTS; i++) {
        if (ta_cursor[i] > ta_end[i] && reported < 6) {
            reported++;
            zeebo_note("SA2G TA list overflow, list", (unsigned)i);
            zeebo_note("  words written", (unsigned)(ta_cursor[i] - ta_base[i]));
            zeebo_note("  words reserved", (unsigned)(ta_end[i] - ta_base[i]));
            zeebo_note("  frame", (unsigned)frames);
        }
    }
    {
        unsigned t0 = zeebo_uptime_ms();
        zeebo_ta_submit(ta_base, ta_cursor, TA_LISTS);
        zp_acc[ZP_SUBMIT] += zeebo_uptime_ms() - t0;
        zp_acc[ZP_NSUB]++;
    }
    return 0;
}

KMSTATUS kmFlipFrameBuffer(void)
{
    ta_rewind();
    return 0;
}

/* Kamui's video memory, as the texture library meets it (kmtex_kamui_lib.c): 8 MB of RAM, a first-fit allocator over it, and the
 * registers as plain words. A surface's pSurface is its offset; the renderer (ta_zeebo.c) reads the texels from zeebo_vram by
 * the offset the polygon's texture word names. */
#include <kamui_internal.h>
#include <string.h>

#define VRAM_BYTES 0x600000u /* 6 MiB; high-water 3.9 MiB; kmiTXalloc fails with NOT_ENOUGH_MEMORY beyond */
#define VRAM_BLOCKS 3000
#define VRAM_ALIGN 32u

unsigned char zeebo_vram[VRAM_BYTES] __attribute__((aligned(32)));
unsigned zeebo_vram_serial; /* counts the writes into it, for the renderer's texture cache */

static struct vblock {
    unsigned off, size;
    int used;
} vblock[VRAM_BLOCKS];
static int vblocks;
static unsigned vregs[0x4000];

static void vram_init(void)
{
    if (vblocks == 0) {
        vblock[0].off = 0x1000; /* the first page stays free: offset 0 means no texture */
        vblock[0].size = VRAM_BYTES - 0x1000;
        vblock[0].used = 0;
        vblocks = 1;
    }
}

KMSTATUS kmiTXalloc(KMINT32 bytes, PKMSURFACEDESC surface)
{
    unsigned want = ((unsigned)bytes + VRAM_ALIGN - 1) & ~(VRAM_ALIGN - 1);
    int i, j;

    vram_init();
    for (i = 0; i < vblocks; i++) {
        if (!vblock[i].used && vblock[i].size >= want) {
            if (vblock[i].size > want && vblocks < VRAM_BLOCKS) {
                for (j = vblocks; j > i + 1; j--) {
                    vblock[j] = vblock[j - 1];
                }
                vblock[i + 1].off = vblock[i].off + want;
                vblock[i + 1].size = vblock[i].size - want;
                vblock[i + 1].used = 0;
                vblock[i].size = want;
                vblocks++;
            }
            vblock[i].used = 1;
            surface->pSurface = (KMDWORD *)vblock[i].off;
            return 0;
        }
    }
    {
        extern void zeebo_note(const char *, unsigned);
        static unsigned failed;

        if (failed++ < 8) {
            zeebo_note("SA2G vram alloc failed, bytes", want); /* the game gets NOT_ENOUGH_MEMORY */
        }
    }
    return 3; /* KMSTATUS_NOT_ENOUGH_MEMORY */
}

KMSTATUS kmiVQalloc(PKMSURFACEDESC surface)
{
    /* Small VQ: the SDK writes the codebook at +0 and the indices at +0x800 whatever the codebook's size, and the original
     * allocator packs 8 small textures per 0x1000 page to share that gap. A plain dwTextureSize block (512 for 32x32) makes
     * neighbours overwrite each other's codebook and indices, so the gap is reserved here too */
    return kmiTXalloc((KMINT32)surface->uSize.dwTextureSize + 0x800, surface);
}

KMSTATUS kmiABSalloc(KMINT32 bytes, PKMSURFACEDESC surface)
{
    return kmiTXalloc(bytes, surface);
}

KMSTATUS kmiFBfree(KMINT32 offset)
{
    int i;

    for (i = 0; i < vblocks; i++) {
        if (vblock[i].used && vblock[i].off == (unsigned)offset) {
            vblock[i].used = 0;
            if (i + 1 < vblocks && !vblock[i + 1].used) {
                vblock[i].size += vblock[i + 1].size;
                memmove(&vblock[i + 1], &vblock[i + 2], (size_t)(vblocks - i - 2) * sizeof vblock[0]);
                vblocks--;
            }
            if (i > 0 && !vblock[i - 1].used) {
                vblock[i - 1].size += vblock[i].size;
                memmove(&vblock[i], &vblock[i + 1], (size_t)(vblocks - i - 1) * sizeof vblock[0]);
                vblocks--;
            }
            return 0;
        }
    }
    return 0;
}

KMSTATUS kmiVQFBfree(PKMSURFACEDESC surface)
{
    return kmiFBfree((KMINT32)surface->pSurface);
}

KMSTATUS kmiFBgetfreemem(KMINT32 *first, KMINT32 *second, KMINT32 *vq, KMINT32 *total)
{
    unsigned free_bytes = 0, biggest = 0;
    int i;

    vram_init();
    for (i = 0; i < vblocks; i++) {
        if (!vblock[i].used) {
            free_bytes += vblock[i].size;
            if (vblock[i].size > biggest) {
                biggest = vblock[i].size;
            }
        }
    }
    if (first) {
        *first = (KMINT32)biggest;
    }
    if (second) {
        *second = (KMINT32)biggest;
    }
    if (vq) {
        *vq = (KMINT32)biggest;
    }
    if (total) {
        *total = (KMINT32)free_bytes;
    }
    return 0;
}

KMSTATUS kmiFBGarbageCollect(void)
{
    return 0;
}

KMSTATUS kmiFBSortQueue(void)
{
    return 0;
}

KMINT32 kmiCopyToFrameBuffer(KMDWORD offset, KMDWORD *source, KMDWORD size)
{
    if (offset < VRAM_BYTES && size <= VRAM_BYTES - offset) {
        memcpy(&zeebo_vram[offset], source, size);
        zeebo_vram_serial++;
    }
    return 0;
}

KMINT32 kmiCopyFromFrameBuffer(KMDWORD *destination, KMDWORD offset, KMDWORD size)
{
    if (offset < VRAM_BYTES && size <= VRAM_BYTES - offset) {
        memcpy(destination, &zeebo_vram[offset], size);
    }
    return 0;
}

KMINT32 kmiCopyFromPVRMemory(void *destination, void *source, KMDWORD size)
{
    memcpy(destination, source, size);
    return 0;
}

void kmiDefaultInterruptHandler(KMINT32 slot)
{
    (void)slot;
}

KMINT32 kmiWaitForFinishDMA(KMI_DMA_HANDLE handle)
{
    (void)handle;
    return 0;
}

KMUINT32 kmiDMAtoTARequest(KMDWORD target, const KMDWORD *source, KMUINT32 size, KMDWORD flags, KMI_DMA_HANDLE **handle)
{
    (void)target;
    (void)source;
    (void)size;
    (void)flags;
    (void)handle;
    return 0;
}

KMINT32 kmiWriteRegister(KMDWORD reg, KMDWORD value)
{
    vregs[(reg >> 2) & 0x3fff] = value;
    return 0;
}

KMDWORD kmiReadRegister(KMDWORD reg)
{
    return vregs[(reg >> 2) & 0x3fff];
}
