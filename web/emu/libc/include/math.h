/* SPDX-License-Identifier: GPL-3.0-only */
/* Square root, floor, ceiling and absolute value are WebAssembly instructions. The rest come from the page
 * (JavaScript's Math). */
#ifndef EMU_MATH_H
#define EMU_MATH_H
#ifdef __cplusplus
extern "C" {
#endif
static inline float sqrtf(float x) { return __builtin_sqrtf(x); }
static inline double sqrt(double x) { return __builtin_sqrt(x); }
static inline float floorf(float x) { return __builtin_floorf(x); }
static inline double floor(double x) { return __builtin_floor(x); }
static inline float ceilf(float x) { return __builtin_ceilf(x); }
static inline double ceil(double x) { return __builtin_ceil(x); }
static inline float fabsf(float x) { return __builtin_fabsf(x); }
static inline double fabs(double x) { return __builtin_fabs(x); }
static inline float truncf(float x) { return __builtin_truncf(x); }
static inline double trunc(double x) { return __builtin_trunc(x); }
static inline float fminf(float a, float b) { return a < b ? a : b; }
static inline float fmaxf(float a, float b) { return a > b ? a : b; }
double emu_sin(double x); double emu_cos(double x); double emu_tan(double x);
double emu_exp(double x); double emu_log(double x); double emu_pow(double x, double y);
double emu_tanh(double x); double emu_atan(double x); double emu_fmod(double x, double y);
static inline double sin(double x) { return emu_sin(x); }
static inline double cos(double x) { return emu_cos(x); }
static inline double tan(double x) { return emu_tan(x); }
static inline double exp(double x) { return emu_exp(x); }
static inline double log(double x) { return emu_log(x); }
static inline double log2(double x) { return emu_log(x) * 1.4426950408889634; }
static inline double log10(double x) { return emu_log(x) * 0.4342944819032518; }
static inline double pow(double x, double y) { return emu_pow(x, y); }
static inline double tanh(double x) { return emu_tanh(x); }
static inline double atan(double x) { return emu_atan(x); }
static inline double fmod(double x, double y) { return emu_fmod(x, y); }
static inline float sinf(float x) { return (float)emu_sin(x); }
static inline float cosf(float x) { return (float)emu_cos(x); }
static inline float tanf(float x) { return (float)emu_tan(x); }
static inline float expf(float x) { return (float)emu_exp(x); }
static inline float logf(float x) { return (float)emu_log(x); }
static inline float log2f(float x) { return (float)(emu_log(x) * 1.4426950408889634); }
static inline float powf(float x, float y) { return (float)emu_pow(x, y); }
static inline float tanhf(float x) { return (float)emu_tanh(x); }
static inline float atanf(float x) { return (float)emu_atan(x); }
static inline float fmodf(float x, float y) { return (float)emu_fmod(x, y); }
#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif
#ifdef __cplusplus
}
#endif
#endif
