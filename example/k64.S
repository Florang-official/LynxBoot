.intel_syntax noprefix
.text
.global _start
_start:
    mov rdi, 0xB8000 + 160*12
    lea rsi, [rip + msg]
    mov ah, 0x1F
    cld
1:  lodsb
    test al, al
    jz 2f
    stosw
    jmp 1b
2:  cli
    hlt
    jmp 2b
msg: .asciz "64-bit kernel is running!"
