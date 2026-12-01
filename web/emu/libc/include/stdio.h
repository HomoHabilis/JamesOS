/* SPDX-License-Identifier: GPL-3.0-only */
/* No files in the browser: every stream function does nothing. */
#ifndef EMU_STDIO_H
#define EMU_STDIO_H
#include <stddef.h>
#include <stdarg.h>
#ifdef __cplusplus
extern "C" {
#endif
typedef struct emu_file FILE;
extern FILE *stdin, *stdout, *stderr;
int printf(const char *format, ...);
int fprintf(FILE *f, const char *format, ...);
int vfprintf(FILE *f, const char *format, va_list args);
int snprintf(char *out, size_t n, const char *format, ...);
int vsnprintf(char *out, size_t n, const char *format, va_list args);
int sprintf(char *out, const char *format, ...);
int sscanf(const char *s, const char *format, ...);
FILE *fopen(const char *path, const char *mode);
int fclose(FILE *f);
size_t fread(void *p, size_t size, size_t n, FILE *f);
size_t fwrite(const void *p, size_t size, size_t n, FILE *f);
char *fgets(char *s, int n, FILE *f);
int fputc(int c, FILE *f);
int fputs(const char *s, FILE *f);
int putchar(int c);
int puts(const char *s);
int fflush(FILE *f);
void perror(const char *s);
int rename(const char *a, const char *b);
int remove(const char *path);
#ifdef __cplusplus
}
#endif
#endif
