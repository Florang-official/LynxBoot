#pragma once
#include <stddef.h>
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif
typedef void (*lb_putc_fn)(char c);
void lb_set_output(lb_putc_fn fn);   /* must be called before printing */
void lb_putc(char c);
void lb_puts(const char *s);         /* no automatic newline */
int  lb_printf(const char *fmt, ...); /* up to 255 characters per call */
#ifdef __cplusplus
}
#endif
