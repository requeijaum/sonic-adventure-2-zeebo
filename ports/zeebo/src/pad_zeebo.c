/* The pad: what the game reads through pdGetPeripheral. The applet (hello.c) hands the keys it gets as Shinobi button bits
 * (zpad_key); the peripheral server (pdExecPeripheralServer, once a frame) turns the held and latched bits into on/off/press/release
 * as the Dreamcast's would. Only port A0 has a controller. */
#include <shinobi.h>

static PDS_PERIPHERAL pad;
static PDS_PERIPHERAL empty[4];
static unsigned held, latched, tap, tap_ttl;
static unsigned hid_bits;
static int hid_axes[4];

/* the Z-Pad through IHID, once a frame (hello.c): buttons as PDD_DGT_* bits and both sticks, -128 to 127 */
void zpad_hid(unsigned bits, int lx, int ly, int rx, int ry)
{
    if (bits != hid_bits) {
        extern void zeebo_note(const char *, unsigned);

        zeebo_note("SA2G hid bits", bits);
    }
    hid_bits = bits;
    hid_axes[0] = lx;
    hid_axes[1] = ly;
    hid_axes[2] = rx;
    hid_axes[3] = ry;
}

/* the applet's key events: bits are PDD_DGT_*. A press is latched so a tap shorter than a frame still reaches the game */
void zpad_key(int down, unsigned bits)
{
    if (down) {
        /* zeebx (and the Zeebo's shell) send EVT_KEY and no EVT_KEY_RELEASE for a key: the press is held a few frames, as a tap is */
        tap |= bits;
        tap_ttl = 4;
        held |= bits;
        latched |= bits;
    } else {
        held &= ~bits;
    }
}

void pdInitPeripheral(Sint32 logic, void *recvbuf, void *sendbuf)
{
    int i;

    (void)logic;
    (void)recvbuf;
    (void)sendbuf;
    held = latched = 0;
    pad.id = PDD_DEVTYPE_CONTROLLER;
    /* the game reads a port only when its support holds the pad's buttons and axes (src/system/pad.c): all of them */
    pad.support = ~0u;
    pad.old = pad.on = pad.press = pad.release = 0;
    pad.off = ~0u;
    for (i = 0; i < 4; i++) {
        empty[i].off = ~0u;
    }
}

void pdExecPeripheralServer(void)
{
    static unsigned calls;

    if (++calls == 1 || calls % 500 == 0) {
        extern void zeebo_note(const char *, unsigned);

        zeebo_note("SA2G pdExecPeripheralServer call", calls);
    }
    unsigned now;

    if (tap_ttl && --tap_ttl == 0) {
        held &= ~tap;
        tap = 0;
    }
    now = held | latched | hid_bits;


    latched = 0;
    pad.l = (hid_bits & (1u << 17)) ? 255 : 0;
    pad.r = (hid_bits & (1u << 16)) ? 255 : 0;
    pad.x1 = (Sint16)hid_axes[0];
    pad.y1 = (Sint16)hid_axes[1];
    pad.x2 = (Sint16)hid_axes[2];
    /* no analog from the applet's keys: the d-pad keys drive the left stick (the player reads x1/y1, not the d-pad bits) */
    if (pad.x1 == 0 && pad.y1 == 0) {
        pad.x1 = (now & (1u << 7)) ? 127 : ((now & (1u << 6)) ? -128 : 0);
        pad.y1 = (now & (1u << 5)) ? 127 : ((now & (1u << 4)) ? -128 : 0);
    }
    pad.y2 = (Sint16)hid_axes[3];
    /* The game calls this more than once a frame (frame_wait, frame_wait_step) and reads the pad after the last: an edge seen by the
     * first call would be gone by then. So a press stays until the next frame is rendered (zeebo_ta_frames moves), and so does a release */
    {
        extern unsigned zeebo_ta_frames;
        static unsigned edge_frame, edge_press, edge_release;
        unsigned edge = now & ~pad.old, gone = pad.old & ~now;

        if (zeebo_ta_frames != edge_frame) {
            edge_press = edge_release = 0;
        }
        if (edge || gone) {
            edge_frame = zeebo_ta_frames;
        }
        edge_press |= edge;
        edge_release |= gone;
        pad.press = edge_press;
        pad.release = edge_release;
    }
    if (pad.press) {
        extern void zeebo_note(const char *, unsigned);

        zeebo_note("SA2G pad press", pad.press);
    }
    pad.on = now;
    pad.off = ~now;
    pad.old = now;
}

const PDS_PERIPHERAL *pdGetPeripheral(Uint32 port)
{
    if (port == PDD_PORT_A0) {
        return &pad;
    }
    return port < 4 ? &empty[port] : (const PDS_PERIPHERAL *)0;
}

Sint32 pdGetPeripheralError(Uint32 port)
{
    (void)port;
    return 0;
}
