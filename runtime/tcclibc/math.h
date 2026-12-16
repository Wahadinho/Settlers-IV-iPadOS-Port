#ifndef S2R_MATH_H
#define S2R_MATH_H
double floor(double), ceil(double), trunc(double), nearbyint(double);
double fabs(double), sqrt(double), sin(double), cos(double), tan(double);
double atan2(double, double), exp2(double), log2(double), remainder(double, double);
double frexp(double, int *), ldexp(double, int), scalbn(double, int);
int ilogb(double);
float floorf(float), fabsf(float), sqrtf(float), fminf(float, float), fmaxf(float, float);
long lroundf(float);

/* classification in plain C, as TinyCC has no builtins */
#define NAN (0.0F / 0.0F)
#define INFINITY 1e500
#define FP_NAN 0
#define FP_INFINITE 1
#define FP_ZERO 2
#define FP_SUBNORMAL 3
#define FP_NORMAL 4
static inline unsigned long long s2r_dbits(double x)
{
    union { double d; unsigned long long u; } v;
    v.d = x;
    return v.u;
}
static inline int s2r_fpclassify(double x)
{
    unsigned long long u = s2r_dbits(x);
    unsigned e = (unsigned)(u >> 52) & 0x7ff;
    unsigned long long m = u & 0xfffffffffffffull;
    if (e == 0x7ff) return m ? FP_NAN : FP_INFINITE;
    if (e == 0) return m ? FP_SUBNORMAL : FP_ZERO;
    return FP_NORMAL;
}
#define fpclassify(x) s2r_fpclassify((double)(x))
#define isnan(x) (fpclassify(x) == FP_NAN)
#define isinf(x) (fpclassify(x) == FP_INFINITE)
#define signbit(x) ((int)(s2r_dbits((double)(x)) >> 63))
#endif
