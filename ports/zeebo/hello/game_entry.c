/* the game inside the applet: the game's main is an endless loop that waits for the vertical blank, and BREW calls the
 * applet from its event loop. main runs in a fiber of its own; the applet's timer tick switches to it, and the waits
 * (zeebo_game_yield) switch back. hello.c calls sa2g_start and sa2g_step when they are linked in. */
#include "AEEStdLib.h"

typedef struct { void *sp; void *data; } fbr_rec;
extern unsigned char *zeebo_ram;
void zeebo_rebase_all(void);
#define RAM_BYTES 0x1000000
int syFbrInit(void *work, int n);
fbr_rec *syFbrConvertThreadToFiber(void *data);
fbr_rec *syFbrCreateFiber(void *stack, unsigned size, void (*func)(void *), void *arg);
void syFbrSwitchToFiber(fbr_rec *fbr);
extern void main(void);

#define GAME_STACK 0x100000
static fbr_rec fbr_table[4];
static unsigned char game_stack[GAME_STACK] __attribute__((aligned(8)));
static fbr_rec *fbr_applet;
static fbr_rec *fbr_game;
int sa2g_running;

static void game_body(void *arg)
{
    (void)arg;
    main();
    for (;;) {
        sa2g_running = 0;
        syFbrSwitchToFiber(fbr_applet);
    }
}

int sa2g_start(void)
{
    /* the DC's 16 MB of RAM: from BREW's heap, so that its addresses sit above 0x0c000000 as the game expects (zeebo_prelude.h) */
    unsigned char *raw = (unsigned char *)MALLOC(RAM_BYTES + 32);

    if (!raw) {
        return 3;
    }
    MEMSET(raw, 0, RAM_BYTES + 32);
    zeebo_ram = (unsigned char *)(((unsigned long)raw + 31) & ~31ul);
    zeebo_rebase_all();
    if (syFbrInit(fbr_table, 4) != 0) {
        return 1;
    }
    fbr_applet = syFbrConvertThreadToFiber(0);
    fbr_game = syFbrCreateFiber(game_stack, GAME_STACK, game_body, 0);
    if (!fbr_applet || !fbr_game) {
        return 2;
    }
    sa2g_running = 1;
    return 0;
}

/* one slice of the game: from the applet's tick to the game's next wait */
void sa2g_step(void)
{
    if (sa2g_running) {
        syFbrSwitchToFiber(fbr_game);
    }
}

extern unsigned zeebo_polls;

void zeebo_game_yield(void)
{
    zeebo_polls = 0;
    syFbrSwitchToFiber(fbr_applet);
}

/* the clock shinobi_zeebo.c's syTmr counts from */
unsigned zeebo_uptime_ms(void)
{
    return (unsigned)GETUPTIMEMS();
}

void zeebo_note(const char *what, unsigned value)
{
    DBGPRINTF("%s %x", what, (int)value);
}

/* the game's own stop (port_stop): where it can not go on, and why */
void zeebo_log_stop(const char *what, const char *name, unsigned number)
{
    DBGPRINTF("SA2G STOP %s", what ? what : "?");
    DBGPRINTF("SA2G STOP name %s", name ? name : "?");
    DBGPRINTF("SA2G STOP number %x", (int)number);
}
