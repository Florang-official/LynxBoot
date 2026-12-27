#include <lynxboot/std/io.h>
#include <lynxboot/std/format.h>
static lb_putc_fn output;
void lb_set_output(lb_putc_fn fn) { output = fn; }
void lb_putc(char c) { if (output) output(c); }
void lb_puts(const char *s) { while (*s) lb_putc(*s++); }
int lb_printf(const char *f, ...) {
    char b[256];
    va_list ap; va_start(ap, f);
    int n = lb_vsnprintf(b, sizeof b, f, ap);
    va_end(ap);
    lb_puts(b);
    return n;
}
