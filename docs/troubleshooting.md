# Troubleshooting

- **GRUB appears instead of LynxBoot:** you are starting an old ISO.
- **`not an OS (no multiboot header)`:** add a Multiboot header or use `bits = 16` / `64`.
- **`OS is corrupted (checksum mismatch)`:** rebuild the ISO.
- **`cannot read a boot sector`:** no disk is attached, or it has no BIOS boot sector.
- **A UEFI-installed Windows does not start:** not supported, only BIOS/MBR.
- **Black screen or reboot loop:** note the last entry you chose and open an issue.
