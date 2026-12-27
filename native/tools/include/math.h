/* (stddef.h says what these are) */
#ifndef DKR_TOOLS_MATH_H
#define DKR_TOOLS_MATH_H
#define M_PI 3.14159265358979323846
double sqrt(double), sin(double), cos(double), pow(double, double), floor(double), ceil(double), fabs(double),
    exp(double), exp2(double), log(double), log2(double), log10(double), rint(double), round(double), frexp(double, int *), ldexp(double, int), fmod(double, double), atan2(double, double), tan(double);
float sqrtf(float), sinf(float), cosf(float), powf(float, float), floorf(float), ceilf(float), fabsf(float),
    expf(float), exp2f(float), logf(float), log2f(float), log10f(float), rintf(float), roundf(float), fmodf(float, float), atan2f(float, float), tanf(float);
long lrintf(float), lrint(double);
#define signbit(x) __builtin_signbit(x)
#define isnan(x) __builtin_isnan(x)
#define isinf(x) __builtin_isinf(x)
#define isfinite(x) __builtin_isfinite(x)
#endif
