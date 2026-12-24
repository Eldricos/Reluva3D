/*
 * What musl's maths needs of its src/internal/libm.h (MIT, see LICENSE),
 * adapted for Reluva: see README.md. Included ahead of every file of
 * math/ (CMakeLists.txt), for the names to be changed in all of them.
 */
#ifndef RELUVA_MUSL_LIBM_H
#define RELUVA_MUSL_LIBM_H

#include <float.h>
#include <math.h>
#include <stdint.h>

/* Not in every <math.h>: Visual Studio's has it only when asked. */
#ifndef M_PI_2
#define M_PI_2 1.57079632679489661923
#endif

/* The names, after <math.h> has declared the system's. */
#undef sin
#define sin reluva_musl_sin
#undef sinf
#define sinf reluva_musl_sinf
#undef cos
#define cos reluva_musl_cos
#undef cosf
#define cosf reluva_musl_cosf
#undef tan
#define tan reluva_musl_tan
#undef tanf
#define tanf reluva_musl_tanf
#undef asin
#define asin reluva_musl_asin
#undef asinf
#define asinf reluva_musl_asinf
#undef acos
#define acos reluva_musl_acos
#undef acosf
#define acosf reluva_musl_acosf
#undef atan
#define atan reluva_musl_atan
#undef atanf
#define atanf reluva_musl_atanf
#undef atan2
#define atan2 reluva_musl_atan2
#undef atan2f
#define atan2f reluva_musl_atan2f
#undef exp
#define exp reluva_musl_exp
#undef expf
#define expf reluva_musl_expf
#undef exp2
#define exp2 reluva_musl_exp2
#undef exp2f
#define exp2f reluva_musl_exp2f
#undef log
#define log reluva_musl_log
#undef logf
#define logf reluva_musl_logf
#undef log2
#define log2 reluva_musl_log2
#undef log2f
#define log2f reluva_musl_log2f
#undef log10
#define log10 reluva_musl_log10
#undef log10f
#define log10f reluva_musl_log10f
#undef log1p
#define log1p reluva_musl_log1p
#undef log1pf
#define log1pf reluva_musl_log1pf
#undef pow
#define pow reluva_musl_pow
#undef powf
#define powf reluva_musl_powf
#undef hypot
#define hypot reluva_musl_hypot
#undef hypotf
#define hypotf reluva_musl_hypotf
#undef cosh
#define cosh reluva_musl_cosh
#undef coshf
#define coshf reluva_musl_coshf
#undef sinh
#define sinh reluva_musl_sinh
#undef sinhf
#define sinhf reluva_musl_sinhf
#undef tanh
#define tanh reluva_musl_tanh
#undef tanhf
#define tanhf reluva_musl_tanhf
#undef expm1
#define expm1 reluva_musl_expm1
#undef expm1f
#define expm1f reluva_musl_expm1f
#undef __expo2
#define __expo2 reluva_musl_expo2
#undef __expo2f
#define __expo2f reluva_musl_expo2f
#undef scalbn
#define scalbn reluva_musl_scalbn
#undef __sin
#define __sin reluva_musl_sin_kernel
#undef __cos
#define __cos reluva_musl_cos_kernel
#undef __tan
#define __tan reluva_musl_tan_kernel
#undef __sindf
#define __sindf reluva_musl_sindf
#undef __cosdf
#define __cosdf reluva_musl_cosdf
#undef __tandf
#define __tandf reluva_musl_tandf
#undef __rem_pio2
#define __rem_pio2 reluva_musl_rem_pio2
#undef __rem_pio2f
#define __rem_pio2f reluva_musl_rem_pio2f
#undef __rem_pio2_large
#define __rem_pio2_large reluva_musl_rem_pio2_large
#undef __math_divzero
#define __math_divzero reluva_musl_math_divzero
#undef __math_divzerof
#define __math_divzerof reluva_musl_math_divzerof
#undef __math_invalid
#define __math_invalid reluva_musl_math_invalid
#undef __math_invalidf
#define __math_invalidf reluva_musl_math_invalidf
#undef __math_oflow
#define __math_oflow reluva_musl_math_oflow
#undef __math_oflowf
#define __math_oflowf reluva_musl_math_oflowf
#undef __math_uflow
#define __math_uflow reluva_musl_math_uflow
#undef __math_uflowf
#define __math_uflowf reluva_musl_math_uflowf
#undef __math_xflow
#define __math_xflow reluva_musl_math_xflow
#undef __math_xflowf
#define __math_xflowf reluva_musl_math_xflowf
#undef __exp_data
#define __exp_data reluva_musl_exp_data
#undef __pow_log_data
#define __pow_log_data reluva_musl_pow_log_data
#undef __log_data
#define __log_data reluva_musl_log_data
#undef __log2_data
#define __log2_data reluva_musl_log2_data
#undef __exp2f_data
#define __exp2f_data reluva_musl_exp2f_data
#undef __powf_log2_data
#define __powf_log2_data reluva_musl_powf_log2_data
#undef __logf_data
#define __logf_data reluva_musl_logf_data
#undef __log2f_data
#define __log2f_data reluva_musl_log2f_data

