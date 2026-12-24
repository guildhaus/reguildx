/* The port's deterministic math (src/zig/dmath/dmath.zig): every C unit of the game includes this first (build.zig's
   C flags, -include), so that its sin, cos, ... are code compiled into the exe and give the same bits on every
   machine of a network game. Windows' C runtime, a DLL, need not: it picks its code by the CPU and changes with the
   Windows version (docs/zig-server.md, Foundations: deterministic math).
   - Mapped to dm_*: the rounding functions the game calls (sin, cos, atan2, acos, log10) and their kin that
     dmath.zig has (tan, atan, sinf, cosf, tanf); and lrintf, whose result depends on the rounding mode.
   - The C runtime's: the exact functions (sqrt, fabs, fmod, floor, ceil, trunc, round, modf, frexp, ldexp), whose
     result every correct library gives alike.
   - A compile error: the other rounding functions, which dmath.zig does not have yet. Presentation that needs one
     names the runtime's on purpose, the name in parentheses, which a function-like macro does not expand:
     `(pow)(x, y)` (src/tl/d8_vesa.c's gamma ramp). */
#ifndef DMATH_H
#define DMATH_H

#include <math.h> /* before the macros: its declarations keep the runtime's names */

/* The float rules the same results rest on, besides build.zig's -ffp-contract=off: SSE2 arithmetic, which rounds
   each operation to its type, not the x87's, which rounds by its precision setting (Direct3D changes it); and no
   fast-math, which reorders the arithmetic as each compilation likes. */
#if defined(__i386__) && !defined(__SSE2_MATH__)
#error "dmath.h: float arithmetic must be SSE2's, not the x87's"
#endif
#ifdef __FAST_MATH__
#error "dmath.h: no -ffast-math"
#endif

double dm_sin(double x);
double dm_cos(double x);
double dm_tan(double x);
double dm_atan(double x);
double dm_atan2(double y, double x);
double dm_acos(double x);
double dm_log10(double x);
float dm_sinf(float x);
float dm_cosf(float x);
float dm_tanf(float x);
/* to the nearest, a tie to the even one; NaN and a value outside int give INT_MIN (fistp's integer indefinite) */
long dm_lrintf(float x);

#define sin(x) dm_sin(x)
#define cos(x) dm_cos(x)
#define tan(x) dm_tan(x)
#define atan(x) dm_atan(x)
#define atan2(y, x) dm_atan2(y, x)
#define acos(x) dm_acos(x)
#define log10(x) dm_log10(x)
#define sinf(x) dm_sinf(x)
#define cosf(x) dm_cosf(x)
#define tanf(x) dm_tanf(x)
#define lrintf(x) dm_lrintf(x)

/* Not in dmath.zig: a call is a call of an undeclared function, an error. */
#define asin(x) dmath_has_no_asin(x)
#define exp(x) dmath_has_no_exp(x)
#define exp2(x) dmath_has_no_exp2(x)
#define expm1(x) dmath_has_no_expm1(x)
#define log(x) dmath_has_no_log(x)
#define log2(x) dmath_has_no_log2(x)
#define log1p(x) dmath_has_no_log1p(x)
#define pow(x, y) dmath_has_no_pow(x, y)
#define hypot(x, y) dmath_has_no_hypot(x, y)
#define cbrt(x) dmath_has_no_cbrt(x)
#define sinh(x) dmath_has_no_sinh(x)
#define cosh(x) dmath_has_no_cosh(x)
#define tanh(x) dmath_has_no_tanh(x)
#define asinf(x) dmath_has_no_asinf(x)
#define acosf(x) dmath_has_no_acosf(x)
#define atanf(x) dmath_has_no_atanf(x)
#define atan2f(y, x) dmath_has_no_atan2f(y, x)
#define expf(x) dmath_has_no_expf(x)
#define logf(x) dmath_has_no_logf(x)
#define log10f(x) dmath_has_no_log10f(x)
#define log2f(x) dmath_has_no_log2f(x)
#define powf(x, y) dmath_has_no_powf(x, y)
#define hypotf(x, y) dmath_has_no_hypotf(x, y)
/* the rounding mode's */
#define rint(x) dmath_has_no_rint(x)
#define rintf(x) dmath_has_no_rintf(x)
#define nearbyint(x) dmath_has_no_nearbyint(x)
#define nearbyintf(x) dmath_has_no_nearbyintf(x)
#define lrint(x) dmath_has_no_lrint(x)
#define llrint(x) dmath_has_no_llrint(x)
#define llrintf(x) dmath_has_no_llrintf(x)

#endif
