/*
 * The maths functions built from math/ (see README.md), named reluva_musl_...
 * as libm.h renames them.
 */
#ifndef RELUVA_MUSL_MATHS_H
#define RELUVA_MUSL_MATHS_H

#ifdef __cplusplus
extern "C" {
#endif

double reluva_musl_sin(double x);
float reluva_musl_sinf(float x);
double reluva_musl_cos(double x);
float reluva_musl_cosf(float x);
double reluva_musl_tan(double x);
float reluva_musl_tanf(float x);
double reluva_musl_asin(double x);
float reluva_musl_asinf(float x);
double reluva_musl_acos(double x);
float reluva_musl_acosf(float x);
double reluva_musl_atan(double x);
float reluva_musl_atanf(float x);
double reluva_musl_atan2(double y, double x);
float reluva_musl_atan2f(float y, float x);
double reluva_musl_exp(double x);
float reluva_musl_expf(float x);
double reluva_musl_exp2(double x);
float reluva_musl_exp2f(float x);
double reluva_musl_log(double x);
float reluva_musl_logf(float x);
double reluva_musl_log2(double x);
float reluva_musl_log2f(float x);
double reluva_musl_log10(double x);
float reluva_musl_log10f(float x);
double reluva_musl_log1p(double x);
float reluva_musl_log1pf(float x);
double reluva_musl_cosh(double x);
float reluva_musl_coshf(float x);
double reluva_musl_sinh(double x);
float reluva_musl_sinhf(float x);
double reluva_musl_tanh(double x);
float reluva_musl_tanhf(float x);
double reluva_musl_pow(double x, double y);
float reluva_musl_powf(float x, float y);
double reluva_musl_hypot(double x, double y);
float reluva_musl_hypotf(float x, float y);

#ifdef __cplusplus
}
#endif

#endif
