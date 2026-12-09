/* The store queues' stand-in: what the game writes to SQ_ADDRESS() lands here (nj_km.h). 256 KB, a ring by address; the TA's
 * parameter stream is in it, for the renderer to read once there is one. QACR0/1 as plain words. */
unsigned zeebo_qacr[2];
unsigned zeebo_sq_ring[0x10000] __attribute__((aligned(32)));
