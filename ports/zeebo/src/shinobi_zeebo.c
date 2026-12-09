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
