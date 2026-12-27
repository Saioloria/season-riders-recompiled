#ifndef SR_BARE_MATH_H
#define SR_BARE_MATH_H

#define NAN __builtin_nanf("")
#define INFINITY __builtin_inff()
#define HUGE_VAL __builtin_huge_val()
#define isnan(x) __builtin_isnan(x)
#define isinf(x) __builtin_isinf_sign(x)
#define isfinite(x) __builtin_isfinite(x)
#define signbit(x) __builtin_signbit(x)

double atan2(double y, double x);
double ceil(double x);
double cos(double x);
double exp2(double x);
double fabs(double x);
double floor(double x);
double fmod(double x, double y);
double frexp(double x, int *power);
double ldexp(double x, int power);
double log2(double x);
double nearbyint(double x);
double pow(double x, double y);
double rint(double x);
double sin(double x);
double sqrt(double x);
double tan(double x);
double trunc(double x);

#endif
