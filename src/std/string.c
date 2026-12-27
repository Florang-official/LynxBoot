#include <lynxboot/std/string.h>
size_t lb_strlen(const char *s) { size_t n = 0; while (s[n]) n++; return n; }
int lb_strcmp(const char *a, const char *b) { while (*a && *a == *b) a++, b++; return (uint8_t)*a - (uint8_t)*b; }
int lb_strncmp(const char *a, const char *b, size_t n) {
    for (; n; n--, a++, b++) if (*a != *b || !*a) return (uint8_t)*a - (uint8_t)*b;
    return 0;
}
size_t lb_strlcpy(char *d, const char *s, size_t cap) {
    size_t n = lb_strlen(s);
    if (cap) { size_t c = n < cap ? n : cap - 1; for (size_t i = 0; i < c; i++) d[i] = s[i]; d[c] = 0; }
    return n;
}
char *lb_strchr(const char *s, int c) {
    for (;; s++) { if (*s == (char)c) return (char *)s; if (!*s) return 0; }
}
