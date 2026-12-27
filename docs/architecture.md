# Architecture

| File | Role |
|---|---|
| `src/mbr.S` | loads the loader when booted from USB/HDD |
| `src/boot.S` | entry, protected mode, BIOS call thunk, kernel handoff |
| `src/hw.c` | screen, keyboard, disks, memory map, VBE |
| `src/core.c` | ISO9660, ELF, Multiboot, config |
| `src/fat.c` | FAT16/FAT32 |
| `src/menu.c` | graphical menu |
| `src/shell.cpp` | rescue shell |
| `tools/mkiso.py` | builds the hybrid ISO |

The loader runs at 0x7C00 and must end below 0x20000. Kernel boot info is placed at 0x60000,
long mode page tables at 0x70000, the BIOS bounce buffer at 0x80000.
