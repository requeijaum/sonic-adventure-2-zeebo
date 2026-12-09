/* sqrtf, sinf and cosf for the Zeebo, where a BREW module has no libm. SH4ZAM's software back end calls them. Plain
 * single-precision arithmetic, no table: sqrtf is Newton's iteration from the exponent halved, within 1 ulp (measured); sinf and cosf reduce to [-pi/4, pi/4] by quadrants (Cody-Waite, three
 * constants, as cephes has them) and take a Taylor polynomial, measured 2 ulps at most (absolute 9e-8) for |x| up to 5190, and the reduction loses digits beyond that. ports/zeebo/tests/libm_test.c
 * measures it against the host's libm. */

float sqrtf(float x)
{
    union { float f; unsigned u; } c;
    float y;
    int i;

    if (!(x > 0.0F)) {
        return x == 0.0F ? x : (x - x) / (x - x);
    }
    c.f = x;
    if ((c.u & 0x7F800000u) == 0x7F800000u) {
        return x;
    }
    c.u = (c.u >> 1) + 0x1FBD1DF5u;
    y = c.f;
    for (i = 0; i < 4; i++) {
        y = 0.5F * (y + x / y);
    }
    /* settle the last bit: y is within 1 ulp, so test its neighbours' squares */
    c.f = y;
    {
        unsigned u = c.u;
        float lo;
        float hi;

        c.u = u - 1;
        lo = c.f;
        c.u = u + 1;
        hi = c.f;
        {
            float e0 = y * y - x;
            float el = lo * lo - x;
            float eh = hi * hi - x;

            e0 = e0 < 0.0F ? -e0 : e0;
            el = el < 0.0F ? -el : el;
            eh = eh < 0.0F ? -eh : eh;
            if (el < e0 && el <= eh) {
                return lo;
            }
            if (eh < e0) {
                return hi;
            }
        }
    }
    return y;
}

/* sin and cos on [-pi/4, pi/4]: the Taylor series cut at degree 9 and 8 */
static float sin_k(float x)
{
    float z = x * x;

    return x + x * z * (-0.16666667F + z * (0.0083333310F + z * (-0.00019839334F + z * 2.7557314e-06F)));
}

static float cos_k(float x)
{
    float z = x * x;

    return 1.0F - 0.5F * z + z * z * (0.041666668F + z * (-0.0013888889F + z * (2.4801587e-05F + z * -2.7557314e-07F)));
}

/* x reduced to r in [-pi/4, pi/4] with the quadrant q (mod 4) of x * 2/pi */
static float reduce(float x, int *q)
{
    float t = x * 0.63661977F;
    int n = (int)(t + (t < 0.0F ? -0.5F : 0.5F));
    float r = x - (float)n * 1.5703125F;

    r = r - (float)n * 4.8375130e-04F;
    r = r - (float)n * 7.5497900e-08F;
    *q = n & 3;
    return r;
}

float sinf(float x)
{
    int q;
    float r = reduce(x, &q);

    switch (q) {
    case 0:
        return sin_k(r);
    case 1:
        return cos_k(r);
    case 2:
        return -sin_k(r);
    default:
        return -cos_k(r);
    }
}

float cosf(float x)
{
    int q;
    float r = reduce(x, &q);

    switch (q) {
    case 0:
        return cos_k(r);
    case 1:
        return -sin_k(r);
    case 2:
        return -cos_k(r);
    default:
        return sin_k(r);
    }
}

/* modff: the fraction, and the integer part (both with x's sign) through ip. exact: the integer part is x with the
 * fraction bits cleared. a NaN or an infinity has no fraction */
float modff(float x, float *ip)
{
    union { float f; unsigned u; } v;
    int e;

    v.f = x;
    e = (int)((v.u >> 23) & 0xFF) - 127;
    if (e >= 23) {
        *ip = x;
        if (e == 128 && (v.u & 0x7FFFFF) != 0) {
            return x; /* NaN */
        }
        v.u &= 0x80000000u;
        return v.f;
    }
    if (e < 0) {
        v.u &= 0x80000000u;
        *ip = v.f;
        return x;
    }
    v.u &= ~(0x7FFFFFu >> e);
    *ip = v.f;
    return x - v.f;
}

float fabsf(float x)
{
    union { float f; unsigned u; } v;

    v.f = x;
    v.u &= 0x7FFFFFFFu;
    return v.f;
}
