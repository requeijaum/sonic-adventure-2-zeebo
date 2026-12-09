/* sqrtf, sinf and cosf for the Zeebo, where a BREW module has no libm. SH4ZAM's software back end calls them. Plain
 * single-precision arithmetic, no table: sqrtf is Newton's iteration from the exponent halved, within 1 ulp (measured, denormals included); sinf and cosf reduce to [-pi/4, pi/4] by quadrants (Cody-Waite, three
 * constants, as cephes has them) and take a Taylor polynomial, measured 2 ulps at most (absolute 9e-8) for |x| up to 5190, and the reduction loses digits beyond that. ports/zeebo/tests/libm_test.c
 * measures it against the host's libm. */

float sqrtf(float x)
{
    union { float f; unsigned u; } c;
    float y;

    if (!(x > 0.0F)) {
        return x == 0.0F ? x : (x - x) / (x - x);
    }
    c.f = x;
    if ((c.u & 0x7F800000u) == 0x7F800000u) {
        return x;
    }
    /* fast: x * rsqrt(x), integer seed plus three divide-free Newton steps, then one Heron correction so that squares
     * of exact floats come back exact; denormals are scaled by 2^48 (result by 2^-24) */
    {
        float k = 1.0F, h, r;

        if (c.u < 0x00800000u) {
            x *= 281474976710656.0F;
            c.f = x;
            k = 5.9604645e-08F;
        }
        h = 0.5F * x;
        c.u = 0x5F375A86u - (c.u >> 1);
        y = c.f;
        y = y * (1.5F - h * y * y);
        y = y * (1.5F - h * y * y);
        y = y * (1.5F - h * y * y);
        r = x * y;
        r = r + (x - r * r) * (0.5F * y);
        return r * k;
    }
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
