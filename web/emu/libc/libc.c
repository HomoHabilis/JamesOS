/* SPDX-License-Identifier: GPL-3.0-only */
/* A very small C library for the browser build of JamesOS (web/emu). There are no files and no console: the
 * stream functions do nothing. Memory comes from one fixed pool and is never returned (the app allocates
 * nothing while it runs; only the host platform's unused recorder does). */
#include <stdarg.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

void *memcpy(void *dst, const void *src, size_t n) { return __builtin_memcpy(dst, src, n); }
void *memmove(void *dst, const void *src, size_t n) { return __builtin_memmove(dst, src, n); }
void *memset(void *dst, int c, size_t n) { return __builtin_memset(dst, c, n); }
int memcmp(const void *a, const void *b, size_t n) { const unsigned char *x = a, *y = b; for (; n--; ++x, ++y) if (*x != *y) return *x - *y; return 0; }
size_t strlen(const char *s) { size_t n = 0; while (s[n]) ++n; return n; }
int strcmp(const char *a, const char *b) { while (*a && *a == *b) { ++a; ++b; } return (unsigned char)*a - (unsigned char)*b; }
int strncmp(const char *a, const char *b, size_t n) { while (n && *a && *a == *b) { ++a; ++b; --n; } return n ? (unsigned char)*a - (unsigned char)*b : 0; }
char *strcpy(char *dst, const char *src) { char *d = dst; while ((*d++ = *src++)) {} return dst; }
char *strncpy(char *dst, const char *src, size_t n) { size_t i = 0; for (; i < n && src[i]; ++i) dst[i] = src[i]; for (; i < n; ++i) dst[i] = 0; return dst; }
char *strcat(char *dst, const char *src) { strcpy(dst + strlen(dst), src); return dst; }
char *strchr(const char *s, int c) { for (;; ++s) { if (*s == (char)c) return (char *)s; if (!*s) return 0; } }

static uint8_t pool[1u << 16];
static size_t pool_used;
void *malloc(size_t n)
{
    size_t at = (pool_used + 15u) & ~(size_t)15u;
    if (n > sizeof pool - at - 16u) return 0;
    *(size_t *)(void *)(pool + at) = n;
    pool_used = at + 16u + n;
    return pool + at + 16u;
}
void *calloc(size_t n, size_t size) { void *p = malloc(n * size); if (p) memset(p, 0, n * size); return p; }
void *realloc(void *p, size_t n)
{
    void *q = malloc(n);
    if (p && q) { size_t old = *(size_t *)(void *)((uint8_t *)p - 16); memcpy(q, p, old < n ? old : n); }
    return q;
}
void free(void *p) { (void)p; }
_Noreturn void abort(void) { __builtin_trap(); }
_Noreturn void exit(int code) { (void)code; __builtin_trap(); }
int abs(int v) { return v < 0 ? -v : v; }
long labs(long v) { return v < 0 ? -v : v; }
int atoi(const char *s) { int v = 0, neg = 0; while (*s == ' ') ++s; if (*s == '-') { neg = 1; ++s; } while (*s >= '0' && *s <= '9') v = v * 10 + (*s++ - '0'); return neg ? -v : v; }
char *getenv(const char *name) { (void)name; return 0; }
void qsort(void *base, size_t n, size_t size, int (*cmp)(const void *, const void *))
{
    uint8_t *b = base, t;
    for (size_t i = 1; i < n; ++i)
        for (size_t j = i; j && cmp(b + (j - 1) * size, b + j * size) > 0; --j)
            for (size_t k = 0; k < size; ++k) { t = b[j * size + k]; b[j * size + k] = b[(j - 1) * size + k]; b[(j - 1) * size + k] = t; }
}

FILE *stdin, *stdout, *stderr;
int printf(const char *format, ...) { (void)format; return 0; }
int fprintf(FILE *f, const char *format, ...) { (void)f; (void)format; return 0; }
int vfprintf(FILE *f, const char *format, va_list args) { (void)f; (void)format; (void)args; return 0; }
int sscanf(const char *s, const char *format, ...) { (void)s; (void)format; return 0; }
FILE *fopen(const char *path, const char *mode) { (void)path; (void)mode; return 0; }
int fclose(FILE *f) { (void)f; return 0; }
size_t fread(void *p, size_t size, size_t n, FILE *f) { (void)p; (void)size; (void)n; (void)f; return 0; }
size_t fwrite(const void *p, size_t size, size_t n, FILE *f) { (void)p; (void)size; (void)f; return n; }
char *fgets(char *s, int n, FILE *f) { (void)s; (void)n; (void)f; return 0; }
int fputc(int c, FILE *f) { (void)f; return c; }
int fputs(const char *s, FILE *f) { (void)s; (void)f; return 0; }
int putchar(int c) { return c; }
int puts(const char *s) { (void)s; return 0; }
int fflush(FILE *f) { (void)f; return 0; }
void perror(const char *s) { (void)s; }
int rename(const char *a, const char *b) { (void)a; (void)b; return -1; }
int remove(const char *path) { (void)path; return -1; }
int mkdir(const char *path, int mode) { (void)path; (void)mode; return -1; }