/* A fused multiply-add rounds once where the plain code rounds twice, and
   only some processors have one: the plain code everywhere. */
#undef __FP_FAST_FMA
#undef __FP_FAST_FMAF
#define __FP_FAST_FMA 0
#define __FP_FAST_FMAF 0

#if FLT_EVAL_METHOD != 0
#error "Sums carried at more than their type's precision would round differently"
#endif

#ifndef hidden
#define hidden
#endif

#define WANT_ROUNDING 1
#define WANT_SNAN 0
#define issignalingf_inline(x) 0
#define issignaling_inline(x) 0
#define TOINT_INTRINSICS 0

#ifdef __GNUC__
#define predict_true(x) __builtin_expect(!!(x), 1)
#define predict_false(x) __builtin_expect(x, 0)
#else
#define predict_true(x) (x)
#define predict_false(x) (x)
#endif

static inline float eval_as_float(float x)
{
	return x;
}

static inline double eval_as_double(double x)
{
	return x;
}

static inline float fp_barrierf(float x)
{
	volatile float y = x;
	return y;
}

static inline double fp_barrier(double x)
{
	volatile double y = x;
	return y;
}

/* Only for the floating-point flags, which nothing in Reluva reads. */
#define fp_force_evalf(x) ((void)(x))
#define fp_force_eval(x) ((void)(x))
#define FORCE_EVAL(x) ((void)(x))

#define asuint(f) ((union{float _f; uint32_t _i;}){f})._i
#define asfloat(i) ((union{uint32_t _i; float _f;}){i})._f
#define asuint64(f) ((union{double _f; uint64_t _i;}){f})._i
#define asdouble(i) ((union{uint64_t _i; double _f;}){i})._f

#define EXTRACT_WORDS(hi,lo,d)                    \
do {                                              \
  uint64_t __u = asuint64(d);                     \
  (hi) = __u >> 32;                               \
  (lo) = (uint32_t)__u;                           \
} while (0)

#define GET_HIGH_WORD(hi,d) do { (hi) = asuint64(d) >> 32; } while (0)
#define GET_LOW_WORD(lo,d) do { (lo) = (uint32_t)asuint64(d); } while (0)
#define INSERT_WORDS(d,hi,lo) do { (d) = asdouble(((uint64_t)(hi)<<32) | (uint32_t)(lo)); } while (0)
#define SET_HIGH_WORD(d,hi) INSERT_WORDS(d, hi, (uint32_t)asuint64(d))
#define SET_LOW_WORD(d,lo) INSERT_WORDS(d, asuint64(d)>>32, lo)
#define GET_FLOAT_WORD(w,d) do { (w) = asuint(d); } while (0)
#define SET_FLOAT_WORD(d,w) do { (d) = asfloat(w); } while (0)

double sin(double);
float sinf(float);
double cos(double);
float cosf(float);
double tan(double);
float tanf(float);
double asin(double);
float asinf(float);
double acos(double);
float acosf(float);
double atan(double);
float atanf(float);
double atan2(double, double);
float atan2f(float, float);
double exp(double);
float expf(float);
double exp2(double);
float exp2f(float);
double log(double);
float logf(float);
double log2(double);
float log2f(float);
double log10(double);
float log10f(float);
double log1p(double);
float log1pf(float);
double pow(double, double);
float powf(float, float);
double hypot(double, double);
float hypotf(float, float);
double cosh(double);
float coshf(float);
double sinh(double);
float sinhf(float);
double tanh(double);
float tanhf(float);
double expm1(double);
float expm1f(float);
double scalbn(double, int);

int __rem_pio2_large(double*,double*,int,int,int);
int __rem_pio2(double,double*);
double __sin(double,double,int);
double __cos(double,double);
double __tan(double,double,int);
int __rem_pio2f(float,double*);
float __sindf(double);
float __cosdf(double);
float __tandf(double,int);

float __math_xflowf(uint32_t, float);
float __math_uflowf(uint32_t);
float __math_oflowf(uint32_t);
float __math_divzerof(uint32_t);
float __math_invalidf(float);
double __math_xflow(uint32_t, double);
double __math_uflow(uint32_t);
double __math_oflow(uint32_t);
double __math_divzero(uint32_t);
double __math_invalid(double);

double __expo2(double, double);
float __expo2f(float, float);

#endif
