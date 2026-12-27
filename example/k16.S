.intel_syntax noprefix
.code16
.global _start
_start:
    mov si, offset msg
    mov ah, 0x0E
    xor bx, bx
    cld
1:  lodsb
    test al, al
    jz 2f
    int 0x10
    jmp 1b
2:  hlt
    jmp 2b
msg: .asciz "16-bit kernel is running!"
