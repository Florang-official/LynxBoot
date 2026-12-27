#include <lynxboot/std/format.h>
struct out { char *p; size_t cap, n; };
static void put(struct out *o, char c) { if (o->n + 1 < o->cap) o->p[o->n] = c; o->n++; }
static void num(struct out *o, unsigned v, unsigned base) {
    char t[11]; int i = 0;
    do t[i++] = "0123456789abcdef"[v % base]; while (v /= base);
    while (i) put(o, t[--i]);
}
int lb_vsnprintf(char *out, size_t cap, const char *f, va_list ap) {
    struct out o = { out, cap, 0 };
    for (; *f; f++) {
        if (*f != '%' || !f[1]) { put(&o, *f); continue; }
        switch (*++f) {
        case 's': { const char *s = va_arg(ap, const char *); if (!s) s = "(null)"; while (*s) put(&o, *s++); break; }
        case 'c': put(&o, (char)va_arg(ap, int)); break;
        case 'd': { int v = va_arg(ap, int); if (v < 0) put(&o, '-'); num(&o, v < 0 ? -(unsigned)v : (unsigned)v, 10); break; }
        case 'u': num(&o, va_arg(ap, unsigned), 10); break;
        case 'x': num(&o, va_arg(ap, unsigned), 16); break;
        case '%': put(&o, '%'); break;
        default: put(&o, '%'); put(&o, *f);
        }
    }
    if (cap) out[o.n < cap ? o.n : cap - 1] = 0;
    return (int)o.n;
}
int lb_snprintf(char *out, size_t cap, const char *f, ...) {
    va_list ap; va_start(ap, f);
    int n = lb_vsnprintf(out, cap, f, ap);
    va_end(ap);
    return n;
}
