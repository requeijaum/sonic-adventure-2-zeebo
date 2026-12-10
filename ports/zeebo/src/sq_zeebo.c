/* The store queues' stand-in: what the game writes to SQ_ADDRESS() lands here (nj_km.h). 4 MB, a ring by address; the TA's
 * parameter stream is in it, for the renderer to read (kamui_zeebo.c hands it the lists). QACR0/1 as plain words. */
unsigned zeebo_qacr[2];
unsigned zeebo_sq_ring[0x100000] __attribute__((aligned(32)));

/* SQ_ADDRESS(): the ring word for an address, and (a debugging aid) who asked, per 8-word row, so a row in the TA stream can be traced
 * back to the call that started writing at or before it */
#ifdef ZEEBO_SQ_OWNER /* debug only: 1 MiB of bss, off by default (ta_zeebo.c's bad-row trace uses it) */
const char *zeebo_sq_owner_file[0x20000];
int zeebo_sq_owner_line[0x20000];
#endif

unsigned *zeebo_sq_address(unsigned address, const char *file, int line)
{
    unsigned w = ((address & 0x03ffffff) >> 2) & 0xFFFFF;

#ifdef ZEEBO_SQ_OWNER
    zeebo_sq_owner_file[w >> 3] = file;
    zeebo_sq_owner_line[w >> 3] = line;
#else
    (void)file;
    (void)line;
#endif
    return &zeebo_sq_ring[w];
}
