# Getting started

On Linux or WSL:

```bash
sudo apt install gcc g++ gcc-multilib g++-multilib make python3 qemu-system-x86
make          # builds lynxboot.iso
make run      # starts it in QEMU
make test     # host-side tests, no QEMU needed
```

Use your own kernel with `make KERNEL=path/to/kernel.elf`. Extra files go into `iso/boot/`.

To write a USB stick, use Rufus in **DD Image** mode (this erases the stick).
The PC must support Legacy/CSM boot.
