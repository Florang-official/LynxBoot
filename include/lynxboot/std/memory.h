#pragma once
#include <stddef.h>
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif
void *lb_memcpy(void *dst, const void *src, size_t n);
void *lb_memmove(void *dst, const void *src, size_t n);
void *lb_memset(void *dst, int c, size_t n);
int   lb_memcmp(const void *a, const void *b, size_t n);
/* bump allocator over a buffer you provide; there is no free() */
typedef struct { uint8_t *base; size_t size, used; } lb_arena;
void  lb_arena_init(lb_arena *a, void *buf, size_t size);
void *lb_arena_alloc(lb_arena *a, size_t n);   /* 8-byte aligned, NULL when full */
void  lb_arena_reset(lb_arena *a);
#ifdef __cplusplus
}
#endif
