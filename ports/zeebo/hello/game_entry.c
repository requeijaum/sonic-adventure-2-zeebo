/* the game inside the applet: the game's main is an endless loop that waits for the vertical blank, and BREW calls the
 * applet from its event loop. main runs in a fiber of its own; the applet's timer tick switches to it, and the waits
 * (zeebo_game_yield) switch back. hello.c calls sa2g_start and sa2g_step when they are linked in. */
#include "AEEStdLib.h"

typedef struct { void *sp; void *data; } fbr_rec;
void zeebo_rebase_all(void);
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

void zeebo_note(const char *what, unsigned value);

void zeebo_game_yield(void)
{
    static unsigned yields;

    if ((++yields % 30) == 0) {
        extern char zovl_prog[], zovl_area[];
        const unsigned *sp = (const unsigned *)__builtin_frame_address(0);
        int i, found = 0;

        zeebo_note("SA2G yield from", (unsigned)__builtin_return_address(0));
        for (i = 0; i < 1024 && found < 6; i++) {
            unsigned v = sp[i];

            if ((v >= (unsigned)zovl_prog && v < (unsigned)zovl_prog + 0x370000u) ||
                (v >= (unsigned)zovl_area && v < (unsigned)zovl_area + 0x1e0000u)) {
                zeebo_note("SA2G overlay return", v - ((v >= (unsigned)zovl_area) ? (unsigned)zovl_area : (unsigned)zovl_prog));
                found++;
            } else if (v >= 0x20000 && v < 0x225000u && (v & 3) == 0 && found < 6) {
                zeebo_note("SA2G text return", v);
                found++;
            }
        }
    }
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

/* BREW's heap for what the game's own (4 MB) does not hold: the programs' data snapshots */
void *zeebo_malloc(unsigned bytes)
{
    return MALLOC(bytes);
}
