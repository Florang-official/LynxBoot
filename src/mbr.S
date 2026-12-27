/* MBR for USB/HDD: moves to 0x600 and loads the loader at 0x7C00 */
.intel_syntax noprefix
.code16
.global _start
_start:
    cli
    xor ax, ax
    mov ds, ax
    mov es, ax
    mov ss, ax
    mov sp, 0x7C00
    cld
    mov si, 0x7C00
    mov di, 0x600
    mov cx, 256
    rep movsw
    .byte 0xEA
    .word cont, 0
cont:
    sti
    mov [drive], dl
next:
    mov si, offset dap
    mov ah, 0x42
    mov dl, [drive]
    int 0x13
    jc fail
    add word ptr [dap+6], 0x20
    inc dword ptr [dap+8]
    dec word ptr [count]
    jnz next
    mov dl, [drive]
    mov esi, 0x42535548
    .byte 0xEA
    .word 0x7C00, 0
fail:
    mov ax, 0x0E45          /* 'E' */
    xor bx, bx
    int 0x10
1:  hlt
    jmp 1b
drive: .byte 0
.org 0x1A0
dap: .word 16, 1, 0, 0x07C0
.long 0, 0                   /* offset 0x1A8 = LBA (patched by mkiso) */
.org 0x1B0
count: .word 0
