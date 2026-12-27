# Configuration

The file is `/boot/boot.cfg` (in the source tree `iso/boot/boot.cfg`), at most 4 KB.
Lines are `key = value`, `#` starts a comment. Global keys go before the first `entry`.
A mistake drops you into the rescue shell with the line number.

```
title = My Boot
timeout = 5

entry My OS
  kernel = /boot/kernel.elf
  args = debug

entry From hard disk (FAT)
  kernel = hd0:/boot/kernel.elf
```

| Global key | Values |
|---|---|
| `title` | menu heading, ASCII only |
| `menu` | `graphics` (default), `text` |
| `timeout` | seconds |
| `default` | entry number |
| `color` | text mode color, two hex digits |
| `bits`, `graphics`, `resolution` | defaults for all entries |

| Entry key | Values |
|---|---|
| `kernel` | path on the boot ISO, or `hdN:/path` |
| `args` | kernel command line |
| `module` | `path arguments`, up to 4 |
| `chainload` | `hd0`-`hd3`, boots that disk's boot sector |
| `bits` | `16`, `32`, `48`, `64` (48 = 64) |
| `graphics` | `true`, `false`, `auto` |
| `resolution` | `WIDTHxHEIGHT` or `max` (32 bpp) |

A file named `kernel.elf.crc` (8 hex digits, CRC32) next to a kernel is checked before boot.
The build creates these for `.elf` and `.bin` files in `iso/boot/`.
