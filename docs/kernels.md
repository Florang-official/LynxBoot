# Booting your kernel

| bits | Kernel | Entry state |
|---|---|---|
| 16 | flat binary, up to 192 KB | real mode at 2000:0000, DL = disk |
| 32 (default) | ELF with a Multiboot 1 or 2 header, loaded above 1 MB | protected mode, Multiboot registers |
| 64 | ELF64 loaded below 4 GB | long mode, first 4 GB identity mapped, RDI = magic, RSI = info |

The 64-bit handoff is specific to LynxBoot; it is not part of the Multiboot standard.
Interrupts are disabled at entry. Set up your own stack in 32-bit and 64-bit kernels.
See `example/` for small kernels.
