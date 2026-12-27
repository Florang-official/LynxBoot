# Std library

Freestanding helpers in `include/lynxboot/std/`, sources in `src/std/`.
They work in your own kernel too: compile with `-Iinclude` and link the objects you use.

```c
#include <lynxboot/std/io.h>
#include <lynxboot/std/string.h>
#include <lynxboot/std/memory.h>
#include <lynxboot/std/format.h>
```

## io.h

There is no screen driver inside: give it a function that draws one character.

```c
static void my_putc(char c) { /* write to VGA, serial, ... */ }

lb_set_output(my_putc);
lb_puts("hello\n");
lb_printf("value %d\n", 42);   /* up to 255 characters */
```

## string.h

```c
char name[16];
lb_strlcpy(name, "LynxBoot", sizeof name);   /* never overflows */
if (lb_strcmp(name, "LynxBoot") == 0) { }
```

`lb_strlen`, `lb_strncmp`, `lb_strchr` work like their C counterparts.

## memory.h

`lb_memcpy`, `lb_memmove`, `lb_memset`, `lb_memcmp`, plus a simple arena:

```c
static uint8_t pool[4096];
lb_arena a;
lb_arena_init(&a, pool, sizeof pool);
char *p = lb_arena_alloc(&a, 100);   /* NULL when full */
lb_arena_reset(&a);                  /* frees everything at once */
```

## format.h

```c
char buf[64];
lb_snprintf(buf, sizeof buf, "%s=%u (0x%x)", "n", 10u, 10u);
```

Supported: `%s %c %d %u %x %%`. No width or padding.

A complete example is `example/std_kernel.c`. If the compiler emits calls to `memcpy` or
`memset` in your kernel, you have to provide those yourself.
