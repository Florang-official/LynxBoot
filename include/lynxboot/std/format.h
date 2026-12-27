#pragma once
#include <stddef.h>
#include <stdint.h>
#include <stdarg.h>
#ifdef __cplusplus
extern "C" {
#endif
/* supports %s %c %d %u %x %% ; returns the length the full text needs */
int lb_vsnprintf(char *out, size_t cap, const char *fmt, va_list ap);
int lb_snprintf(char *out, size_t cap, const char *fmt, ...);
#ifdef __cplusplus
}
#endif
