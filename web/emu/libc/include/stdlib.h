/* SPDX-License-Identifier: GPL-3.0-only */
#ifndef EMU_STDLIB_H
#define EMU_STDLIB_H
#include <stddef.h>
#ifdef __cplusplus
extern "C" {
#endif
void *malloc(size_t n);
void *calloc(size_t n, size_t size);
void *realloc(void *p, size_t n);
void free(void *p);
_Noreturn void abort(void);
_Noreturn void exit(int code);
int abs(int v);
long labs(long v);
int atoi(const char *s);
char *getenv(const char *name);
void qsort(void *base, size_t n, size_t size, int (*cmp)(const void *, const void *));
#ifdef __cplusplus
}
#endif
#endif
