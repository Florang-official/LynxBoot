.section .multiboot, "a"
.align 8
h: .long 0xE85250D6, 0, e-h, -(0xE85250D6 + e-h)
.short 5, 0
.long 20, 640, 480, 32
.align 8
.short 0, 0
.long 8
e:
.text
.global _start
_start: hlt
