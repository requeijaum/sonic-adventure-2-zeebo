/* The operations under test, shared by the guest and the host drivers.
 *   X(name, kind): kind says how the result is canonicalised before hashing/comparing:
 *     F  float bits, every NaN -> 0x7FC00000          B  boolean (r != 0)          V  full 32-bit value
 *     FL (Z,C) flags of the status-returning compares (Z<<1|C, plus 0x100: the registers were preserved)  */
#define SF_OPS(X) \
    X(add, F) X(sub, F) X(rsub, F) X(mul, F) X(div, F) \
    X(fcmplt, B) X(fcmple, B) X(fcmpgt, B) X(fcmpge, B) X(fcmpeq, B) \
    X(ltsf2, B) X(lesf2, B) X(gtsf2, B) X(gesf2, B) X(eqsf2, B) X(nesf2, B) X(cmpsf2, V) \
    X(cfcmple, L) X(cfcmpeq, L) X(cfrcmple, L) \
    X(i2f, F) X(ui2f, F) X(l2f, F) X(ul2f, F) X(f2iz, V)

enum {
#define X(n, k) OP_##n,
    SF_OPS(X)
#undef X
    OP_COUNT
};
static const char *const sf_opname[] = {
#define X(n, k) #n,
    SF_OPS(X)
#undef X
};
static const char sf_opkind[] = {
#define X(n, k) #k[0],
    SF_OPS(X)
#undef X
};
static inline uint32_t sf_canon_F(uint32_t r) { return ((r & 0x7FFFFFFFu) > 0x7F800000u) ? 0x7FC00000u : r; }
static inline uint32_t sf_mix(uint32_t h, uint32_t r) { h = (h ^ r) * 0x9E3779B1u; return h ^ (h >> 15); }
