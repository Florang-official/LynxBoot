#include <lynxboot/std/memory.h>
void *lb_memcpy(void *d, const void *s, size_t n) { uint8_t *a = d; const uint8_t *b = s; while (n--) *a++ = *b++; return d; }
void *lb_memmove(void *d, const void *s, size_t n) {
    uint8_t *a = d; const uint8_t *b = s;
    if ((uintptr_t)a <= (uintptr_t)b) return lb_memcpy(d, s, n);
    while (n--) a[n] = b[n];
    return d;
}
void *lb_memset(void *d, int c, size_t n) { uint8_t *a = d; while (n--) *a++ = (uint8_t)c; return d; }
int lb_memcmp(const void *x, const void *y, size_t n) {
    const uint8_t *a = x, *b = y;
    for (; n; n--, a++, b++) if (*a != *b) return *a - *b;
    return 0;
}
void lb_arena_init(lb_arena *a, void *buf, size_t size) { a->base = buf; a->size = size; a->used = 0; }
void *lb_arena_alloc(lb_arena *a, size_t n) {
    size_t at = a->used + (-(uintptr_t)(a->base + a->used) & 7);
    if (at > a->size || n > a->size - at) return 0;
    a->used = at + n;
    return a->base + at;
}
void lb_arena_reset(lb_arena *a) { a->used = 0; }
