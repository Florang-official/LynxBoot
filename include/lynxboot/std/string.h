#pragma once
#include <stddef.h>
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif
size_t lb_strlen(const char *s);
int    lb_strcmp(const char *a, const char *b);
int    lb_strncmp(const char *a, const char *b, size_t n);
size_t lb_strlcpy(char *dst, const char *src, size_t cap); /* always terminates; returns strlen(src) */
char  *lb_strchr(const char *s, int c);
#ifdef __cplusplus
}
#endif