/* snprintf: %d %i %u %x %X %c %s %%, with flags - and 0, a width, a precision for %s, and the l / ll / z
 * length marks. Floating point is not used by the firmware's text. */
static void put(char *out, size_t n, size_t *at, char c) { if (*at + 1u < n) out[*at] = c; ++*at; }
int vsnprintf(char *out, size_t n, const char *format, va_list args)
{
    size_t at = 0;
    for (const char *f = format; *f; ++f) {
        if (*f != '%') { put(out, n, &at, *f); continue; }
        int left = 0, zero = 0, width = 0, precision = -1, longs = 0;
        ++f;
        for (;; ++f) { if (*f == '-') left = 1; else if (*f == '0') zero = 1; else if (*f != '+' && *f != ' ') break; }
        if (*f == '*') { width = va_arg(args, int); ++f; } else while (*f >= '0' && *f <= '9') width = width * 10 + (*f++ - '0');
        if (*f == '.') { precision = 0; ++f; if (*f == '*') { precision = va_arg(args, int); ++f; } else while (*f >= '0' && *f <= '9') precision = precision * 10 + (*f++ - '0'); }
        while (*f == 'l' || *f == 'z' || *f == 'h') { if (*f == 'l') ++longs; ++f; }
        char buf[24]; const char *text = buf; int len = 0, neg = 0;
        if (*f == 'd' || *f == 'i' || *f == 'u' || *f == 'x' || *f == 'X') {
            unsigned long long v;
            if (*f == 'd' || *f == 'i') { long long s = longs > 1 ? va_arg(args, long long) : longs ? va_arg(args, long) : va_arg(args, int); neg = s < 0; v = neg ? 0ull - (unsigned long long)s : (unsigned long long)s; }
            else v = longs > 1 ? va_arg(args, unsigned long long) : longs ? va_arg(args, unsigned long) : va_arg(args, unsigned);
            unsigned base = (*f == 'x' || *f == 'X') ? 16u : 10u; const char *digits = *f == 'X' ? "0123456789ABCDEF" : "0123456789abcdef";
            char *p = buf + sizeof buf;
            do { *--p = digits[v % base]; v /= base; } while (v);
            text = p; len = (int)(buf + sizeof buf - p);
        } else if (*f == 'c') { buf[0] = (char)va_arg(args, int); len = 1; }
        else if (*f == 's') { text = va_arg(args, const char *); if (!text) text = "(null)"; len = (int)strlen(text); if (precision >= 0 && len > precision) len = precision; }
        else if (*f == '%') { buf[0] = '%'; len = 1; }
        else { if (!*f) break; continue; }
        int pad = width - len - neg;
        if (!left && !zero) while (pad-- > 0) put(out, n, &at, ' ');
        if (neg) put(out, n, &at, '-');
        if (!left && zero) while (pad-- > 0) put(out, n, &at, '0');
        for (int i = 0; i < len; ++i) put(out, n, &at, text[i]);
        if (left) while (pad-- > 0) put(out, n, &at, ' ');
    }
    if (n) out[at < n ? at : n - 1u] = 0;
    return (int)at;
}
int snprintf(char *out, size_t n, const char *format, ...) { va_list a; va_start(a, format); int r = vsnprintf(out, n, format, a); va_end(a); return r; }
int sprintf(char *out, const char *format, ...) { va_list a; va_start(a, format); int r = vsnprintf(out, (size_t)1 << 30, format, a); va_end(a); return r; }

/* C++ runtime hooks the DSP sources may reference */
void __cxa_pure_virtual(void) { __builtin_trap(); }
int __cxa_atexit(void (*f)(void *), void *p, void *d) { (void)f; (void)p; (void)d; return 0; }

/* The compiler may call these for its own minimum and maximum of floats. */
float fmaxf(float a, float b) { return a != a ? b : b != b ? a : a > b ? a : b; }
float fminf(float a, float b) { return a != a ? b : b != b ? a : a < b ? a : b; }
double fmax(double a, double b) { return a != a ? b : b != b ? a : a > b ? a : b; }
double fmin(double a, double b) { return a != a ? b : b != b ? a : a < b ? a : b; }
