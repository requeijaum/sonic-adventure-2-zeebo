/* The store queues' stand-in: what the game writes to SQ_ADDRESS() lands here (nj_km.h). 4 MB, a ring by address; the TA's
 * parameter stream is in it, for the renderer to read (kamui_zeebo.c hands it the lists). QACR0/1 as plain words. */
unsigned zeebo_qacr[2];
unsigned zeebo_sq_ring[0x100000] __attribute__((aligned(32)));
