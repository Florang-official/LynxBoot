# Filesystems and disks

- The boot medium uses ISO9660.
- Hard disks can use **FAT16 or FAT32**, read-only, with long file names (ASCII).
  Use `hd0:/`, `hd1:/`, ... in the shell and config. The first FAT partition of an MBR disk
  is used, or the whole disk if it has no partition table. GPT, FAT12 and exFAT are not supported.

## Sector functions (inside the loader)

```c
int disk_read_sector(int bios_drive, uint32_t lba, void *buf);        /* 512 bytes */
int disk_write_sector(int bios_drive, uint32_t lba, const void *buf); /* 512 bytes */
```

`bios_drive` is the BIOS number (`hw_bios_disk(0)` for `hd0`). Both return 0 on success.
Writing to the boot drive is refused. **Writing can destroy data**; test on virtual disks only.

These call the BIOS, so they work only inside the loader. A booted OS in protected or
long mode cannot call them and needs its own disk driver.
