ENTRY(_start)
SECTIONS {
  . = 0x7C00;
  .text : { *(.text.boot) *(.text*) }
  .rodata : { *(.rodata*) }
  .data : { *(.data*) . = ALIGN(4); __init_start = .; KEEP(*(.init_array*)) __init_end = .; }
  __bss_start = .;
  .bss : { *(.bss*) *(COMMON) }
  __bss_end = .;
  /DISCARD/ : { *(.note*) *(.eh_frame) *(.comment) }
  ASSERT(. < 0x20000, "bootloader is too big")
}
